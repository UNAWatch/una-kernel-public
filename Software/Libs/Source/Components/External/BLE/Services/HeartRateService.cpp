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
    mLock.init(LOG_MODULE_PRX);

    // Broadcast-only, and not optional: it is the reason for the broadcast
    // table, so if it doesn't go in, the switch into broadcast fails.
    mSrv = mBle.addService(UUID(kUuidHeartRateService));
    mBle.setServiceBroadcastOnly(mSrv);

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

bool HeartRateService::request(uint8_t command, uint8_t bpm, uint32_t pid,
        uint8_t &stateOut, uint32_t &sentOut)
{
    bool ok = true;
    bool modeChanged = false;   // tell Backend once the lock is released
    bool feed = false;

    mLock.lock();
    switch (static_cast<Command>(command)) {
        case Command::QUERY:
            break;

        case Command::START:
            if (mOwner != 0 && mOwner != pid) {
                ok = false;
                break;
            }
            mLastFeedTicks = osKernelGetTickCount();
            if (!mWanted) {
                LOG_INFO("Broadcast asked for (pid 0x%08lX)\n", (unsigned long)pid);
                mOwner = pid;
                mFailed = false;
                mSent = 0;
                mSession = mSession + 1;
                mWanted = true;
                modeChanged = true;
            }
            break;

        case Command::UPDATE:
            if (!mWanted || mOwner != pid) {
                ok = false;
                break;
            }
            mLastFeedTicks = osKernelGetTickCount();
            feed = (bpm != 0);
            break;

        case Command::STOP:
            if (mOwner == 0 || mOwner != pid) {
                ok = false;
                break;
            }
            LOG_INFO("Broadcast stopped by the app (%lu readings sent)\n",
                    (unsigned long)mSent);
            mOwner = 0;
            modeChanged = mWanted;
            mWanted = false;
            break;

        default:
            ok = false;
            break;
    }
    mLock.release();

    if (modeChanged && mpCallback) {
        mpCallback->onHrBroadcastModeWanted();
    }
    if (feed) {
        send(bpm);
    }

    mLock.lock();
    stateOut = static_cast<uint8_t>(state(pid));
    sentOut = mSent;
    mLock.release();
    return ok;
}

void HeartRateService::send(uint8_t bpm)
{
    // Only to a subscribed receiver, and never waiting on Bluetooth: an app's
    // kernel thread must not wait out a restart.
    if (!mSubscribed || !live()) {
        return;
    }
    const uint8_t value[2] = { kMeasurementFlags, bpm };
    if (mBle.setCharacteristicValueNoWait(mChrMeasurement, value, sizeof(value), 50)) {
        mLock.lock();
        mSent = mSent + 1;
        mLock.release();
    }
}

bool HeartRateService::live() const
{
    return mActive && mBle.isBroadcastMode() && !mBle.isSwitchingMode();
}

bool HeartRateService::wanted(uint32_t &session)
{
    mLock.lock();
    const bool want = mWanted;
    session = mSession;
    mLock.release();
    return want;
}

void HeartRateService::onModeApplied(bool on, bool ok, uint32_t session)
{
    if (!on || ok) {
        return;
    }
    mLock.lock();
    if (mWanted && session == mSession) {
        LOG_ERROR("Broadcast could not start: back to the phone link\n");
        mFailed = true;
        mOwner = 0;
        mWanted = false;    // Backend switches back without another callback
    } else {
        // An older switch failed; whatever was asked since stands, and
        // Backend applies it next.
        LOG_WARNING("An earlier broadcast switch failed\n");
    }
    mLock.release();
}

bool HeartRateService::reconcileMode()
{
    // A switch makes ready() temporarily false. Even if a switch starts
    // after this check, only Backend can fail a session, after rechecking
    // the current request and service on the thread that does the switch.
    if (mBle.isSwitchingMode()) {
        return true;
    }
    const bool want = mWanted;
    if (want == mBle.isBroadcastMode() && (!want || ready())) {
        return false;
    }

    // A full queue can lose both the return to the phone and the next
    // START, leaving the right table but no usable heart rate service.
    if (mpCallback) {
        mpCallback->onHrBroadcastModeWanted();
    }
    return true;
}

bool HeartRateService::stopIfStale()
{
    // In ticks: their difference stays right when the counter wraps, which
    // the milliseconds converted from them don't.
    static constexpr uint32_t skStaleTicks = pdMS_TO_TICKS(SDK::HrBroadcast::kStaleMs);

    mLock.lock();
    const bool stale = mWanted
            && (uint32_t)(osKernelGetTickCount() - mLastFeedTicks) >= skStaleTicks;
    if (stale) {
        mOwner = 0;
        mWanted = false;
    }
    mLock.release();

    if (stale) {
        LOG_WARNING("No heart rate from the app for %lu s: broadcast stopped\n",
                (unsigned long)(SDK::HrBroadcast::kStaleMs / 1000));
        if (mpCallback) {
            mpCallback->onHrBroadcastModeWanted();
        }
    }
    return stale;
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
    // Part of setting it up: without it, ready() stays false and Backend
    // counts the switch as failed.
    if (!mBle.setCharacteristicValue(mChrLocation, &kLocationWrist, sizeof(kLocationWrist))) {
        LOG_ERROR("Heart rate service: body sensor location not set\n");
        return;
    }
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
