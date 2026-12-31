/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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

#include "soundtrackwriter.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "audio/engine/internal/nodes/sanitizernode.h"
#include "audio/common/audioerrors.h"

#include "mp3encoder.h"
#include "oggencoder.h"
#include "flacencoder.h"
#include "wavencoder.h"
#include "aacencoder.h"

#include "global/defer.h"
#include "global/log.h"

using namespace muse;
using namespace muse::audio;
using namespace muse::audio::soundtrack;

static encode::AbstractAudioEncoderPtr createEncoder(const SoundTrackFormat& format, io::IODevice& dstDevice)
{
    switch (format.type) {
    case SoundTrackType::MP3: return std::make_unique<encode::Mp3Encoder>(format, dstDevice);
    case SoundTrackType::OGG: return std::make_unique<encode::OggEncoder>(format, dstDevice);
    case SoundTrackType::FLAC: return std::make_unique<encode::FlacEncoder>(format, dstDevice);
    case SoundTrackType::WAV: return std::make_unique<encode::WavEncoder>(format, dstDevice);
    case SoundTrackType::AAC: return std::make_unique<encode::AacEncoder>(format, dstDevice);
    case SoundTrackType::Undefined: break;
    }

    UNREACHABLE;
    return nullptr;
}

SoundTrackWriter::SoundTrackWriter(io::IODevice& dstDevice, const SoundTrackFormat& format,
                                   const secs_t totalDuration, IAudioNodePtr source,
                                   engine::PlayheadPtr playhead)
    : m_source(std::move(source))
    , m_playhead(std::move(playhead))
    , m_sampleRate(format.outputSpec.sampleRate)
{
    if (!m_source) {
        return;
    }
    IF_ASSERT_FAILED(format.isValid()) {
        return;
    }

    auto sanitizer = std::make_shared<engine::SanitizerNode>();
    m_source->connect(sanitizer);
    m_outputNode = sanitizer;

    const OutputSpec& outputSpec = format.outputSpec;

    auto durationToSamples = [&](const secs_t& duration) {
        const double sec = std::max(0.0, duration.raw());
        return static_cast<samples_t>(std::llround(sec * static_cast<double>(outputSpec.sampleRate)));
    };

    m_dataSamples = durationToSamples(totalDuration);
    m_leadingSilenceSamples = durationToSamples(format.leadingSilenceDuration);
    const samples_t trailingSilenceSamples = durationToSamples(format.trailingSilenceDuration);
    m_totalSamples = m_leadingSilenceSamples + m_dataSamples + trailingSilenceSamples;

    const samples_t intermediateSamplesNumber = outputSpec.samplesPerChannel * outputSpec.audioChannelCount;
    m_intermBuffer.resize(intermediateSamplesNumber);
    m_renderStep = outputSpec.samplesPerChannel;

    m_encoderPtr = createEncoder(format, dstDevice);
    if (!m_encoderPtr) {
        return;
    }

    if (!m_encoderPtr->begin(m_totalSamples)) {
        m_encoderPtr.reset();
    }
}

SoundTrackWriter::~SoundTrackWriter()
{
    if (m_source && m_outputNode) {
        m_source->disconnect(m_outputNode);
    }
}

Ret SoundTrackWriter::write()
{
    TRACEFUNC;

    if (!m_source || !m_playhead || !m_encoderPtr) {
        return false;
    }

    LOGI() << "[REVERB_DBG] export start, renderStep: " << m_renderStep << ", leading: " << m_leadingSilenceSamples
           << ", total: " << m_totalSamples;
    LOGI() << "[REVERB_DBG] export start, encoder spec: " << m_encoderPtr->format().outputSpec.dump()
           << ", source spec: " << m_source->outputSpec().dump() << ", dataSamples: " << m_dataSamples
           << ", trailingSamples: " << (m_totalSamples - m_leadingSilenceSamples - m_dataSamples);
    m_outputNode->setOutputSpec(m_encoderPtr->format().outputSpec);
    m_outputNode->setMode(ProcessMode::PlayingOffline);

    DEFER {
        if (!m_isAborted) {
            m_encoderPtr->end();
        }

        m_isAborted = false;
    };

    Ret ret = writeStreaming();
    if (!ret) {
        return ret;
    }

    return muse::make_ok();
}

