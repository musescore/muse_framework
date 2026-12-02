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

#include <map>
#include <memory>
#include <vector>

#include "async/asyncable.h"
#include "itickerprovider.h"
#include "internal/tickerprovider.h"
#include "modularity/ioc.h"
#include "timer.h"

using namespace muse;
using namespace std::chrono_literals;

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

    size_t tasksCount()
    {
        addPending();
        removePending();
        return m_tasks.size();
    }
};

//! NOTE The time is moved forward only by the test
class FakeClockTimer : public Timer
{
public:
    FakeClockTimer(time_t interval, const Clock::time_point* currentTime)
        : Timer(interval), m_currentTime(currentTime) {}

protected:
    Clock::time_point now() const override
    {
        return *m_currentTime;
    }

private:
    const Clock::time_point* m_currentTime = nullptr;
};

class Receiver : public async::Asyncable
{
};
}

class Global_TimerTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        //! NOTE The real provider (registered by the global module of the test environment) is replaced for the test
        m_originTickerProvider = modularity::globalIoc()->resolve<ITickerProvider>("utests");
        if (m_originTickerProvider) {
            modularity::globalIoc()->unregister<ITickerProvider>("utests");
        }

        m_tickerProvider = std::make_shared<TestTickerProvider>();
        modularity::globalIoc()->registerExport<ITickerProvider>("utests", m_tickerProvider);
    }

    void TearDown() override
    {
        modularity::globalIoc()->unregister<ITickerProvider>("utests");

        if (m_originTickerProvider) {
            modularity::globalIoc()->registerExport<ITickerProvider>("global", m_originTickerProvider);
        }
    }

    std::unique_ptr<FakeClockTimer> makeTimer(Timer::time_t interval)
    {
        auto timer = std::make_unique<FakeClockTimer>(interval, &m_currentTime);
        timer->onTimeout(&m_receiver, [this]() { ++m_callCount; });
        return timer;
    }

    //! NOTE Moves the time forward and runs one iteration of the event loop
    void tickAfter(Timer::time_t elapsed)
    {
        m_currentTime += elapsed;
        m_tickerProvider->tick();
    }

    std::shared_ptr<ITickerProvider> m_originTickerProvider;
    std::shared_ptr<TestTickerProvider> m_tickerProvider;
    Timer::Clock::time_point m_currentTime = Timer::Clock::time_point() + 1h;
    Receiver m_receiver;
    int m_callCount = 0;
};

TEST_F(Global_TimerTests, IsNotCalledBeforeInterval)
{
    //! GIVEN A started timer
    auto timer = makeTimer(100ms);
    timer->start();

    //! WHEN The event loop ticks before the interval has passed
    tickAfter(0ms);
    tickAfter(50ms);
    tickAfter(49ms);

    //! THEN The timer is not called
    EXPECT_EQ(m_callCount, 0);
    EXPECT_TRUE(timer->isActive());
}

TEST_F(Global_TimerTests, IsCalledWhenIntervalHasPassed)
{
    //! GIVEN A started timer
    auto timer = makeTimer(100ms);
    timer->start();

    //! WHEN The interval has passed
    tickAfter(100ms);

    //! THEN The timer is called once
    EXPECT_EQ(m_callCount, 1);
    EXPECT_TRUE(timer->isActive());
}

TEST_F(Global_TimerTests, TimeIsCountedFromStart)
{
    //! GIVEN Some time has passed before the start (the ticks of the event loop are global)
    tickAfter(70ms);
    tickAfter(70ms);

    auto timer = makeTimer(100ms);
    timer->start();

    //! WHEN Less than the interval has passed since the start
    tickAfter(99ms);

    //! THEN The timer is not called
    EXPECT_EQ(m_callCount, 0);

    //! WHEN The interval has passed since the start
    tickAfter(1ms);

    //! THEN The timer is called
    EXPECT_EQ(m_callCount, 1);
}

TEST_F(Global_TimerTests, Repeats)
{
    //! GIVEN A started timer
    auto timer = makeTimer(100ms);
    timer->start();

    //! WHEN The event loop ticks every 50 ms for 350 ms
    for (int i = 0; i < 7; ++i) {
        tickAfter(50ms);
    }

    //! THEN The timer is called at 100, 200 and 300 ms
    EXPECT_EQ(m_callCount, 3);
    EXPECT_TRUE(timer->isActive());
}

