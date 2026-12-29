/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#pragma once

#include <map>
#include <set>
#include <span>
#include <vector>

#include "global/async/asyncable.h"
#include "mpe/events.h"

#include "audio/common/audiosanitizer.h"
#include "audio/common/audiotypes.h"

namespace muse::audio::engine {
template<class ... Types>
class AbstractEventSequencer : public async::Asyncable
{
public:
    using EventType = std::variant<Types...>;
    using EventSequence = std::vector<EventType>;
    using EventSequenceMap = std::map<msecs_t, EventSequence>;
    using ForwardEntry = std::pair<msecs_t, EventSequence>;
    using ForwardResult = std::span<const ForwardEntry>;

    typedef typename EventSequenceMap::const_iterator SequenceIterator;
    typedef typename EventSequence::const_iterator EventIterator;

    AbstractEventSequencer()
    {
        m_forwardResult.reserve(16);
        resetAllIterators();
    }

    virtual ~AbstractEventSequencer()
    {
        m_playbackData.mainStream.disconnect(this);
        m_playbackData.offStream.disconnect(this);
    }

    void load(const mpe::PlaybackData& data)
    {
        ONLY_AUDIO_ENGINE_THREAD;

        m_playbackData = data;

        m_playbackData.mainStream.onReceive(this, [this](const mpe::PlaybackEventsMap& events,
                                                         const mpe::DynamicAutomationLayers& dynamics) {
            m_playbackData.originEvents = events;
            m_playbackData.dynamics = dynamics;
            m_shouldUpdateMainStreamEvents = true;

            if (m_isActive || m_updateMainStreamWhenInactive) {
                updateMainStream();
            }
        });

        m_playbackData.offStream.onReceive(this, [this](const mpe::PlaybackEventsMap& events,
                                                        bool flush) {
            if (flush) {
                flushOffstream();
            }

            updateOffStreamEvents(events);
        });

        updateMainStreamEvents(data.originEvents, data.dynamics);
    }

    const mpe::PlaybackData& playbackData() const
    {
        return m_playbackData;
    }

    void updateMainStream()
    {
        if (m_shouldUpdateMainStreamEvents) {
            updateMainStreamEvents(m_playbackData.originEvents, m_playbackData.dynamics);
            m_shouldUpdateMainStreamEvents = false;
        }
    }

    void setUpdateMainStreamWhenInactive(bool update)
    {
        m_updateMainStreamWhenInactive = update;
    }

    void flushOffstream()
    {
        if (m_offStreamEvents.empty()) {
            return;
        }

        m_offStreamEvents.clear();
        updateOffSequenceIterator();

        if (m_onOffStreamFlushed) {
            m_onOffStreamFlushed();
        }
    }

    void setActive(const bool active)
    {
        if (m_isActive == active) {
            return;
        }

        m_isActive = active;

        if (m_isActive) {
            updateMainStream();
        }
    }

    bool isActive() const
    {
        return m_isActive;
    }

    void setPlaybackPosition(const msecs_t newPlaybackPosition)
    {
        ONLY_AUDIO_ENGINE_THREAD;

        m_playbackPosition = newPlaybackPosition;
        resetAllIterators();
    }

    msecs_t playbackPosition() const
    {
        ONLY_AUDIO_ENGINE_THREAD;

        return m_playbackPosition;
    }

    using OnFlushedCallback = std::function<void ()>;

    void setOnOffStreamFlushed(OnFlushedCallback flushed)
    {
        ONLY_AUDIO_ENGINE_THREAD;

        m_onOffStreamFlushed = flushed;
    }

    void setOnMainStreamFlushed(OnFlushedCallback flushed)
    {
        ONLY_AUDIO_ENGINE_THREAD;

        m_onMainStreamFlushed = flushed;
    }

