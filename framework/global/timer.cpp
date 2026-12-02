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

#include "timer.h"

using namespace muse;

Timer::Timer(time_t interval)
    : m_interval(interval) {}

Timer::~Timer()
{
    stop();
}

void Timer::setInterval(time_t interval)
{
    m_interval = interval;

    if (m_active) {
        m_deadline = now() + m_interval;
    }
}

Timer::time_t Timer::interval() const
{
    return m_interval;
}

void Timer::setSingleShot(bool singleShot)
{
    m_singleShot = singleShot;
}

bool Timer::isSingleShot() const
{
    return m_singleShot;
}

void Timer::onTimeout(const async::Asyncable* receiver, Callback callback)
{
    m_notification.onNotify(receiver, std::move(callback), async::Asyncable::Mode::SetReplace);
}

void Timer::start()
{
    if (m_active) {
        return;
    }

    m_active = true;
    m_started = now();
    m_deadline = m_started + m_interval;

    //! NOTE The interval 0 means every tick
    m_ticker.start(0, [this]() { onTick(); }, Ticker::Mode::Repeat);
}

void Timer::stop()
{
    if (!m_active) {
        return;
    }

    m_active = false;
    m_ticker.stop();
}

bool Timer::isActive() const
{
    return m_active;
}

Timer::Clock::time_point Timer::now() const
{
    return Clock::now();
}

float Timer::secondsSinceStart() const
{
    std::chrono::duration<float, std::ratio<1> > diff(now() - m_started);
    return diff.count();
}

void Timer::onTick()
{
    if (!m_active) {
        return;
    }

    const Clock::time_point currentTime = now();
    if (currentTime < m_deadline) {
        return;
    }

    if (m_singleShot) {
        stop();
    } else {
        // the next deadline is counted from the previous one, so the timer does not drift;
        // if the tick was late for more than the interval, do not call it several times in a row
        m_deadline += m_interval;
        if (m_deadline <= currentTime) {
            m_deadline = currentTime + m_interval;
        }
    }

    //! NOTE The callback can delete the timer, so the notification is copied and nothing is accessed after the call
    async::Notification notification = m_notification;
    notification.notify();
}