TEST_F(Global_TimerTests, DoesNotDrift)
{
    //! GIVEN A started timer
    auto timer = makeTimer(100ms);
    timer->start();

    //! WHEN The first tick is late
    tickAfter(130ms);
    EXPECT_EQ(m_callCount, 1);

    //! THEN The next deadline is counted from the previous deadline (200 ms), not from the late tick (230 ms)
    tickAfter(69ms); // 199 ms
    EXPECT_EQ(m_callCount, 1);

    tickAfter(1ms); // 200 ms
    EXPECT_EQ(m_callCount, 2);
}

TEST_F(Global_TimerTests, LateTickDoesNotCallSeveralTimes)
{
    //! GIVEN A started timer
    auto timer = makeTimer(100ms);
    timer->start();

    //! WHEN The event loop was blocked for several intervals
    tickAfter(550ms);

    //! THEN The timer is called once
    EXPECT_EQ(m_callCount, 1);

    //! AND The missed deadlines are skipped, the next one is counted from the late tick
    tickAfter(0ms);
    tickAfter(99ms); // 649 ms
    EXPECT_EQ(m_callCount, 1);

    tickAfter(1ms); // 650 ms
    EXPECT_EQ(m_callCount, 2);
}

TEST_F(Global_TimerTests, ZeroIntervalIsCalledOnEveryTick)
{
    //! GIVEN A started timer with the zero interval
    auto timer = makeTimer(0ms);
    timer->start();

    //! WHEN The event loop ticks several times
    tickAfter(0ms);
    tickAfter(0ms);
    tickAfter(16ms);

    //! THEN The timer is called on every tick
    EXPECT_EQ(m_callCount, 3);
}

TEST_F(Global_TimerTests, SingleShot)
{
    //! GIVEN A started single shot timer
    auto timer = makeTimer(100ms);
    timer->setSingleShot(true);
    EXPECT_TRUE(timer->isSingleShot());
    timer->start();

    //! WHEN The interval has passed several times
    tickAfter(100ms);

    //! THEN The timer is called once and stopped
    EXPECT_EQ(m_callCount, 1);
    EXPECT_FALSE(timer->isActive());

    tickAfter(100ms);
    tickAfter(100ms);
    EXPECT_EQ(m_callCount, 1);

    //! AND It does not occupy the ticker anymore
    EXPECT_EQ(m_tickerProvider->tasksCount(), 0);
}

TEST_F(Global_TimerTests, SingleShotCanBeStartedAgain)
{
    //! GIVEN A single shot timer that has fired
    auto timer = makeTimer(100ms);
    timer->setSingleShot(true);
    timer->start();
    tickAfter(100ms);
    ASSERT_EQ(m_callCount, 1);

    //! WHEN It is started again
    timer->start();
    tickAfter(99ms);
    EXPECT_EQ(m_callCount, 1);

    tickAfter(1ms);

    //! THEN It fires again, the interval is counted from the new start
    EXPECT_EQ(m_callCount, 2);
    EXPECT_FALSE(timer->isActive());
}

TEST_F(Global_TimerTests, Stop)
{
    //! GIVEN A started timer
    auto timer = makeTimer(100ms);
    timer->start();
    tickAfter(50ms);

    //! WHEN It is stopped before the deadline
    timer->stop();

    //! THEN It is not called anymore and does not occupy the ticker
    tickAfter(100ms);
    tickAfter(100ms);

    EXPECT_EQ(m_callCount, 0);
    EXPECT_FALSE(timer->isActive());
    EXPECT_EQ(m_tickerProvider->tasksCount(), 0);
}

TEST_F(Global_TimerTests, StopIsIdempotent)
{
    //! GIVEN A timer that has never been started
    auto timer = makeTimer(100ms);

    //! WHEN It is stopped several times
    timer->stop();
    timer->stop();

    //! THEN Nothing happens
    EXPECT_FALSE(timer->isActive());
    EXPECT_EQ(m_tickerProvider->tasksCount(), 0);
}

TEST_F(Global_TimerTests, StartWhenActiveDoesNotRestart)
{
    //! GIVEN A started timer
    auto timer = makeTimer(100ms);
    timer->start();
    tickAfter(60ms);

    //! WHEN It is started again while it is active
    timer->start();

    //! THEN The deadline is not moved and only one ticker task is used
    EXPECT_EQ(m_tickerProvider->tasksCount(), 1);

    tickAfter(40ms); // 100 ms since the first start
    EXPECT_EQ(m_callCount, 1);
}

