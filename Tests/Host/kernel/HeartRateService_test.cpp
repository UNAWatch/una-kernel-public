// Run the monitor at specific points in a BLE restart without timing sleeps.
#include "Services/HeartRateService.hpp"
#include "Stub/BleServerStub.hpp"

#include <gtest/gtest.h>

namespace
{

using SDK::HrBroadcast::Command;
using SDK::HrBroadcast::State;

class BroadcastBle : public Stub::BleServer {
public:
    bool broadcast = false;
    bool switching = false;
    bool active = false;

    bool isBroadcastMode() override { return broadcast; }
    bool isSwitchingMode() override { return switching; }
    bool isServiceActive(Ble::ServiceHandle) override { return active; }
    bool setCharacteristicValue(Ble::CharacteristicHandle, const uint8_t*, uint8_t) override
    {
        return true;
    }
};

class HeartRateMonitor : public ::testing::Test, public Ble::HeartRateService::Callback {
protected:
    BroadcastBle ble;
    Ble::HeartRateService service {ble, this};
    bool queueFull = false;
    int queued = 0;

    void onHrBroadcastModeWanted() override
    {
        if (!queueFull) {
            ++queued;
        }
    }

    State request(Command command)
    {
        uint8_t state = 0;
        uint32_t sent = 0;
        EXPECT_TRUE(service.request(static_cast<uint8_t>(command), 75, 1, state, sent));
        return static_cast<State>(state);
    }

    void enableBroadcast(bool active)
    {
        ble.broadcast = true;
        ble.active = active;
        static_cast<Interface::IBle::StatusCallback&>(service).onEnable();
    }
};

TEST_F(HeartRateMonitor, RetriesUnreadyBroadcastAfterLostStopAndStart)
{
    enableBroadcast(false);
    queueFull = true;
    request(Command::START);
    request(Command::STOP);
    request(Command::START);
    EXPECT_EQ(State::STARTING, request(Command::UPDATE));
    service.reconcileMode();
    ASSERT_EQ(0, queued);

    // The mode matches and the app keeps feeding, so neither a mode
    // mismatch nor the stale timeout will rescue the session.
    queueFull = false;
    EXPECT_FALSE(service.stopIfStale());
    EXPECT_TRUE(service.reconcileMode());
    EXPECT_EQ(1, queued);
    EXPECT_EQ(State::STARTING, request(Command::QUERY));
}

TEST_F(HeartRateMonitor, LostReturnAfterFailedSetupDoesNotStrandNextSession)
{
    request(Command::START);
    uint32_t first = 0;
    ASSERT_TRUE(service.wanted(first));
    enableBroadcast(false);
    service.onModeApplied(true, false, first);
    ASSERT_EQ(State::FAILED, request(Command::QUERY));

    queued = 0;
    queueFull = true;
    EXPECT_TRUE(service.reconcileMode()); // return to the phone was dropped
    ASSERT_EQ(State::STARTING, request(Command::START));
    EXPECT_EQ(0, queued);
    queueFull = false;
    EXPECT_TRUE(service.reconcileMode());
    EXPECT_EQ(1, queued);

    // A delayed failure from the old session cannot cancel the new START.
    service.onModeApplied(true, false, first);
    EXPECT_EQ(State::STARTING, request(Command::UPDATE));
    uint32_t second = 0;
    ASSERT_TRUE(service.wanted(second));
    ASSERT_NE(first, second);
    service.onModeApplied(true, false, second);
    EXPECT_EQ(State::FAILED, request(Command::QUERY));
    EXPECT_TRUE(service.reconcileMode());
    EXPECT_EQ(2, queued);
}

TEST_F(HeartRateMonitor, RecoveryDuringSwitchLeavesStartToBackend)
{
    request(Command::START);
    queued = 0;
    // A timer callback already inside enable() outlives timer.stop().
    ble.switching = true;
    enableBroadcast(true);
    ASSERT_FALSE(service.ready());
    EXPECT_TRUE(service.reconcileMode());
    EXPECT_EQ(0, queued);
    EXPECT_EQ(State::STARTING, request(Command::QUERY));

    ble.switching = false;
    EXPECT_EQ(State::WAITING, request(Command::QUERY));
    EXPECT_FALSE(service.reconcileMode());
    EXPECT_EQ(0, queued);
}

TEST_F(HeartRateMonitor, UnreadyRecoveryDefersFailureUntilBackendRechecks)
{
    request(Command::START);
    queued = 0;
    enableBroadcast(false);
    EXPECT_TRUE(service.reconcileMode());
    EXPECT_EQ(1, queued);
    EXPECT_EQ(State::STARTING, request(Command::QUERY));

    // The service may be ready by the time the queued request runs.
    enableBroadcast(true);
    EXPECT_FALSE(service.reconcileMode());
    EXPECT_EQ(State::WAITING, request(Command::QUERY));
}

TEST_F(HeartRateMonitor, RetriesBothModeMismatchesButNeverDuringSwitch)
{
    EXPECT_FALSE(service.reconcileMode());
    queueFull = true;
    request(Command::START);
    queueFull = false;
    EXPECT_TRUE(service.reconcileMode());
    EXPECT_EQ(1, queued);
    ble.switching = true;
    EXPECT_TRUE(service.reconcileMode());
    EXPECT_EQ(1, queued);

    enableBroadcast(true);
    ble.switching = false;
    queueFull = true;
    request(Command::STOP);
    queueFull = false;
    EXPECT_TRUE(service.reconcileMode());
    EXPECT_EQ(2, queued);
}

} // namespace
