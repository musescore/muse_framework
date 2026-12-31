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
#include "mixer.h"

#include <sstream>
#include <algorithm>
#include <cmath>
#include <atomic>
#include <deque>
#include <thread>

#include "audio/common/audiosanitizer.h"
#include "audio/common/audioerrors.h"

#include "nodes/signalnode.h"

#include "log.h"

using namespace muse;
using namespace muse::async;
using namespace muse::audio;
using namespace muse::audio::engine;

constexpr size_t MIN_TRACK_COUNT_FOR_MULTITHREADING = 2;

std::atomic<int> g_reverbDbgBlock { 0 }; // TEMP REVERB_DBG
static std::vector<int> s_dbgAuxSilent; // TEMP REVERB_DBG
static std::deque<std::string> s_dbgLastBlocks; // TEMP REVERB_DBG
constexpr int DBG_FIRST_BLOCKS = 8;
constexpr size_t DBG_LAST_BLOCKS = 8;

static float dbgPeak(const float* buf, size_t size)
{
    float peak = 0.f;
    for (size_t i = 0; i < size; ++i) {
        peak = std::max(peak, std::fabs(buf[i]));
    }
    return peak;
}

static std::string dbgSlices(const float* buf, size_t samplesPerChannel, size_t channels)
{
    constexpr size_t SLICE = 256;
    std::stringstream ss;
    ss << "[";
    for (size_t f = 0; f < samplesPerChannel; f += SLICE) {
        const size_t n = std::min(SLICE, samplesPerChannel - f) * channels;
        ss << (f ? " " : "") << dbgPeak(buf + f * channels, n);
    }
    ss << "]";
    return ss.str();
}

static bool isChainSilent(const TrackChainPtr& chain)
{
    if (auto signal = chain->signal()) {
        return signal->isSilent();
    }
    return false;
}

Mixer::~Mixer()
{
    ONLY_AUDIO_MAIN_OR_ENGINE_THREAD;
}

void Mixer::init()
{
    ONLY_AUDIO_ENGINE_THREAD;
}

Ret Mixer::addTrack(TrackChainPtr trackChain, const AuxSendsParams& auxSends)
{
    const size_t outBufferSize = m_outputSpec.samplesPerChannel * m_outputSpec.audioChannelCount;

    TrackData trackData;
    trackData.trackId = trackChain->trackId();
    trackData.chain = trackChain;
    trackData.buffer.resize(outBufferSize);

    m_tracks.emplace_back(std::move(trackData));
    m_trackTasks.reserve(m_tracks.size());

    setAuxSends(trackData.trackId, auxSends);

    return make_ok();
}

Ret Mixer::addAuxTrack(TrackChainPtr trackChain)
{
    ONLY_AUDIO_ENGINE_THREAD;
    const size_t outBufferSize = m_outputSpec.samplesPerChannel * m_outputSpec.audioChannelCount;

    TrackData trackData;
    trackData.trackId = trackChain->trackId();
    trackData.chain = trackChain;
    trackData.buffer.resize(outBufferSize);

    m_auxTracks.emplace_back(std::move(trackData));

    return make_ok();
}

Ret Mixer::removeTrack(const TrackId trackId)
{
    ONLY_AUDIO_ENGINE_THREAD;

    bool removed = muse::remove_if(m_tracks, [trackId](const TrackData& track) {
        return track.trackId == trackId;
    });

    if (removed) {
        m_auxSends.erase(trackId);
    }

    if (!removed) {
        removed = muse::remove_if(m_auxTracks, [trackId](const TrackData& track) {
            return track.trackId == trackId;
        });
    }

    return removed ? make_ret(Ret::Code::Ok) : make_ret(Err::InvalidTrackId);
}

void Mixer::setAuxSends(const TrackId trackId, const AuxSendsParams& auxSends)
{
    ONLY_AUDIO_ENGINE_THREAD;
    m_auxSends[trackId] = auxSends;
}

