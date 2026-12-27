/**
 * @file SleepWatch_test.cpp
 * @brief Which stillness is a night, and when the morning card is due.
 */

#include <gtest/gtest.h>

#include "SleepWatch.hpp"

namespace {

using Event = SleepWatch::Event;
using Minute = SleepWatch::Minute;

constexpr Minute kSleep   { 0, 0, 52, true };
constexpr Minute kReading { 5, 0, 75, true };
constexpr Minute kFidget  { 30, 0, 60, true };
constexpr Minute kWalk    { 60, 80, 90, true };
constexpr Minute kOff     { 0, 0, 0, false };
constexpr Minute kTable   { 0, 0, 0, true };     // the touch sensor taken in by a table

struct Bed {
    SleepWatch watch;
    int        now;
    int        cards = 0;
    int        over  = 0;

    explicit Bed(int hour, int minute = 0) : now(hour * 60 + minute) {}

    Bed& run(int minutes, const Minute &m, uint8_t resting = 50)
    {
        for (int i = 0; i < minutes; ++i) {
            now = (now + 1) % (24 * 60);
            const Event e = watch.update(m, resting, static_cast<uint16_t>(now));
            cards += e == Event::WOKE_UP;
            over  += e == Event::CARD_OVER;
        }
        return *this;
    }
};

TEST(SleepWatch, CountsAPlainNightAcrossMidnight)
{
    Bed b(22, 0);
    b.run(60, kWalk).run(480, kSleep).run(9, kWalk);
    EXPECT_EQ(b.cards, 0);
    b.run(1, kWalk);
    EXPECT_EQ(b.cards, 1);
    EXPECT_EQ(b.watch.night().startMin, 23 * 60);
    EXPECT_EQ(b.watch.night().endMin, 7 * 60);
    EXPECT_EQ(b.watch.night().asleepMin, 480);
    EXPECT_EQ(b.watch.night().interruptions, 0);
}

TEST(SleepWatch, ShowsFiveMinuteStepsAndNoTwentyFourOClock)
{
    const SleepNight n = SleepNight {23 * 60 + 58, 6 * 60 + 51, 444, 2}.rounded();
    EXPECT_EQ(n.startMin, 0);
    EXPECT_EQ(n.endMin, 6 * 60 + 50);
    EXPECT_EQ(n.asleepMin, 445);
    EXPECT_EQ(n.interruptions, 2);
}

TEST(SleepWatch, TurningOverIsNoInterruption)
{
    Bed b(22, 0);
    b.run(60, kWalk);
    for (int i = 0; i < 16; ++i) {
        b.run(28, kSleep).run(2, kFidget);
    }
    b.run(10, kWalk);
    EXPECT_EQ(b.cards, 1);
    EXPECT_EQ(b.watch.night().interruptions, 0);
    EXPECT_NEAR(b.watch.night().asleepMin, 480, 3);
}

TEST(SleepWatch, ATripToTheBathroomInterruptsAndIsNotSleep)
{
    Bed b(22, 0);
    b.run(60, kWalk).run(240, kSleep).run(5, kWalk).run(200, kSleep).run(10, kWalk);
    EXPECT_EQ(b.cards, 1);
    EXPECT_EQ(b.watch.night().interruptions, 1);
    EXPECT_EQ(b.watch.night().asleepMin, 440);
}

TEST(SleepWatch, FidgetingAwakeStartsWithTheFirstRestlessMinute)
{
    Bed b(22, 0);
    b.run(60, kWalk).run(300, kSleep).run(10, kFidget);
    EXPECT_EQ(b.cards, 1);
    EXPECT_EQ(b.watch.night().asleepMin, 300);
    EXPECT_EQ(b.watch.night().endMin, 4 * 60);
}

TEST(SleepWatch, SleepingOnTakesTheCardBackAndShowsItAgain)
{
    Bed b(22, 0);
    b.run(60, kWalk).run(300, kSleep).run(20, kWalk);
    EXPECT_EQ(b.cards, 1);
    b.run(120, kSleep);
    EXPECT_EQ(b.over, 1);
    b.run(10, kWalk);
    EXPECT_EQ(b.cards, 2);
    EXPECT_EQ(b.watch.night().asleepMin, 420);
}

TEST(SleepWatch, TakingTheWatchOffIsGettingUp)
{
    Bed b(22, 0);
    b.run(60, kWalk).run(420, kSleep).run(10, kOff);
    EXPECT_EQ(b.cards, 1);
    EXPECT_EQ(b.watch.night().endMin, 6 * 60);
}

TEST(SleepWatch, NoCardWithoutANight)
{
    EXPECT_EQ(Bed(20, 0).run(600, kOff).run(60, kWalk).cards, 0);
    EXPECT_EQ(Bed(20, 0).run(600, kTable).run(60, kWalk).cards, 0);
    EXPECT_EQ(Bed(20, 0).run(120, kSleep).run(60, kWalk).cards, 0);
    EXPECT_EQ(Bed(9, 0).run(300, kSleep).run(60, kWalk).cards, 0);
}

TEST(SleepWatch, ReadingInBedAndADozeOnTheSofaAreNotTheNight)
{
    Bed b(20, 0);
    b.run(45, kSleep).run(30, kWalk).run(45, kReading).run(400, kSleep).run(10, kWalk);
    EXPECT_EQ(b.cards, 1);
    EXPECT_EQ(b.watch.night().startMin, 22 * 60);
    EXPECT_EQ(b.watch.night().asleepMin, 400);
    EXPECT_EQ(b.watch.night().interruptions, 0);
}

TEST(SleepWatch, KeepsTheRestingPulseOverMidnight)
{
    Bed b(22, 0);
    b.run(60, kWalk).run(60, kReading, 50).run(60, kReading, 0);
    EXPECT_EQ(b.watch.phase(), SleepWatch::Phase::DAY);
}

TEST(SleepWatch, TheCardGoesAwayAndTheNextNightWorks)
{
    Bed b(22, 0);
    b.run(60, kWalk).run(480, kSleep).run(16 * 60, kWalk);
    EXPECT_EQ(b.cards, 1);
    EXPECT_EQ(b.over, 1);
    b.run(480, kSleep).run(10, kWalk);
    EXPECT_EQ(b.cards, 2);
    EXPECT_EQ(b.watch.night().asleepMin, 480);
}

} // namespace
