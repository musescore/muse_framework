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

#include <chrono>
#include <functional>

#include "async/notification.h"
#include "async/asyncable.h"
#include "ticker.h"

namespace muse {
/*!
 * muse::Timer
 * It is driven by ITickerProvider: on every tick of the event loop it checks how much time has passed since the start,
 * so it does not use a separate thread. Because of that it must be used on the thread of ITickerProvider (the main thread),
 * and its accuracy is the tick of the event loop (about 16 ms).
 * usage:
 *      auto timer = new Timer(std::chrono::milliseconds(20));
 *      timer->onTimeout(this, []() { LOGI() << "Timer call";});
 *      timer->start();
 */
class Timer
{
public:
    using time_t = std::chrono::microseconds;
    using Clock = std::chrono::steady_clock;

    explicit Timer(time_t interval);
    virtual ~Timer();

    Timer(const Timer&) = delete;
    Timer& operator=(const Timer&) = delete;

    //! NOTE If the timer is active, it is restarted with the new interval
    void setInterval(time_t interval);
    time_t interval() const;

    void setSingleShot(bool singleShot);
    bool isSingleShot() const;

    using Callback = std::function<void ()>;
    void onTimeout(const async::Asyncable* receiver, Callback callback);

    void start();
    void stop();

    bool isActive() const;
    float secondsSinceStart() const;

protected:
    //! NOTE The current time, can be overridden in tests
    virtual Clock::time_point now() const;

private:
    void onTick();

    time_t m_interval;
    bool m_singleShot = false;
    bool m_active = false;
    async::Notification m_notification;
    Clock::time_point m_started;
    Clock::time_point m_deadline;
    Ticker m_ticker;
};
}