    // Valid until the next movePlaybackForward() call
    ForwardResult movePlaybackForward(const msecs_t nextMsecs)
    {
        ONLY_AUDIO_ENGINE_THREAD;

        m_forwardResultSize = 0;

        if (!m_isActive) {
            forwardSequence(m_offstreamPosition);

            if (m_currentOffSequenceIt == m_offStreamEvents.cend()) {
                return forwardResult();
            }

            m_offstreamPosition += nextMsecs;
            advanceOffStream();

            return forwardResult();
        }

        // Empty sequence means to continue the previous sequence
        forwardSequence(m_playbackPosition);
        m_playbackPosition += nextMsecs;

        if (m_currentMainSequenceIt == m_mainStreamEvents.cend()) {
            return forwardResult();
        }

        advanceMainStream();

        return forwardResult();
    }

protected:
    virtual void updateMainStreamEvents(const mpe::PlaybackEventsMap& events, const mpe::DynamicAutomationLayers& dynamics) = 0;
    virtual void updateOffStreamEvents(const mpe::PlaybackEventsMap& events) = 0;

    void resetAllIterators()
    {
        updateMainSequenceIterator();
        updateOffSequenceIterator();
    }

    void updateMainSequenceIterator()
    {
        m_currentMainSequenceIt = m_mainStreamEvents.lower_bound(m_playbackPosition);
    }

    void updateOffSequenceIterator()
    {
        m_currentOffSequenceIt = m_offStreamEvents.cbegin();
        m_offstreamPosition = 0;
    }

    void advanceMainStream()
    {
        while (m_currentMainSequenceIt != m_mainStreamEvents.end()
               && m_currentMainSequenceIt->first <= m_playbackPosition) {
            EventSequence& sequence = forwardSequence(m_currentMainSequenceIt->first);
            sequence.insert(sequence.end(), m_currentMainSequenceIt->second.cbegin(),
                            m_currentMainSequenceIt->second.cend());
            m_currentMainSequenceIt = std::next(m_currentMainSequenceIt);
        }
    }

    void advanceOffStream()
    {
        if (m_offStreamEvents.empty()) {
            return;
        }

        while (m_currentOffSequenceIt != m_offStreamEvents.end()
               && m_currentOffSequenceIt->first <= m_offstreamPosition) {
            EventSequence& sequence = forwardSequence(m_currentOffSequenceIt->first);
            sequence.insert(sequence.end(), std::make_move_iterator(m_currentOffSequenceIt->second.begin()),
                            std::make_move_iterator(m_currentOffSequenceIt->second.end()));
            m_currentOffSequenceIt = m_offStreamEvents.erase(m_currentOffSequenceIt);
        }

        if (m_currentOffSequenceIt == m_offStreamEvents.end()) {
            m_offstreamPosition = 0;
        }
    }

    mutable msecs_t m_playbackPosition = 0;
    mutable msecs_t m_offstreamPosition = 0;

    SequenceIterator m_currentMainSequenceIt;
    SequenceIterator m_currentOffSequenceIt;
    EventSequenceMap m_mainStreamEvents;
    EventSequenceMap m_offStreamEvents;

    mpe::PlaybackData m_playbackData;

    bool m_isActive = false;

    OnFlushedCallback m_onOffStreamFlushed;
    OnFlushedCallback m_onMainStreamFlushed;

private:
    EventSequence& forwardSequence(msecs_t timestamp)
    {
        if (m_forwardResultSize > 0) {
            ForwardEntry& last = m_forwardResult[m_forwardResultSize - 1];
            if (last.first == timestamp) {
                return last.second;
            }
        }

        if (m_forwardResultSize == m_forwardResult.size()) {
            m_forwardResult.emplace_back();
        }

        ForwardEntry& entry = m_forwardResult[m_forwardResultSize++];
        entry.first = timestamp;
        entry.second.clear();
        return entry.second;
    }

    ForwardResult forwardResult() const
    {
        return ForwardResult(m_forwardResult.data(), m_forwardResultSize);
    }

    bool m_shouldUpdateMainStreamEvents = false;
    bool m_updateMainStreamWhenInactive = false;

    std::vector<ForwardEntry> m_forwardResult;
    size_t m_forwardResultSize = 0;
};
}