TEST_F(Global_TimerTests, RestartAfterStop)
{
    //! GIVEN A timer that was stopped before the deadline
    auto timer = makeTimer(100ms);
    timer->start();
    tickAfter(60ms);
    timer->stop();

    //! WHEN It is started again
    timer->start();

    //! THEN The interval is counted from the new start
    tickAfter(60ms); // 120 ms since the first start
    EXPECT_EQ(m_callCount, 0);

    tickAfter(40ms); // 100 ms since the restart
    EXPECT_EQ(m_callCount, 1);
}

TEST_F(Global_TimerTests, SetIntervalWhenActiveRestarts)
{
    //! GIVEN A started timer
    auto timer = makeTimer(100ms);
    timer->start();
    tickAfter(80ms);

    //! WHEN The interval is changed while it is active
    timer->setInterval(50ms);
    EXPECT_EQ(timer->interval(), Timer::time_t(50ms));

    //! THEN The new interval is counted from the change
    tickAfter(20ms); // 100 ms since the start, but 20 ms since the change
    EXPECT_EQ(m_callCount, 0);

    tickAfter(30ms); // 50 ms since the change
    EXPECT_EQ(m_callCount, 1);

    tickAfter(50ms);
    EXPECT_EQ(m_callCount, 2);
}

TEST_F(Global_TimerTests, SetIntervalWhenInactive)
{
    //! GIVEN A timer that is not started
    auto timer = makeTimer(100ms);

    //! WHEN The interval is changed and the timer is started
    timer->setInterval(30ms);
    EXPECT_FALSE(timer->isActive());

    timer->start();

    //! THEN The new interval is used
    tickAfter(30ms);
    EXPECT_EQ(m_callCount, 1);
}

TEST_F(Global_TimerTests, OnTimeoutReplacesTheCallbackOfTheSameReceiver)
{
    //! GIVEN A timer with a callback
    auto timer = makeTimer(100ms);

    //! WHEN The same receiver subscribes again
    int secondCallCount = 0;
    timer->onTimeout(&m_receiver, [&secondCallCount]() { ++secondCallCount; });

    timer->start();
    tickAfter(100ms);

    //! THEN Only the new callback is called
    EXPECT_EQ(m_callCount, 0);
    EXPECT_EQ(secondCallCount, 1);
}

TEST_F(Global_TimerTests, IsNotCalledAfterTheReceiverIsDeleted)
{
    //! GIVEN A started timer with a receiver
    auto timer = std::make_unique<FakeClockTimer>(100ms, &m_currentTime);

    int callCount = 0;
    auto receiver = std::make_unique<Receiver>();
    timer->onTimeout(receiver.get(), [&callCount]() { ++callCount; });
    timer->start();

    //! WHEN The receiver is deleted
    receiver.reset();
    tickAfter(100ms);

    //! THEN The callback is not called
    EXPECT_EQ(callCount, 0);
}

TEST_F(Global_TimerTests, CanBeRestartedFromItsCallback)
{
    //! GIVEN A timer that is restarted from its own callback
    auto timer = std::make_unique<FakeClockTimer>(100ms, &m_currentTime);
    Timer* t = timer.get();

    timer->onTimeout(&m_receiver, [this, t]() {
        ++m_callCount;
        t->stop();
        t->start();
    });
    timer->start();

    //! WHEN It fires
    tickAfter(130ms);
    EXPECT_EQ(m_callCount, 1);

    //! THEN The next interval is counted from the restart (130 ms), not from the previous deadline
    tickAfter(99ms); // 229 ms
    EXPECT_EQ(m_callCount, 1);

    tickAfter(1ms); // 230 ms
    EXPECT_EQ(m_callCount, 2);

    EXPECT_EQ(m_tickerProvider->tasksCount(), 1);
}

TEST_F(Global_TimerTests, CanBeStoppedFromItsCallback)
{
    //! GIVEN A repeating timer that stops itself in its callback
    auto timer = std::make_unique<FakeClockTimer>(100ms, &m_currentTime);
    Timer* t = timer.get();

    timer->onTimeout(&m_receiver, [this, t]() {
        ++m_callCount;
        t->stop();
    });
    timer->start();

    //! WHEN It fires
    tickAfter(100ms);
    tickAfter(100ms);

    //! THEN It is called once
    EXPECT_EQ(m_callCount, 1);
    EXPECT_FALSE(timer->isActive());
    EXPECT_EQ(m_tickerProvider->tasksCount(), 0);
}

