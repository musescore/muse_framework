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

#include "tickerprovider.h"

using namespace muse;

static uint32_t newTaskId()
{
    static uint32_t lastId = 0;
    ++lastId;
    return lastId;
}

uint32_t TickerProvider::addTask(const Task& task)
{
    uint32_t taskId = newTaskId();
    m_pendingToAdd.insert({ taskId, task });
    return taskId;
}

void TickerProvider::removeTask(const uint32_t& taskId)
{
    m_pendingToRemove.push_back(taskId);
}

void TickerProvider::addPending()
{
    for (const auto& p : m_pendingToAdd) {
        m_tasks.insert({ p.first, p.second });
    }
    m_pendingToAdd.clear();
}

void TickerProvider::removePending()
{
    for (uint32_t taskId : m_pendingToRemove) {
        auto it = m_tasks.find(taskId);
        if (it != m_tasks.end()) {
            m_tasks.erase(it);
        }
    }
    m_pendingToRemove.clear();
}

bool TickerProvider::isPendingToRemove(uint32_t taskId) const
{
    return std::find(m_pendingToRemove.begin(), m_pendingToRemove.end(), taskId) != m_pendingToRemove.end();
}

void TickerProvider::process()
{
    addPending();

    removePending();

    for (auto& p : m_tasks) {
        //! NOTE A task can be removed by the call of another task during this pass,
        //! for example, when one timer deletes another one
        if (isPendingToRemove(p.first)) {
            continue;
        }

        Task& task = p.second;
        if (task.interval == 0 || m_ticks % task.interval == 0) {
            task.call();

            if (!task.repeat) {
                m_pendingToRemove.push_back(p.first);
            }
        }
    }

    removePending();

    ++m_ticks;
}
