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
#include <gtest/gtest.h>

#include <functional>

#include "internal/tickerprovider.h"

using namespace muse;

namespace {
//! NOTE The real TickerProvider, but it ticks only when the test asks for it
class TestTickerProvider : public TickerProvider
{
public:
    TestTickerProvider()
    {
        //! NOTE The QTimer is created, but it does not fire, because the tests do not run the event loop
        start();
    }

    void tick()
    {
        process();
    }
};

ITickerProvider::Task makeTask(const std::function<void()>& call, bool repeat = true)
{
    ITickerProvider::Task task;
    task.interval = 0;
    task.repeat = repeat;
    task.call = call;
    return task;
}
}

class Global_TickerProviderTests : public ::testing::Test
{
protected:
    TestTickerProvider m_provider;
};

TEST_F(Global_TickerProviderTests, TaskRemovedByAnotherTaskInTheSamePassIsNotCalled)
{
    //! GIVEN Two tasks, the first one removes the second one
    //! (as when a timer deletes another timer, whose task holds a pointer to it)
    int firstCallCount = 0;
    int secondCallCount = 0;
    uint32_t secondId = 0;

    m_provider.addTask(makeTask([&]() {
        ++firstCallCount;
        m_provider.removeTask(secondId);
    }));
    secondId = m_provider.addTask(makeTask([&]() { ++secondCallCount; }));

    //! WHEN They are processed
    m_provider.tick();

    //! THEN The removed one is not called
    EXPECT_EQ(firstCallCount, 1);
    EXPECT_EQ(secondCallCount, 0);

    m_provider.tick();
    EXPECT_EQ(firstCallCount, 2);
    EXPECT_EQ(secondCallCount, 0);
}

TEST_F(Global_TickerProviderTests, TaskCanRemoveItself)
{
    //! GIVEN A repeating task that removes itself
    int callCount = 0;
    uint32_t id = 0;

    id = m_provider.addTask(makeTask([&]() {
        ++callCount;
        m_provider.removeTask(id);
    }));

    //! WHEN It is processed several times
    m_provider.tick();
    m_provider.tick();

    //! THEN It is called once
    EXPECT_EQ(callCount, 1);
}

TEST_F(Global_TickerProviderTests, TaskCanBeReplacedFromItsCall)
{
    //! GIVEN A task that removes itself and adds a new one (as when a timer is restarted from its callback)
    int oldCallCount = 0;
    int newCallCount = 0;
    uint32_t id = 0;

    id = m_provider.addTask(makeTask([&]() {
        ++oldCallCount;
        m_provider.removeTask(id);
        m_provider.addTask(makeTask([&]() { ++newCallCount; }));
    }));

    //! WHEN It is processed
    m_provider.tick();

    //! THEN The new task is called from the next pass
    EXPECT_EQ(oldCallCount, 1);
    EXPECT_EQ(newCallCount, 0);

    m_provider.tick();
    EXPECT_EQ(oldCallCount, 1);
    EXPECT_EQ(newCallCount, 1);
}

TEST_F(Global_TickerProviderTests, SingleShotTaskIsCalledOnce)
{
    //! GIVEN A single shot task
    int callCount = 0;
    m_provider.addTask(makeTask([&]() { ++callCount; }, /*repeat*/ false));

    //! WHEN It is processed several times
    m_provider.tick();
    m_provider.tick();

    //! THEN It is called once
    EXPECT_EQ(callCount, 1);
}
