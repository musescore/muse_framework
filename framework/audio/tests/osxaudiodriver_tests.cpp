/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <string>
#include <thread>

#include <CoreAudio/CoreAudio.h>

#include "audio/driver/platform/osx/osxaudiodriver.h"

using namespace muse;
using namespace muse::audio;

//! These tests use the real CoreAudio and a private aggregate device over the default output.
//! They are macOS only and skip when there is no output device or the aggregate can't be created.

namespace {
constexpr const char* AGGREGATE_UID = "org.muse.tests.osxaudiodriver";

AudioObjectID defaultOutputDevice()
{
    AudioObjectID device = kAudioObjectUnknown;
    UInt32 size = sizeof(device);
    AudioObjectPropertyAddress address = {
        kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, nullptr, &size, &device) != noErr) {
        return kAudioObjectUnknown;
    }
    return device;
}

CFStringRef deviceUid(AudioObjectID device)
{
    CFStringRef uid = nullptr;
    UInt32 size = sizeof(uid);
    AudioObjectPropertyAddress address = {
        kAudioDevicePropertyDeviceUID, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    if (AudioObjectGetPropertyData(device, &address, 0, nullptr, &size, &uid) != noErr) {
        return nullptr;
    }
    return uid;
}

//! A private aggregate device over the default output, which the test can remove at will
AudioObjectID createAggregateDevice()
{
    CFStringRef outputUid = deviceUid(defaultOutputDevice());
    if (!outputUid) {
        return kAudioObjectUnknown;
    }

    CFStringRef uid = CFStringCreateWithCString(nullptr, AGGREGATE_UID, kCFStringEncodingUTF8);
    int isPrivate = 1;
    CFNumberRef isPrivateRef = CFNumberCreate(nullptr, kCFNumberIntType, &isPrivate);

    const void* subKeys[] = { CFSTR(kAudioSubDeviceUIDKey) };
    const void* subValues[] = { outputUid };
    CFDictionaryRef subDevice = CFDictionaryCreate(nullptr, subKeys, subValues, 1,
                                                   &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    const void* subDevices[] = { subDevice };
    CFArrayRef subDeviceList = CFArrayCreate(nullptr, subDevices, 1, &kCFTypeArrayCallBacks);

    const void* keys[] = {
        CFSTR(kAudioAggregateDeviceUIDKey),
        CFSTR(kAudioAggregateDeviceNameKey),
        CFSTR(kAudioAggregateDeviceIsPrivateKey),
        CFSTR(kAudioAggregateDeviceSubDeviceListKey),
        CFSTR(kAudioAggregateDeviceMainSubDeviceKey),
    };
    const void* values[] = { uid, uid, isPrivateRef, subDeviceList, outputUid };
    CFDictionaryRef description = CFDictionaryCreate(nullptr, keys, values, 5,
                                                     &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

    AudioObjectID device = kAudioObjectUnknown;
    OSStatus result = AudioHardwareCreateAggregateDevice(description, &device);

    CFRelease(description);
    CFRelease(subDeviceList);
    CFRelease(subDevice);
    CFRelease(isPrivateRef);
    CFRelease(uid);
    CFRelease(outputUid);

    return result == noErr ? device : kAudioObjectUnknown;
}

UInt32 bufferFrameSize(AudioObjectID device)
{
    UInt32 frames = 0;
    UInt32 size = sizeof(frames);
    AudioObjectPropertyAddress address = {
        kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    AudioObjectGetPropertyData(device, &address, 0, nullptr, &size, &frames);
    return frames;
}

//! OSXAudioDriver::open() sets the device's buffer size right before it starts the queue.
//! Removing the device when that happens makes AudioQueueStart() fail, as when a device is unplugged
OSStatus removeDeviceOnBufferSizeChange(AudioObjectID device, UInt32, const AudioObjectPropertyAddress*, void*)
{
    std::thread([device]() {
        AudioHardwareDestroyAggregateDevice(device);
    }).detach();
    return noErr;
}

const AudioObjectPropertyAddress BUFFER_SIZE_ADDRESS = {
    kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
};
}

class Audio_OSXAudioDriverTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        if (defaultOutputDevice() == kAudioObjectUnknown) {
            GTEST_SKIP() << "No audio output device";
        }

        //! NOTE The driver doesn't remove its device list listener when destroyed,
        //! so it has to outlive the device list changes these tests make
        static OSXAudioDriver* s_driver = new OSXAudioDriver();
        m_driver = s_driver;

        if (!createDevice()) {
            GTEST_SKIP() << "Can't create an aggregate output device the driver can use";
        }
    }

    void TearDown() override
    {
        if (m_driver) {
            m_driver->close();
        }

        removeDevice();
    }

    //! Creates the private aggregate device and checks that the driver lists it
    bool createDevice()
    {
        m_aggregate = createAggregateDevice();
        if (m_aggregate == kAudioObjectUnknown) {
            return false;
        }

        // Let the device list settle before the driver reads it
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        m_driver->updateDeviceMap();

        const std::string id = std::to_string(m_aggregate);
        for (const AudioDevice& device : m_driver->availableOutputDevices()) {
            if (device.id == id) {
                return true;
            }
        }

        return false;
    }

    void removeDevice()
    {
        if (m_aggregate == kAudioObjectUnknown) {
            return;
        }

        AudioObjectRemovePropertyListener(m_aggregate, &BUFFER_SIZE_ADDRESS, &removeDeviceOnBufferSizeChange, nullptr);
        AudioHardwareDestroyAggregateDevice(m_aggregate);
        m_aggregate = kAudioObjectUnknown;
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }

    IAudioDriver::Spec specFor(AudioObjectID device)
    {
        IAudioDriver::Spec spec;
        spec.deviceId = std::to_string(device);
        spec.output.sampleRate = 48000;
        spec.output.audioChannelCount = 2;

        // Must differ from the current buffer size, so that open() changes it
        spec.output.samplesPerChannel = bufferFrameSize(device) == 512 ? 256 : 512;

        //! NOTE The driver keeps this callback after close(), but no queue is left to call it
        spec.callback = [this](uint8_t*, int) {
            ++m_callbackCalls;
        };

        return spec;
    }

    OSXAudioDriver* m_driver = nullptr;
    AudioObjectID m_aggregate = kAudioObjectUnknown;
    std::atomic<int> m_callbackCalls = 0;
};

TEST_F(Audio_OSXAudioDriverTests, OpenAndClose_CallsCallbackOnlyWhileOpened)
{
    //! [WHEN] Opening the device
    ASSERT_TRUE(m_driver->open(specFor(m_aggregate), nullptr));
    EXPECT_TRUE(m_driver->isOpened());

    //! [THEN] The callback is called
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    EXPECT_GT(m_callbackCalls, 0);

    //! [WHEN] Closing it
    m_driver->close();
    EXPECT_FALSE(m_driver->isOpened());

    //! [THEN] The callback isn't called anymore
    int calls = m_callbackCalls;
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    EXPECT_EQ(m_callbackCalls, calls);
}

TEST_F(Audio_OSXAudioDriverTests, Open_FailsAndDisposesQueue_WhenDeviceIsRemovedDuringStart)
{
    //! [GIVEN] The device goes away while the driver opens it.
    //! Removing it races with AudioQueueStart(), so retry if the queue started anyway
    IAudioDriver::Spec spec;
    bool ok = true;
    for (int attempt = 0; attempt < 3 && ok; ++attempt) {
        if (attempt > 0) {
            m_driver->close();
            removeDevice();
            ASSERT_TRUE(createDevice());
        }

        spec = specFor(m_aggregate);
        ASSERT_EQ(AudioObjectAddPropertyListener(m_aggregate, &BUFFER_SIZE_ADDRESS, &removeDeviceOnBufferSizeChange, nullptr), noErr);

        //! [WHEN] Opening it
        m_callbackCalls = 0;
        ok = m_driver->open(spec, nullptr);
    }

    if (ok) {
        GTEST_SKIP() << "The device wasn't removed before AudioQueueStart()";
    }

    //! [THEN] The open fails and leaves no queue behind
    EXPECT_FALSE(m_driver->isOpened());

    //! [THEN] The failed queue was disposed of inside open(), while the callback was still set.
    //! A failed AudioQueueStart() still makes CoreAudio return the enqueued buffers to the callback,
    //! later and on its own thread; Stop+Dispose make that happen before Dispose returns.
    //! Before the fix, open() emptied the callback and left the queue alive, so the buffers came back
    //! to an empty std::function, which aborts the app with std::bad_function_call.
    //! The test can't see that call: here AudioToolbox swallows the exception, and the call never reaches
    //! this callback. So it checks the observable side: the buffers came back before open() returned
    EXPECT_GT(m_callbackCalls, 0);

    //! [WHEN] Falling back to the default device, as AudioDriverController does
    spec.deviceId = DEFAULT_DEVICE_ID;
    spec.output.samplesPerChannel = 512;
    int calls = m_callbackCalls;

    //! [THEN] Audio runs on it
    ASSERT_TRUE(m_driver->open(spec, nullptr));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    EXPECT_GT(m_callbackCalls, calls);
}