void Mixer::onOutputSpecChanged(const OutputSpec& spec)
{
    ONLY_AUDIO_ENGINE_THREAD;
    for (auto& t : m_tracks) {
        t.chain->setOutputSpec(spec);
    }

    for (auto& t : m_auxTracks) {
        t.chain->setOutputSpec(spec);
    }
}

void Mixer::onModeChanged(const ProcessMode mode)
{
    ONLY_AUDIO_ENGINE_THREAD;
    for (const std::string& line : s_dbgLastBlocks) {
        LOGI() << "[REVERB_DBG] (last) " << line;
    }
    s_dbgLastBlocks.clear();
    g_reverbDbgBlock = 0;
    LOGI() << "[REVERB_DBG] mixer " << this << " mode -> " << to_string(mode) << ", tracks: " << m_tracks.size()
           << ", nonMuted: " << m_nonMutedTrackCount << ", idleTracks: " << m_tracksToProcessWhenIdle.size()
           << ", aux: " << m_auxTracks.size() << ", useMT: " << useMultithreading();

    for (auto& t : m_tracks) {
        t.chain->setMode(mode);
    }

    for (auto& t : m_auxTracks) {
        t.chain->setMode(mode);
    }
}

void Mixer::doSelfSendPendingNotifications()
{
    for (const TrackData& t : m_tracks) {
        t.chain->sendPendingNotifications();
    }

    for (const TrackData& t : m_auxTracks) {
        t.chain->sendPendingNotifications();
    }
}

void Mixer::process(float* outBuffer, samples_t samplesPerChannel)
{
    ONLY_AUDIO_PROC_THREAD;

    if (!m_enabled) {
        return;
    }

    const size_t outBufferSize = samplesPerChannel * m_outputSpec.audioChannelCount;

    const bool dbgOn = m_mode != ProcessMode::Playing;
    const float dbgInPeak = dbgOn ? dbgPeak(outBuffer, outBufferSize) : 0.f;
    processTrackChannels(outBufferSize, samplesPerChannel);

    std::stringstream dbg;
    if (dbgOn) {
        dbg << "mixer " << this << " thread " << std::this_thread::get_id() << " mode " << to_string(m_mode)
            << " block " << g_reverbDbgBlock.load() << " spc " << samplesPerChannel << " useMT " << useMultithreading()
            << " nonMuted " << m_nonMutedTrackCount << " outInPeak " << dbgInPeak << " tracks:";
        for (const TrackData& t : m_tracks) {
            const float peak = t.buffer.empty() ? 0.f : dbgPeak(t.buffer.data(), std::min(outBufferSize, t.buffer.size()));
            if (t.processed || peak > 0.f) {
                dbg << " " << t.trackId << "(p" << t.processed << " s" << isChainSilent(t.chain)
                    << " m" << (t.chain->control() && t.chain->control()->muted()) << " " << peak << ")";
                if (g_reverbDbgBlock < DBG_FIRST_BLOCKS && peak > 0.f && t.buffer.size() >= outBufferSize) {
                    dbg << dbgSlices(t.buffer.data(), samplesPerChannel, m_outputSpec.audioChannelCount);
                }
            }
        }
    }

    prepareAuxBuffers(outBufferSize);

    for (auto& t : m_tracks) {
        if (!t.processed) {
            continue;
        }

        //! NOTE If the signal is silent, do not write to the output buffer
        //! or the aux buffers
        if (isChainSilent(t.chain)) {
            continue;
        }

        mixOutputFromChannel(outBuffer, t.buffer.data(), outBufferSize);
        writeTrackToAuxBuffers(t.buffer.data(), outBufferSize, m_auxSends[t.trackId]);
    }

    if (dbgOn) {
        dbg << " preAuxPeak " << dbgPeak(outBuffer, outBufferSize);
        if (g_reverbDbgBlock < DBG_FIRST_BLOCKS) {
            dbg << " preAuxSlices" << dbgSlices(outBuffer, samplesPerChannel, m_outputSpec.audioChannelCount);
        }
    }
    processAuxChannels(outBuffer, samplesPerChannel);
    if (dbgOn) {
        dbg << " outPeak " << dbgPeak(outBuffer, outBufferSize);
        if (g_reverbDbgBlock < DBG_FIRST_BLOCKS) {
            dbg << " outSlices" << dbgSlices(outBuffer, samplesPerChannel, m_outputSpec.audioChannelCount);
        }
    }

    if (!dbgOn) {
        // skip
    } else if (g_reverbDbgBlock < DBG_FIRST_BLOCKS) {
        LOGI() << "[REVERB_DBG] " << dbg.str();
    } else {
        s_dbgLastBlocks.push_back(dbg.str());
        if (s_dbgLastBlocks.size() > DBG_LAST_BLOCKS) {
            s_dbgLastBlocks.pop_front();
        }
    }
    ++g_reverbDbgBlock;
}

