/**
 * @file FaceData_test.cpp
 * @brief The estimates and sun times shown on the watch face.
 */

#include <gtest/gtest.h>

#include "FaceData.hpp"

namespace {

void expectSun(float lat, float lon, int yearDay, int offsetMin, int rise, int set)
{
    int r = 0, s = 0;
    ASSERT_TRUE(FaceMath::sunTimes(lat, lon, yearDay, offsetMin, r, s));
    EXPECT_NEAR(r, rise, 4);
    EXPECT_NEAR(s, set, 4);
}

TEST(FaceData, SunTimesMatchTheAlmanac)
{
    expectSun(52.52f, 13.405f, 171, 120, 4 * 60 + 43, 21 * 60 + 33);     // Berlin, 21 June
    expectSun(52.52f, 13.405f, 356, 60, 8 * 60 + 15, 15 * 60 + 55);      // Berlin, 23 December
    expectSun(-33.87f, 151.21f, 354, 660, 5 * 60 + 41, 20 * 60 + 5);     // Sydney, 21 December
}

TEST(FaceData, NoSunTimesInPolarDayAndNight)
{
    int r = 0, s = 0;
    EXPECT_FALSE(FaceMath::sunTimes(69.65f, 18.96f, 171, 120, r, s));    // Tromso
    EXPECT_FALSE(FaceMath::sunTimes(69.65f, 18.96f, 354, 60, r, s));
}

TEST(FaceData, Daylight)
{
    EXPECT_FALSE(FaceMath::isDaylight(495, 955, 494));
    EXPECT_TRUE(FaceMath::isDaylight(495, 955, 495));
    EXPECT_TRUE(FaceMath::isDaylight(495, 955, 954));
    EXPECT_FALSE(FaceMath::isDaylight(495, 955, 955));

    // The day runs past midnight.
    EXPECT_TRUE(FaceMath::isDaylight(1200, 300, 1300));
    EXPECT_TRUE(FaceMath::isDaylight(1200, 300, 299));
    EXPECT_FALSE(FaceMath::isDaylight(1200, 300, 600));

    EXPECT_FALSE(FaceMath::isDaylight(FaceData::kNone, FaceData::kNone, 720));
}

TEST(FaceData, Altitude)
{
    EXPECT_EQ(FaceMath::altitudeM(101325.0f, 101325.0f), 0);
    EXPECT_NEAR(FaceMath::altitudeM(89875.0f, 101325.0f), 1000, 2);
    EXPECT_LT(FaceMath::altitudeM(101400.0f, 101325.0f), 0);
    EXPECT_EQ(FaceMath::altitudeM(0.0f, 101325.0f), FaceData::kNone);
}

TEST(FaceData, DistanceAndEnergyNeedBodyData)
{
    EXPECT_NEAR(FaceMath::walkedM(10000, 180), 7452, 2);
    EXPECT_NEAR(FaceMath::walkKcal(7452, 80.0f), 298, 1);
    EXPECT_EQ(FaceMath::walkedM(0, 180), 0);
    EXPECT_EQ(FaceMath::walkedM(10000, 0), FaceData::kNone);
    EXPECT_EQ(FaceMath::walkKcal(FaceData::kNone, 80.0f), FaceData::kNone);
    EXPECT_EQ(FaceMath::walkKcal(7452, 0.0f), FaceData::kNone);
}

} // namespace

TEST(FaceData, EbikeHiddenUntilConnected)
{
    FaceData face;
    EXPECT_FALSE(face.hasEbike());
    face.ebikePct = FaceData::kEbikeNoReading;
    EXPECT_TRUE(face.hasEbike());
    face.ebikePct = 0;
    EXPECT_TRUE(face.hasEbike());
}

TEST(FaceData, EbikeChangeIsAChange)
{
    // The GUI redraws only when the readings differ, so a new battery level
    // must make them differ.
    FaceData a, b;
    EXPECT_TRUE(a == b);
    b.ebikePct = 75;
    EXPECT_FALSE(a == b);
    a.ebikePct = 75;
    EXPECT_TRUE(a == b);
    b.ebikePct = 74;
    EXPECT_FALSE(a == b);
}