TEST_F(Global_TimerTests, CanBeDeletedFromItsCallback)
{
    //! GIVEN A timer that deletes itself in its callback
    std::unique_ptr<FakeClockTimer> timer = makeTimer(100ms);

    timer->onTimeout(&m_receiver, [this, &timer]() {
        ++m_callCount;
        timer.reset();
    });
    timer->start();

    //! WHEN It fires
    tickAfter(100ms);

    //! THEN It is called once, deleted, and its ticker task is removed
    EXPECT_EQ(m_callCount, 1);
    EXPECT_EQ(timer.get(), nullptr);
    EXPECT_EQ(m_tickerProvider->tasksCount(), 0);

    tickAfter(100ms);
    EXPECT_EQ(m_callCount, 1);
}

TEST_F(Global_TimerTests, CanStopAnotherTimerFromItsCallback)
{
    //! GIVEN Two timers that fire in the same tick, the first one stops the second one
    std::unique_ptr<FakeClockTimer> first = makeTimer(100ms);
    std::unique_ptr<FakeClockTimer> second = makeTimer(100ms);

    int secondCallCount = 0;
    second->onTimeout(&m_receiver, [&secondCallCount]() { ++secondCallCount; });
    first->onTimeout(&m_receiver, [this, &second]() {
        ++m_callCount;
        second->stop();
    });

    first->start();
    second->start();

    //! WHEN They fire
    tickAfter(100ms);

    //! THEN The second one is not called
    EXPECT_EQ(m_callCount, 1);
    EXPECT_EQ(secondCallCount, 0);
    EXPECT_FALSE(second->isActive());
}

TEST_F(Global_TimerTests, CanDeleteAnotherTimerFromItsCallback)
{
    //! GIVEN Two timers that fire in the same tick, the first one deletes the second one
    std::unique_ptr<FakeClockTimer> first = makeTimer(100ms);
    std::unique_ptr<FakeClockTimer> second = makeTimer(100ms);

    int secondCallCount = 0;
    second->onTimeout(&m_receiver, [&secondCallCount]() { ++secondCallCount; });
    first->onTimeout(&m_receiver, [this, &second]() {
        ++m_callCount;
        second.reset();
    });

    first->start();
    second->start();

    //! WHEN They fire
    tickAfter(100ms);

    //! THEN The deleted one is not called and its ticker task is removed
    EXPECT_EQ(m_callCount, 1);
    EXPECT_EQ(secondCallCount, 0);
    EXPECT_EQ(second.get(), nullptr);
    EXPECT_EQ(m_tickerProvider->tasksCount(), 1);

    tickAfter(100ms);
    EXPECT_EQ(m_callCount, 2);
    EXPECT_EQ(secondCallCount, 0);
}

TEST_F(Global_TimerTests, DeletionStopsTheTimer)
{
    //! GIVEN A started timer
    auto timer = makeTimer(100ms);
    timer->start();
    ASSERT_EQ(m_tickerProvider->tasksCount(), 1);

    //! WHEN It is deleted
    timer.reset();

    //! THEN Its ticker task is removed
    EXPECT_EQ(m_tickerProvider->tasksCount(), 0);

    tickAfter(100ms);
    EXPECT_EQ(m_callCount, 0);
}

TEST_F(Global_TimerTests, SeveralTimersAreIndependent)
{
    //! GIVEN Two timers with different intervals started at different times
    auto timer1 = makeTimer(100ms);
    timer1->start();

    tickAfter(30ms);

    int callCount2 = 0;
    auto timer2 = std::make_unique<FakeClockTimer>(50ms, &m_currentTime);
    timer2->onTimeout(&m_receiver, [&callCount2]() { ++callCount2; });
    timer2->start();

    //! WHEN The time passes
    tickAfter(50ms); // 80 ms: timer2 at 50 ms
    EXPECT_EQ(m_callCount, 0);
    EXPECT_EQ(callCount2, 1);

    tickAfter(20ms); // 100 ms: timer1 at 100 ms
    EXPECT_EQ(m_callCount, 1);
    EXPECT_EQ(callCount2, 1);

    tickAfter(30ms); // 130 ms: timer2 at 100 ms
    EXPECT_EQ(m_callCount, 1);
    EXPECT_EQ(callCount2, 2);

    //! AND Stopping one of them does not affect the other
    timer2->stop();
    tickAfter(70ms); // 200 ms
    EXPECT_EQ(m_callCount, 2);
    EXPECT_EQ(callCount2, 2);
}

TEST_F(Global_TimerTests, SecondsSinceStart)
{
    //! GIVEN A started timer
    auto timer = makeTimer(100ms);
    timer->start();

    //! WHEN 1.5 seconds have passed
    tickAfter(1500ms);

    //! THEN It is reported
    EXPECT_FLOAT_EQ(timer->secondsSinceStart(), 1.5f);
}
