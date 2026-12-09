/**
 * Host unit tests for the scan-session deadline arithmetic.
 *
 * Two rules are pinned here because both are silent when wrong: a duration the
 * signed comparison cannot represent, and a timer scheduled past the session
 * deadline (which keeps the radio owned after the app expects it back).
 */

#include <cstdint>

#include <gtest/gtest.h>

#include "Components/External/BLE/Accessory/BeaconSessionTiming.hpp"

namespace {

using Ble::boundBeaconDelay;
using Ble::isBeaconDurationSupported;
using Ble::kMaxBeaconDurationMs;
using Ble::kMinBeaconTimerMs;

TEST(BeaconSessionTiming, DurationFitsSignedDeadline)
{
    EXPECT_TRUE(isBeaconDurationSupported(0u));          // unbounded
    EXPECT_TRUE(isBeaconDurationSupported(1u));
    EXPECT_TRUE(isBeaconDurationSupported(kMaxBeaconDurationMs));

    // One millisecond more does not fit the signed difference; with the old
    // check it was read as already elapsed and ended the session immediately.
    EXPECT_FALSE(isBeaconDurationSupported(kMaxBeaconDurationMs + 1u));
    EXPECT_FALSE(isBeaconDurationSupported(0x80000001u));
    EXPECT_FALSE(isBeaconDurationSupported(0xFFFFFFFFu));
}

TEST(BeaconSessionTiming, UnboundedKeepsRequestedDelay)
{
    EXPECT_EQ(60000u, boundBeaconDelay(1000u, 0u, 60000u));
}

TEST(BeaconSessionTiming, ShorterDelayIsUnchanged)
{
    // 10 s left, 1 s requested: keep 1 s.
    EXPECT_EQ(1000u, boundBeaconDelay(1000u, 11000u, 1000u));
}

TEST(BeaconSessionTiming, LongDelayStopsAtDeadline)
{
    // The finding's case: a 2 s session, 1 s burst, 60 s gap. When the burst
    // ends at t=1000 only 1 s of the session is left, so the gap becomes 1 s
    // and the radio is released at the deadline rather than 59 s late.
    EXPECT_EQ(1000u, boundBeaconDelay(1000u, 2000u, 60000u));
}

TEST(BeaconSessionTiming, DeadlineReachedFiresPromptly)
{
    EXPECT_EQ(kMinBeaconTimerMs, boundBeaconDelay(3000u, 3000u, 1000u));
}

TEST(BeaconSessionTiming, PastDeadlineFiresPromptly)
{
    EXPECT_EQ(kMinBeaconTimerMs, boundBeaconDelay(5000u, 3000u, 1000u));
}

TEST(BeaconSessionTiming, TickWrapIsSignedDifference)
{
    // now is just before the 32-bit tick wraps; deadline is 512 ms after it.
    const uint32_t now = 0xFFFFFF00u;
    const uint32_t deadline = 0x00000100u;
    EXPECT_EQ(512u, boundBeaconDelay(now, deadline, 60000u));
    EXPECT_EQ(200u, boundBeaconDelay(now, deadline, 200u));
}

}  // namespace
