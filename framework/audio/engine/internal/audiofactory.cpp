/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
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

#include "audiofactory.h"

#include "audio/common/audioerrors.h"

#include "nodes/eventaudionode.h"

using namespace muse;
using namespace muse::audio;
using namespace muse::audio::engine;

AudioResourceMetaList AudioFactory::availableInputResources() const
{
    return synthResolver()->resolveAvailableResources();
}

SoundPresetList AudioFactory::availableSoundPresets(const AudioResourceMeta& resourceMeta) const
{
    return synthResolver()->resolveAvailableSoundPresets(resourceMeta);
}

AudioResourceMetaList AudioFactory::availableOutputResources() const
{
    return fxResolver()->resolveAvailableResources();
}

RetVal<synth::ISynthesizerPtr> AudioFactory::makeSynth(const AudioCtxId ctxId, const TrackId trackId, const AudioInputParams& params,
                                                       const PlaybackSetupData& setupData) const
{
    auto synth = synthResolver()->resolveSynth(ctxId, trackId, params, audioEngine()->outputSpec(), setupData);
    if (!synth) {
        return RetVal<synth::ISynthesizerPtr>::make_ret(Err::InvalidSynth);
    }
    return RetVal<synth::ISynthesizerPtr>::make_ok(synth);
}

RetVal<synth::ISynthesizerPtr> AudioFactory::makeDefaultSynth(const AudioCtxId ctxId, const TrackId trackId) const
{
    auto synth = synthResolver()->resolveDefaultSynth(ctxId, trackId);
    if (!synth) {
        return RetVal<synth::ISynthesizerPtr>::make_ret(Err::InvalidSynth);
    }
    return RetVal<synth::ISynthesizerPtr>::make_ok(synth);
}

RetVal<AudioSourceNodePtr> AudioFactory::makeEventSource(const AudioCtxId ctxId, const TrackId trackId,
                                                         const mpe::PlaybackData& playbackData,
                                                         const AudioInputParams& params,
                                                         const std::function<void()> onOffStreamReceived) const
{
    EventAudioNodePtr source = std::make_shared<EventAudioNode>(ctxId, trackId, playbackData, onOffStreamReceived);
    source->setOutputSpec(audioEngine()->outputSpec());
    source->applyInputParams(params);
    return RetVal<AudioSourceNodePtr>::make_ok(source);
}

IFxProcessorPtr AudioFactory::makeFx(const AudioCtxId ctxId, const TrackId trackId, const AudioFxParams& fxParams) const
{
    return fxResolver()->makeFx(ctxId, trackId, fxParams, audioEngine()->outputSpec());
}
