#include <gtest/gtest.h>

#include "Activity/Features/TouchTracker.hpp"

// The de-bounce window that decides whether the watch is still on the wrist.
//
// Contact drops out for a moment whenever the watch shifts, so a loss only
// counts once it has lasted a minute. The comparison was once the wrong way
// round: a short loss read as "off", and a long one as "worn", so a watch
// taken off could stay "worn" for hours. These tests pin both sides.

using Activity::TouchTracker;

namespace
{
constexpr uint32_t kSecondMs = 1000u;
constexpr uint32_t kMinuteMs = 60u * kSecondMs;
constexpr uint32_t kHourMs   = 60u * kMinuteMs;

constexpr uint32_t kOnMs   = 5u * kMinuteMs;    // contact made
constexpr uint32_t kLostMs = 10u * kMinuteMs;   // contact lost

// Worn since kOnMs, contact lost at kLostMs.
TouchTracker contactLost()
{
    TouchTracker t;
    t.onUpdate(true, kOnMs);
    t.onUpdate(false, kLostMs);
    return t;
}
} // namespace

// --- With contact ----------------------------------------------------------

TEST(TouchTracker, WornWhileInContact)
{
    TouchTracker t;
    t.onUpdate(true, kOnMs);

    EXPECT_TRUE(t.isActuallyTouched(kOnMs));
    EXPECT_TRUE(t.isActuallyTouched(kOnMs + 8u * kHourMs));
}

// --- A short loss is ridden out --------------------------------------------

TEST(TouchTracker, StillWornThirtySecondsAfterContactIsLost)
{
    const TouchTracker t = contactLost();

    EXPECT_TRUE(t.isActuallyTouched(kLostMs + 30u * kSecondMs));
    EXPECT_FALSE(t.raw());   // the raw reading is not de-bounced
}

// --- A long one is not -----------------------------------------------------

TEST(TouchTracker, OffAtExactlySixtySeconds)
{
    const TouchTracker t = contactLost();

    EXPECT_FALSE(t.isActuallyTouched(kLostMs + kMinuteMs));
}

TEST(TouchTracker, OffAfterMoreThanSixtySeconds)
{
    const TouchTracker t = contactLost();

    EXPECT_FALSE(t.isActuallyTouched(kLostMs + 61u * kSecondMs));
}

TEST(TouchTracker, StillOffHoursLater)
{
    const TouchTracker t = contactLost();

    EXPECT_FALSE(t.isActuallyTouched(kLostMs + 8u * kHourMs));
}

// --- Contact returning -----------------------------------------------------

TEST(TouchTracker, WornAtOnceWhenContactReturns)
{
    TouchTracker t = contactLost();

    const uint32_t backMs = kLostMs + kHourMs;
    t.onUpdate(true, backMs);

    EXPECT_TRUE(t.isActuallyTouched(backMs));
}

// --- Never any contact -----------------------------------------------------

TEST(TouchTracker, NotWornWithoutContactSinceBoot)
{
    const TouchTracker t;

    EXPECT_FALSE(t.isActuallyTouched(61u * kSecondMs));
    EXPECT_FALSE(t.isActuallyTouched(8u * kHourMs));
}