void SoundTrackWriter::abort()
{
    m_isAborted = true;
}

Progress SoundTrackWriter::progress()
{
    return m_progress;
}

Ret SoundTrackWriter::writeStreaming()
{
    TRACEFUNC;
    if (m_totalSamples == 0) {
        LOGI() << "No audio to export";
        return make_ret(Err::NoAudioToExport);
    }

    m_lastProgressPercent = -1;
    samples_t framesWritten = 0;

    sendProgress(0, m_totalSamples);

    // Phase 1: leading silence
    const samples_t leadingEnd = m_leadingSilenceSamples;
    while (framesWritten < leadingEnd && !m_isAborted) {
        const samples_t chunk = static_cast<samples_t>(
            std::min<uint64_t>(m_renderStep, leadingEnd - framesWritten));

        std::fill(m_intermBuffer.begin(), m_intermBuffer.end(), 0.f);

        const size_t encoded = m_encoderPtr->encode(chunk, m_intermBuffer.data());
        if (encoded == 0) {
            return make_ret(Err::ErrorEncode);
        }

        framesWritten += chunk;
        sendProgress(framesWritten, m_totalSamples);
        rpcChannel()->process();
    }

    // Phase 2: actual audio data
    const samples_t audioEnd = m_leadingSilenceSamples + m_dataSamples;
    while (framesWritten < audioEnd && !m_isAborted) {
        const samples_t chunk = static_cast<samples_t>(
            std::min<uint64_t>(m_renderStep, audioEnd - framesWritten));

        //! NOTE The mixer mixes additively and relies on the caller to zero the output buffer
        //! (real time does this via AudioEngine::fillSilent), so clear it before each block.
        std::fill(m_intermBuffer.begin(), m_intermBuffer.end(), 0.f);

        m_outputNode->process(m_intermBuffer.data(), chunk);
        m_outputNode->sendPendingNotifications();
        m_playhead->forward(TimePosition::fromSamples(chunk, m_sampleRate));

        float dbgPeak = 0.f;
        for (size_t i = 0; i < chunk * m_encoderPtr->format().outputSpec.audioChannelCount; ++i) {
            dbgPeak = std::max(dbgPeak, std::fabs(m_intermBuffer[i]));
        }
        if (framesWritten - m_leadingSilenceSamples < 8 * m_renderStep || audioEnd - framesWritten <= 8 * m_renderStep) {
            LOGI() << "[REVERB_DBG] writer chunk at " << framesWritten << " size " << chunk << " peak " << dbgPeak
                   << ", playhead " << m_playhead->currentPosition().samples();
        }

        const size_t encoded = m_encoderPtr->encode(chunk, m_intermBuffer.data());
        if (encoded == 0) {
            return make_ret(Err::ErrorEncode);
        }

        framesWritten += chunk;
        sendProgress(framesWritten, m_totalSamples);
        rpcChannel()->process();
    }

    // Phase 3: trailing silence
    while (framesWritten < m_totalSamples && !m_isAborted) {
        const samples_t chunk = static_cast<samples_t>(
            std::min<uint64_t>(m_renderStep, m_totalSamples - framesWritten));

        std::fill(m_intermBuffer.begin(), m_intermBuffer.end(), 0.f);

        const size_t encoded = m_encoderPtr->encode(chunk, m_intermBuffer.data());
        if (encoded == 0) {
            return make_ret(Err::ErrorEncode);
        }

        framesWritten += chunk;
        sendProgress(framesWritten, m_totalSamples);
        rpcChannel()->process();
    }

    LOGI() << "[REVERB_DBG] export end, framesWritten: " << framesWritten;

    if (m_isAborted) {
        return make_ret(Ret::Code::Cancel);
    }

    return muse::make_ok();
}

void SoundTrackWriter::sendProgress(uint64_t framesWritten, uint64_t totalFrames)
{
    const int current = totalFrames > 0 ? static_cast<int>((framesWritten * 100) / totalFrames) : 0;
    if (current == m_lastProgressPercent) {
        return;
    }

    m_lastProgressPercent = current;
    m_progress.progress(current, 100);
}
