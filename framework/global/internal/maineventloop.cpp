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

#include "maineventloop.h"

using namespace muse;

// heuristic value
static const int ONE_EVENT_LOOP_INTERVAL_MS = 16;

MainEventLoop::MainEventLoop()
{
    m_timer.setInterval(ONE_EVENT_LOOP_INTERVAL_MS);
    m_timer.setSingleShot(true);
    QObject::connect(&m_timer, &QTimer::timeout, [this]() {
        if (m_callback) {
            m_callback();
        }
        m_timer.start();
    });
}

void MainEventLoop::setCallback(std::function<void()> callback)
{
    m_callback = callback;
}

void MainEventLoop::start()
{
    m_timer.start();
}

void MainEventLoop::stop()
{
    m_timer.stop();
}
