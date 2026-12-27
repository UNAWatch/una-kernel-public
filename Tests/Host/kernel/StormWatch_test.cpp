/**
 * @file StormWatch_test.cpp
 * @brief When a falling barometer is a storm, and when it is only a climb.
 */

#include <gtest/gtest.h>

#include "StormWatch.hpp"

namespace {

struct Watch {
    StormWatch storm;
    float      hPa   = 1013.0f;
    uint32_t   steps = 0;

    /// Warnings within 'minutes', each changing the pressure by 'perMin'.
    int run(int minutes, float perMin, uint32_t stepsPerMin = 0)
    {
        int warnings = 0;
        for (int i = 0; i < minutes; ++i) {
            hPa += perMin;
            steps += stepsPerMin;
            warnings += storm.update(hPa, steps);
        }
        return warnings;
    }
};

TEST(StormWatch, WarnsOnAFastFallOnly)
{
    EXPECT_EQ(Watch().run(180, -5.0f / 180), 1);
    EXPECT_EQ(Watch().run(24 * 60, -3.5f / 180), 0);
    EXPECT_EQ(Watch().run(24 * 60, 5.0f / 180), 0);
    EXPECT_EQ(Watch().run(24 * 60, 0.0f), 0);
}

TEST(StormWatch, SeesAFallAfterARise)
{
    Watch w;
    EXPECT_EQ(w.run(300, 3.0f / 180), 0);
    EXPECT_EQ(w.run(180, -5.0f / 180), 1);
}

TEST(StormWatch, ClimbsAreNotWeather)
{
    Watch lift;
    EXPECT_EQ(lift.run(10, -1.0f), 0);              // 80 m up
    Watch hike;
    EXPECT_EQ(hike.run(180, -0.09f, 90), 0);        // a gentle slope for hours
    Watch arm;
    for (int i = 0; i < 300; ++i) {
        EXPECT_EQ(arm.run(1, (i % 2) ? 0.08f : -0.08f), 0);
    }
}

TEST(StormWatch, ClimbDuringAStormDoesNotHideIt)
{
    Watch w;
    EXPECT_EQ(w.run(80, -5.0f / 180), 0);
    EXPECT_EQ(w.run(1, 6.0f), 0);                   // 50 m down by lift
    EXPECT_EQ(w.run(90, -5.0f / 180), 1);
}

TEST(StormWatch, OneWarningPerThreeHours)
{
    Watch w;
    EXPECT_EQ(w.run(9 * 60, -9.0f / 180), 3);
}

TEST(StormWatch, SurvivesMissingReadingsAndMidnight)
{
    Watch w;
    EXPECT_FALSE(w.storm.update(NAN, 5000));
    w.steps = 12000;
    EXPECT_EQ(w.run(80, -5.0f / 180), 0);
    EXPECT_FALSE(w.storm.update(NAN, 12000));
    w.steps = 0;                                    // the day's steps start over
    EXPECT_EQ(w.run(90, -5.0f / 180), 1);
}

} // namespace