void Mixer::processTrackChannels(size_t outBufferSize,
                                 size_t samplesPerChannel)
{
    auto processChannel = [outBufferSize, samplesPerChannel](TrackData& trackData) {
        IF_ASSERT_FAILED(trackData.chain) {
            return;
        }

        if (trackData.buffer.size() < outBufferSize) {
            trackData.buffer.resize(outBufferSize);
        }

        std::fill(trackData.buffer.begin(), trackData.buffer.begin() + outBufferSize, 0.f);
        trackData.chain->process(trackData.buffer.data(), samplesPerChannel);
        trackData.processed = true;
    };

    bool filterTracks = (m_mode == ProcessMode::Idle) && !m_tracksToProcessWhenIdle.empty();

#ifdef MUSE_THREADS_SUPPORT
    if (useMultithreading()) {
        m_trackTasks.clear();
        for (auto& t : m_tracks) {
            t.processed = false;

            if (filterTracks && !muse::contains(m_tracksToProcessWhenIdle, t.trackId)) {
                continue;
            }

            m_trackTasks.emplace_back([tPtr = &t, processChannel] {
                processChannel(*tPtr);
            });
        }
        audioTaskScheduler()->submitRealtimeTasksAndWait(m_trackTasks);
    } else
#endif
    {
        for (auto& t : m_tracks) {
            t.processed = false;

            if (filterTracks && !muse::contains(m_tracksToProcessWhenIdle, t.trackId)) {
                continue;
            }

            processChannel(t);
        }
    }
}

void Mixer::setNonMutedTrackCount(size_t count)
{
    m_nonMutedTrackCount = count;
}

bool Mixer::useMultithreading() const
{
#ifdef MUSE_THREADS_SUPPORT
    if (m_nonMutedTrackCount < MIN_TRACK_COUNT_FOR_MULTITHREADING) {
        return false;
    }

    if (m_mode == ProcessMode::Idle) {
        if (m_tracksToProcessWhenIdle.size() < MIN_TRACK_COUNT_FOR_MULTITHREADING) {
            return false;
        }
    }

    return true;
#else
    return false;
#endif
}

void Mixer::setTracksToProcessWhenIdle(const std::unordered_set<TrackId>& trackIds)
{
    ONLY_AUDIO_ENGINE_THREAD;

    m_tracksToProcessWhenIdle = trackIds;
}

void Mixer::mixOutputFromChannel(float* outBuffer, const float* inBuffer, size_t bufferSize) const
{
    IF_ASSERT_FAILED(outBuffer && inBuffer) {
        return;
    }

    for (size_t i = 0; i < bufferSize; ++i) {
        outBuffer[i] += inBuffer[i];
    }
}

void Mixer::prepareAuxBuffers(size_t outBufferSize)
{
    for (auto& aux : m_auxTracks) {
        aux.processed = false;
        if (!aux.chain->fxChain()) {
            continue;
        }
        aux.buffer.resize(outBufferSize);
        std::fill(aux.buffer.begin(), aux.buffer.begin() + outBufferSize, 0.f);
    }
}

