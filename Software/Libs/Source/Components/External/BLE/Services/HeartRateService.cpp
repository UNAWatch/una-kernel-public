/**
 ******************************************************************************
 * @file    HeartRateService.cpp
 * @brief   BLE Heart Rate Service (0x180D) broadcast for apps.
 ******************************************************************************
 *
 ******************************************************************************
 */

#include "Services/HeartRateService.hpp"
#include "OS.hpp"

#define LOG_MODULE_PRX      "BLE.SRV.Hrs"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "Logger.h"

namespace Ble
{

namespace
{

constexpr uint16_t kUuidHeartRateService  = 0x180D;
constexpr uint16_t kUuidHrMeasurement     = 0x2A37;
constexpr uint16_t kUuidBodySensorLocation = 0x2A38;

// Heart Rate Measurement flags: 8-bit value; sensor contact supported and
// detected (an app only sends a reading the watch measured on the wrist).
constexpr uint8_t kMeasurementFlags = 0x06;

// Body Sensor Location: wrist.
constexpr uint8_t kLocationWrist = 0x02;

using SDK::HrBroadcast::Command;
using SDK::HrBroadcast::State;

} // namespace

HeartRateService *HeartRateService::spInstance = nullptr;

HeartRateService::HeartRateService(Interface::IBle &ble, Callback *pCallback)
    : mBle(ble), mpCallback(pCallback)
{
    mSrv = mBle.addService(UUID(kUuidHeartRateService));
    mBle.setServiceBroadcastOnly(mSrv);
    mBle.setServiceOptional(mSrv);

    mChrMeasurement = mBle.addCharacteristic(mSrv, UUID(kUuidHrMeasurement),
            2, CharProp::NOTIFY);
    mChrLocation = mBle.addCharacteristic(mSrv, UUID(kUuidBodySensorLocation),
            1, CharProp::READ);

    // Gym machines and bike computers don't pair: open, like a chest strap.
    mBle.setCharacteristicOpen(mChrMeasurement);
    mBle.setCharacteristicOpen(mChrLocation);

    mBle.attachCharacteristicCallback(mChrMeasurement, this);
    mBle.attachStatusCallback(this);

    spInstance = this;
}

HeartRateService::~HeartRateService()
{
    spInstance = nullptr;
    mBle.detachStatusCallback(this);
    mBle.attachCharacteristicCallback(mChrMeasurement, nullptr);
    mBle.delCharacteristic(mChrLocation);
    mBle.delCharacteristic(mChrMeasurement);
    mBle.delService(mSrv);
}

State HeartRateService::state(uint32_t pid) const
{
    if (mOwner != 0 && mOwner != pid) {
        return State::BUSY;
    }
    if (!mWanted) {
        if (mFailed) {
            return State::FAILED;
        }
        // Still switching back to the phone link?
        return mBle.isBroadcastMode() ? State::STARTING : State::OFF;
    }
    if (!live()) {
        return State::STARTING;
    }
    if (mSubscribed) {
        return State::SENDING;
    }
    return mConnected ? State::CONNECTED : State::WAITING;
}

void HeartRateService::setWanted(bool on)
{
    if (mWanted == on) {
        return;
    }
    mWanted = on;
    if (mpCallback) {
        mpCallback->onHrBroadcastModeWanted();
    }
}

bool HeartRateService::request(uint8_t command, uint8_t bpm, uint32_t pid,
        uint8_t &stateOut, uint32_t &sentOut)
{
    bool ok = true;

    switch (static_cast<Command>(command)) {
        case Command::QUERY:
            break;

        case Command::START:
            if (mOwner != 0 && mOwner != pid) {
                ok = false;
                break;
            }
            mLastFeedMs = OS::GetTimeMs();
            if (!mWanted) {
                LOG_INFO("Broadcast asked for (pid 0x%08lX)\n", (unsigned long)pid);
                mOwner = pid;
                mFailed = false;
                mSent = 0;
                setWanted(true);
            }
            break;

        case Command::UPDATE:
            if (!mWanted || mOwner != pid) {
                ok = false;
                break;
            }
            mLastFeedMs = OS::GetTimeMs();
            if (bpm != 0) {
                send(bpm);
            }
            break;

        case Command::STOP:
            if (mOwner != pid) {
                ok = false;
                break;
            }
            LOG_INFO("Broadcast stopped by the app (%lu readings sent)\n",
                    (unsigned long)mSent);
            mOwner = 0;
            setWanted(false);
            break;

        default:
            ok = false;
            break;
    }

    stateOut = static_cast<uint8_t>(state(pid));
    sentOut = mSent;
    return ok;
}

void HeartRateService::send(uint8_t bpm)
{
    // Only to a subscribed receiver, and never while Bluetooth is switching:
    // the call would wait on the chip for the length of the restart.
    if (!mSubscribed || !live()) {
        return;
    }
    const uint8_t value[2] = { kMeasurementFlags, bpm };
    if (mBle.setCharacteristicValue(mChrMeasurement, value, sizeof(value))) {
        mSent = mSent + 1;
    }
}

bool HeartRateService::live() const
{
    return mActive && mBle.isBroadcastMode() && !mBle.isSwitchingMode();
}

void HeartRateService::onModeApplied(bool on, bool ok)
{
    if (on && !ok) {
        LOG_ERROR("Broadcast could not start: back to the phone link\n");
        mFailed = true;
        mOwner = 0;
        mWanted = false;    // Backend switches back without another callback
    }
}

bool HeartRateService::stale(uint32_t nowMs) const
{
    return mWanted && (nowMs - mLastFeedMs) > SDK::HrBroadcast::kStaleMs;
}

void HeartRateService::stopStale()
{
    if (!mWanted) {
        return;
    }
    LOG_WARNING("No heart rate from the app for %lu s: broadcast stopped\n",
            (unsigned long)(SDK::HrBroadcast::kStaleMs / 1000));
    mOwner = 0;
    setWanted(false);
}

void HeartRateService::onEnable()
{
    mConnected = false;
    mSubscribed = false;
    mActive = false;
    if (!mBle.isBroadcastMode()) {
        return;     // only in the broadcast table
    }
    if (!mBle.isServiceActive(mSrv)) {
        LOG_ERROR("Heart rate service is not in the attribute table (chip room %d records)\n",
                mBle.freeAttributeRecords());
        return;
    }
    mBle.setCharacteristicValue(mChrLocation, &kLocationWrist, sizeof(kLocationWrist));
    mActive = true;
    LOG_INFO("Heart rate service ready\n");
}

void HeartRateService::onConnect(const Ble::Address &addr)
{
    (void)addr;
    mSubscribed = false;
    mConnected = mBle.isBroadcastMode();
}

void HeartRateService::onDisconnect(uint8_t reason)
{
    if (mConnected) {
        LOG_INFO("Receiver disconnected (0x%02X)\n", reason);
    }
    mConnected = false;
    mSubscribed = false;
}

void HeartRateService::onNotifyIndicate(Ble::CharacteristicHandle chrHandle,
        bool notify, bool indicate)
{
    (void)indicate;
    if (chrHandle == mChrMeasurement) {
        mSubscribed = notify;
        LOG_INFO("Receiver %s heart rate\n", notify ? "subscribed to" : "unsubscribed from");
    }
}

}  /* namespace Ble */
