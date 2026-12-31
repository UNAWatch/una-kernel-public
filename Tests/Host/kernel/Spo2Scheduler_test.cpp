#include <gtest/gtest.h>

#include "SensorLayer/Sensors/Body/Spo2Scheduler.hpp"

using Sensor::Spo2Scheduler;

namespace
{

constexpr uint32_t kT0 = 100000;

/// Batches once a second from `from` up to and including `to`
void feedAccel(Spo2Scheduler& s, uint32_t from, uint32_t to)
{
    for (uint32_t left = to - from; left > 0; left -= (left < 1000 ? left : 1000)) {
        s.onAccel(to - left);
    }
    s.onAccel(to);
}

Spo2Scheduler measuring()
{
    Spo2Scheduler s;
    feedAccel(s, kT0 - Spo2Scheduler::kStillMs, kT0);
    EXPECT_TRUE(s.update(kT0, true, true, true));
    return s;
}

} // namespace

TEST(Spo2Scheduler, StartsOnlyWhenWantedWornAndWithAHeartRate)
{
    Spo2Scheduler s;
    feedAccel(s, kT0 - Spo2Scheduler::kStillMs, kT0);
    EXPECT_FALSE(s.update(kT0, false, true, true));
    EXPECT_FALSE(s.update(kT0, true, false, true));
    EXPECT_FALSE(s.update(kT0, true, true, false));
    EXPECT_TRUE(s.update(kT0, true, true, true));
}

TEST(Spo2Scheduler, ReportsTheLastReadingThenWaitsForTheInterval)
{
    Spo2Scheduler s = measuring();
    for (uint8_t i = 1; i < Spo2Scheduler::kReadings; ++i) {
        EXPECT_FALSE(s.onReading(kT0 + i, 97.0f));
    }
    EXPECT_TRUE(s.onReading(kT0 + 1000, 97.0f));
    EXPECT_FALSE(s.isMeasuring());

    const uint32_t due = kT0 + 1000 + Spo2Scheduler::kIntervalMs;
    feedAccel(s, kT0, due - 1);
    EXPECT_FALSE(s.update(due - 1, true, true, true));
    EXPECT_TRUE(s.update(due, true, true, true));
}

TEST(Spo2Scheduler, MovementAbandonsAndHoldsOffUntilStill)
{
    Spo2Scheduler s = measuring();
    s.onMotion(kT0 + 1000);
    EXPECT_FALSE(s.isMeasuring());
    EXPECT_FALSE(s.onReading(kT0 + 1001, 97.0f));

    const uint32_t retry = kT0 + 1000 + Spo2Scheduler::kRetryMs;
    feedAccel(s, kT0, retry);
    s.onMotion(retry - 1);
    EXPECT_FALSE(s.update(retry, true, true, true));
    feedAccel(s, retry, retry - 1 + Spo2Scheduler::kStillMs);
    EXPECT_TRUE(s.update(retry - 1 + Spo2Scheduler::kStillMs, true, true, true));
}

TEST(Spo2Scheduler, GivesUpAfterTheTimeout)
{
    Spo2Scheduler s = measuring();
    feedAccel(s, kT0, kT0 + Spo2Scheduler::kTimeoutMs - 1);
    EXPECT_TRUE(s.update(kT0 + Spo2Scheduler::kTimeoutMs - 1, true, true, false));
    EXPECT_FALSE(s.update(kT0 + Spo2Scheduler::kTimeoutMs, true, true, false));
}

TEST(Spo2Scheduler, ToleratesABriefLossOfContactOnly)
{
    Spo2Scheduler s = measuring();
    feedAccel(s, kT0, kT0 + Spo2Scheduler::kUntouchedGraceMs);
    EXPECT_TRUE(s.update(kT0 + Spo2Scheduler::kUntouchedGraceMs, true, false, true));
    EXPECT_FALSE(s.update(kT0 + Spo2Scheduler::kUntouchedGraceMs + 1, true, false, true));
}

TEST(Spo2Scheduler, StopsWhenNoLongerWanted)
{
    Spo2Scheduler s = measuring();
    EXPECT_FALSE(s.update(kT0 + 1, false, true, true));
}

TEST(Spo2Scheduler, SurvivesTheTickWrapping)
{
    Spo2Scheduler s;
    const uint32_t start = UINT32_MAX - 5;
    feedAccel(s, start - Spo2Scheduler::kStillMs, start);
    EXPECT_TRUE(s.update(start, true, true, true));
    EXPECT_TRUE(s.update(start + 100, true, true, true));
}

TEST(Spo2Scheduler, NeedsStillnessToHaveBeenObserved)
{
    Spo2Scheduler s;
    EXPECT_FALSE(s.update(kT0, true, true, true));

    feedAccel(s, kT0, kT0 + Spo2Scheduler::kStillMs - 1);
    EXPECT_FALSE(s.update(kT0 + Spo2Scheduler::kStillMs - 1, true, true, true));
    EXPECT_TRUE(s.update(kT0 + Spo2Scheduler::kStillMs, true, true, true));

    s.abort(kT0 + Spo2Scheduler::kStillMs);
    s.resetStillness();
    EXPECT_FALSE(s.update(kT0 + Spo2Scheduler::kRetryMs * 2, true, true, true));
}

TEST(Spo2Scheduler, IgnoresImplausibleReadings)
{
    Spo2Scheduler s = measuring();
    for (int i = 0; i < 2 * Spo2Scheduler::kReadings; ++i) {
        EXPECT_FALSE(s.onReading(kT0 + i, 0.0f));
        EXPECT_FALSE(s.onReading(kT0 + i, 101.0f));
    }
    EXPECT_TRUE(s.isMeasuring());
}

TEST(Spo2Scheduler, BacksOffAfterEachTimeoutUpToALimit)
{
    Spo2Scheduler s = measuring();
    uint32_t start = kT0;
    uint32_t wait  = Spo2Scheduler::kRetryMs;

    for (int i = 0; i < 8; ++i) {
        const uint32_t end = start + Spo2Scheduler::kTimeoutMs;
        feedAccel(s, start, end);
        EXPECT_FALSE(s.update(end, true, true, true));
        feedAccel(s, end, end + wait - 1);
        EXPECT_FALSE(s.update(end + wait - 1, true, true, true));
        start = end + wait;
        EXPECT_TRUE(s.update(start, true, true, true));
        wait = (wait * 2 > Spo2Scheduler::kMaxRetryMs) ? Spo2Scheduler::kMaxRetryMs : wait * 2;
    }
    EXPECT_EQ(wait, Spo2Scheduler::kMaxRetryMs);
}

TEST(Spo2Scheduler, EndsWhenTheAccelerometerGoesSilent)
{
    Spo2Scheduler s = measuring();
    EXPECT_TRUE(s.update(kT0 + Spo2Scheduler::kAccelMaxGapMs, true, true, true));
    EXPECT_FALSE(s.update(kT0 + Spo2Scheduler::kAccelMaxGapMs + 1, true, true, true));

    // Silent when next due: no start until it is back and stillness was seen again
    const uint32_t back = kT0 + 2 * Spo2Scheduler::kRetryMs;
    EXPECT_FALSE(s.update(back, true, true, true));
    feedAccel(s, back, back + Spo2Scheduler::kStillMs - 1);
    EXPECT_FALSE(s.update(back + Spo2Scheduler::kStillMs - 1, true, true, true));
    EXPECT_TRUE(s.update(back + Spo2Scheduler::kStillMs, true, true, true));
}