void Mixer::writeTrackToAuxBuffers(const float* trackBuffer, size_t outBufferSize, const AuxSendsParams& auxSends)
{
    for (aux_channel_idx_t auxIdx = 0; auxIdx < auxSends.size(); ++auxIdx) {
        if (auxIdx >= m_auxTracks.size()) {
            break;
        }

        TrackData& aux = m_auxTracks.at(auxIdx);
        if (!aux.chain->fxChain()) {
            continue;
        }

        const AuxSendParams& auxSend = auxSends.at(auxIdx);
        if (!auxSend.active || muse::is_zero(auxSend.signalAmount)) {
            continue;
        }

        float* auxBuffer = aux.buffer.data();
        float signalAmount = auxSend.signalAmount;

        for (size_t i = 0; i < outBufferSize; ++i) {
            auxBuffer[i] += trackBuffer[i] * signalAmount;
        }

        aux.processed = true;
    }
}

void Mixer::processAuxChannels(float* buffer, samples_t samplesPerChannel)
{
    const size_t outBufferSize = samplesPerChannel * m_outputSpec.audioChannelCount;

    for (TrackData& aux : m_auxTracks) {
        //! NOTE Process when the aux received a signal this block (aux.processed) and/or if
        //! it's not yet silent (e.g. reverb is still ringing out)
        const size_t auxIdx = static_cast<size_t>(&aux - m_auxTracks.data());
        if (s_dbgAuxSilent.size() <= auxIdx) {
            s_dbgAuxSilent.resize(auxIdx + 1, -1);
        }

        const bool dbgAux = m_mode != ProcessMode::Playing && aux.buffer.size() >= outBufferSize;
        if (!aux.processed && isChainSilent(aux.chain)) {
            if (m_mode != ProcessMode::Playing && g_reverbDbgBlock < DBG_FIRST_BLOCKS) {
                LOGI() << "[REVERB_DBG] mixer " << this << " mode " << to_string(m_mode) << " block " << g_reverbDbgBlock.load()
                       << " aux " << auxIdx << " skipped (no input, silent)";
            }
            continue;
        }

        float* auxBuffer = aux.buffer.data();
        const float inPeak = dbgAux ? dbgPeak(auxBuffer, outBufferSize) : 0.f;

        aux.chain->process(auxBuffer, samplesPerChannel);

        const float outPeak = dbgAux ? dbgPeak(auxBuffer, outBufferSize) : 0.f;

        const int silentNow = isChainSilent(aux.chain) ? 1 : 0;
        if (dbgAux && (g_reverbDbgBlock < DBG_FIRST_BLOCKS || silentNow != s_dbgAuxSilent[auxIdx])) {
            LOGI() << "[REVERB_DBG] mixer " << this << " mode " << to_string(m_mode) << " block " << g_reverbDbgBlock.load()
                   << " aux " << auxIdx << " processed(input): " << aux.processed << " inPeak: " << inPeak
                   << " outPeak: " << outPeak << " silent: " << silentNow
                   << " outSlices" << dbgSlices(auxBuffer, samplesPerChannel, m_outputSpec.audioChannelCount);
        }
        s_dbgAuxSilent[auxIdx] = silentNow;

        //! NOTE If the signal is silent, do not write to the output buffer
        if (!isChainSilent(aux.chain)) {
            mixOutputFromChannel(buffer, auxBuffer, outBufferSize);
        }
    }
}

std::string Mixer::dump() const
{
    std::stringstream ss;
    ss << "\n";
    ss << name() << ":";

    int indent = 2;

    ss << "\n";
    ss << std::string(indent, ' ') << "tracks: " << m_tracks.size();
    for (const auto& track : m_tracks) {
        ss << "\n";
        ss << std::string(indent, ' ') << "<--[" << track.trackId << "] " << track.chain->dump();
    }

    ss << "\n";
    ss << std::string(indent, ' ') << "auxs: " << m_auxTracks.size();
    for (const auto& aux : m_auxTracks) {
        ss << "\n";
        ss << std::string(indent, ' ') << "<--[" << aux.trackId << "] " << aux.chain->dump();
    }

    return ss.str();
}
