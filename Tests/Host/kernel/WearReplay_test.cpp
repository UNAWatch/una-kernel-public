#include <array>
#include <cstddef>

#include <gtest/gtest.h>

#include "Activity/Features/TouchTracker.hpp"
#include "Activity/Fsm.hpp"

// Contact losses recorded on a watch, replayed through the real TouchTracker
// and the real Fsm. Times are milliseconds since boot, from the watch's log;
// periodic ticks fall every 30 s. Steps and motion are not in the log, so each
// test sets just enough of them to reach the state the watch was in.

using Activity::Fsm;
using Activity::FsmSensor;
using Activity::TouchTracker;
using State = Activity::Fsm::State;

namespace
{

class Features : public Activity::IFeatureSource
{
public:
    uint32_t     now    = 0;
    uint32_t     steps  = 0;
    bool         motion = false;   // moving, for longer than any window asked
    TouchTracker touch;

    uint32_t nowMs() const override               { return now; }
    uint32_t stepsLastMinute() const override     { return steps; }
    bool     isHrValidLastMinute() const override { return false; }
    bool     isActuallyTouched() const override   { return touch.isActuallyTouched(now); }
    bool     isMotion(uint32_t) const override    { return false; }
    bool     isNoMotion(uint32_t) const override  { return !motion; }
    bool     touchRaw() const override            { return touch.raw(); }
    bool     motionRaw() const override           { return motion; }
};

class Sensors : public Activity::ISensorControl
{
public:
    void connect(FsmSensor s) override     { mOn[static_cast<size_t>(s)] = true; }
    void disconnect(FsmSensor s) override  { mOn[static_cast<size_t>(s)] = false; }
    bool isConnected(FsmSensor s) override { return mOn[static_cast<size_t>(s)]; }

private:
    std::array<bool, static_cast<size_t>(FsmSensor::COUNT)> mOn {};
};

class WearReplay : public ::testing::Test
{
protected:
    Features features;
    Sensors  sensors;
    Fsm      fsm {features, sensors};

    // Put the watch on, moving, with this many steps in the last minute. One
    // tick walks the FSM up to the state those steps call for.
    void wear(uint32_t atMs, uint32_t steps)
    {
        features.motion = true;
        features.steps  = steps;
        contact(true, atMs);
    }

    // As FeatureCenter does: contact made asks for a tick, contact lost waits
    // for the next periodic one.
    void contact(bool touched, uint32_t atMs)
    {
        features.now = atMs;
        features.touch.onUpdate(touched, atMs);
        if (touched) {
            fsm.tick();
        }
    }

    // Set down: no more steps or motion.
    void setDown()
    {
        features.steps  = 0;
        features.motion = false;
    }

    State tickAt(uint32_t atMs)
    {
        features.now = atMs;
        fsm.tick();
        return fsm.current();
    }
};

} // namespace

// 23 Dec, 15:13:54. Taken off just after going ACTIVE. The watch stayed ACTIVE,
// with HR on, for 91 minutes, until it was touched again.
TEST_F(WearReplay, TakenOffJustAfterGoingActive)
{
    wear(77985440, 40);
    ASSERT_EQ(fsm.current(), State::ACTIVE);

    contact(false, 77985717);
    contact(true, 78009892);
    contact(false, 78011249);   // for good
    setDown();

    EXPECT_EQ(tickAt(78015440), State::ACTIVE);
    EXPECT_EQ(tickAt(78045440), State::ACTIVE);   // 34 s after the loss
    EXPECT_EQ(tickAt(78075440), State::UNWORN);   // 64 s after
    EXPECT_FALSE(sensors.isConnected(FsmSensor::HR));

    EXPECT_EQ(tickAt(83445440), State::UNWORN);   // 90 minutes on
}

// 23 Dec, 10:03:47. Handled, then put down. The watch stayed STATIONARY for 16
// minutes, with an HR probe every five.
TEST_F(WearReplay, PutDownJustAfterGoingStationary)
{
    wear(59378129, 0);
    ASSERT_EQ(fsm.current(), State::STATIONARY);

    contact(false, 59378826);
    contact(true, 59379183);
    contact(false, 59380694);
    contact(true, 59380951);
    contact(false, 59384074);   // for good
    setDown();

    EXPECT_EQ(tickAt(59385440), State::STATIONARY);
    EXPECT_EQ(tickAt(59415440), State::STATIONARY);
    EXPECT_EQ(tickAt(59445440), State::UNWORN);   // 61 s after the loss
    EXPECT_FALSE(sensors.isConnected(FsmSensor::HR));
}

// 22 Dec, 21:08:54. Contact lost for 33 s and then back. The watch went UNWORN
// 30 s in.
TEST_F(WearReplay, ShortLossDoesNotEndWear)
{
    wear(11546562, 5);
    ASSERT_EQ(fsm.current(), State::LIGHT_ACTIVE);

    contact(false, 12885815);
    EXPECT_EQ(tickAt(12915441), State::LIGHT_ACTIVE);   // 30 s after the loss

    contact(true, 12918567);
    EXPECT_EQ(fsm.current(), State::LIGHT_ACTIVE);
}
