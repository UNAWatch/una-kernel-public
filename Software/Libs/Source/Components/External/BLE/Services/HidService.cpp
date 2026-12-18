/**
 ******************************************************************************
 * @file    HidService.cpp
 * @brief   BLE HID over GATT (HOGP) remote: consumer-control keys.
 ******************************************************************************
 *
 ******************************************************************************
 */

#include "Services/HidService.hpp"
#include "OS.hpp"

#define LOG_MODULE_PRX      "BLE.SRV.Hid"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "Logger.h"

namespace Ble
{

namespace
{

// One consumer-control input report, ID 1: six one-bit keys and two bits of
// padding. The bit order matches SDK::Remote::Key.
const uint8_t kReportMap[] = {
    0x05, 0x0C,         // Usage Page (Consumer)
    0x09, 0x01,         // Usage (Consumer Control)
    0xA1, 0x01,         // Collection (Application)
    0x85, 0x01,         //   Report ID (1)
    0x15, 0x00,         //   Logical Minimum (0)
    0x25, 0x01,         //   Logical Maximum (1)
    0x75, 0x01,         //   Report Size (1)
    0x95, 0x06,         //   Report Count (6)
    0x09, 0xE9,         //   Usage (Volume Increment)
    0x09, 0xEA,         //   Usage (Volume Decrement)
    0x09, 0xCD,         //   Usage (Play/Pause)
    0x09, 0xB5,         //   Usage (Scan Next Track)
    0x09, 0xB6,         //   Usage (Scan Previous Track)
    0x09, 0xE2,         //   Usage (Mute)
    0x81, 0x02,         //   Input (Data, Variable, Absolute)
    0x95, 0x02,         //   Report Count (2)
    0x81, 0x01,         //   Input (Constant): padding to a byte
    0xC0,               // End Collection
};

// HID Information: bcdHID 1.11, country 0, flags: normally connectable.
const uint8_t kHidInformation[] = { 0x11, 0x01, 0x00, 0x02 };

// Report Reference: report ID 1, input report.
const uint8_t kReportReference[] = { 0x01, 0x01 };

constexpr uint16_t kUuidHidService      = 0x1812;
constexpr uint16_t kUuidHidInformation  = 0x2A4A;
constexpr uint16_t kUuidReportMap       = 0x2A4B;
constexpr uint16_t kUuidHidControlPoint = 0x2A4C;
constexpr uint16_t kUuidReport          = 0x2A4D;
constexpr uint16_t kUuidReportReference = 0x2908;

} // namespace

HidService *HidService::spInstance = nullptr;

HidService::HidService(Interface::IBle &ble) : mBle(ble)
{
    mPressLock.init(LOG_MODULE_PRX);

    mSrv = mBle.addService(UUID(kUuidHidService));
    // Added last and optional: a full attribute table must not cost the
    // watch its phone link.
    mBle.setServiceOptional(mSrv);

    mChrInfo = mBle.addCharacteristic(mSrv, UUID(kUuidHidInformation),
            sizeof(kHidInformation), CharProp::READ);

    mChrReportMap = mBle.addCharacteristic(mSrv, UUID(kUuidReportMap),
            sizeof(kReportMap), CharProp::READ);

    mChrControlPoint = mBle.addCharacteristic(mSrv, UUID(kUuidHidControlPoint),
            1, CharProp::WRITE_WO_RESP);

    mChrReport = mBle.addCharacteristic(mSrv, UUID(kUuidReport),
            1, (CharProp::READ | CharProp::NOTIFY));
    mBle.addReadOnlyDescriptor(mChrReport, kUuidReportReference,
            kReportReference, sizeof(kReportReference));

    mBle.attachCharacteristicCallback(mChrReport, this);
    mBle.attachCharacteristicCallback(mChrControlPoint, this);
    // Phones write it only to say they suspend; when the chip is short of
    // room the remote goes in without it rather than not at all.
    mBle.setCharacteristicDroppable(mChrControlPoint);
    mBle.attachStatusCallback(this);

    spInstance = this;
}

HidService::~HidService()
{
    spInstance = nullptr;
    mBle.detachStatusCallback(this);
    mBle.attachCharacteristicCallback(mChrReport, nullptr);
    mBle.attachCharacteristicCallback(mChrControlPoint, nullptr);
    mBle.delCharacteristic(mChrReport);
    mBle.delCharacteristic(mChrControlPoint);
    mBle.delCharacteristic(mChrReportMap);
    mBle.delCharacteristic(mChrInfo);
    mBle.delService(mSrv);
}

SDK::Remote::State HidService::state()
{
    // None of these take Bluetooth's lock: apps ask from their kernel threads,
    // which must not wait for a heart-rate broadcast's restart.
    if (mBle.isSwitchingMode() || !mReady || !mBle.isServiceActive(mSrv)) {
        return SDK::Remote::State::UNAVAILABLE;
    }
    if (!mBle.isConnected()) {
        return SDK::Remote::State::DISCONNECTED;
    }
    return mSubscribed ? SDK::Remote::State::READY
                       : SDK::Remote::State::CONNECTED;
}

bool HidService::sendReport(uint8_t bits)
{
    return mBle.setCharacteristicValueNoWait(mChrReport, &bits, sizeof(bits),
            skSendBudgetMs);
}

bool HidService::press(uint32_t keys, uint32_t holdMs)
{
    const uint8_t bits = static_cast<uint8_t>(keys & skKeyMask);
    if (bits == 0) {
        return false;
    }

    if (holdMs == 0) {
        holdMs = skDefaultHoldMs;
    } else if (holdMs > skMaxHoldMs) {
        holdMs = skMaxHoldMs;
    }

    // One press at a time: otherwise one caller's release would let go of the
    // other's keys while they are meant to be held.
    if (!mPressLock.lock(skPressMaxMs)) {
        LOG_WARNING("Key 0x%02X not sent: another press is still going\n", bits);
        return false;
    }

    const SDK::Remote::State st = state();
    if (st == SDK::Remote::State::UNAVAILABLE
            || st == SDK::Remote::State::DISCONNECTED) {
        mPressLock.release();
        LOG_WARNING("Key 0x%02X not sent: state %u\n", bits, (unsigned)st);
        return false;
    }

    // Sent even when no subscription was seen on this connection: the phone
    // may have kept its subscription from the bond, and then the BLE chip
    // delivers the report without the phone writing the CCCD again.
    const bool down = sendReport(bits);
    OS::Delay(holdMs);

    // Always release, so no key sticks down; the phone keeps the last report
    // it got. Retried, unless the link is going: a disconnect releases the
    // keys on the phone anyway.
    bool up = false;
    for (uint32_t i = 0; i < skReleaseAttempts && !up; i++) {
        if (i > 0) {
            if (!mBle.isConnected() || mBle.isSwitchingMode()) {
                break;
            }
            OS::Delay(20);
        }
        up = sendReport(0);
    }
    mPressLock.release();

    const bool ok = down && up;
    LOG_INFO("Key 0x%02X %s (hold %lu ms, subscribed %u)\n", bits,
            ok ? "sent" : "FAILED", (unsigned long)holdMs, mSubscribed ? 1u : 0u);
    return ok;
}

void HidService::onEnable()
{
    mReady = false;
    if (mBle.isBroadcastMode()) {
        LOG_INFO("HID remote off while broadcasting\n");
        return;
    }
    if (!mBle.isServiceActive(mSrv)) {
        LOG_WARNING("HID service is not in the attribute table (chip room %d records)\n",
                mBle.freeAttributeRecords());
        return;
    }

    // The phone reads these to learn what the remote is; without them it is
    // no remote, so state() says UNAVAILABLE until a later restart sets them.
    const uint8_t released = 0;
    bool ok = false;
    for (uint32_t attempt = 0; attempt < 3 && !ok; attempt++) {
        ok = mBle.setCharacteristicValue(mChrInfo, kHidInformation, sizeof(kHidInformation))
                && mBle.setCharacteristicValue(mChrReportMap, kReportMap, sizeof(kReportMap))
                && mBle.setCharacteristicValue(mChrReport, &released, sizeof(released));
    }
    if (!ok) {
        LOG_ERROR("HID remote not set up: left unavailable\n");
        return;
    }
    mReady = true;
    LOG_INFO("HID remote ready\n");
}

void HidService::onConnect(const Ble::Address &addr)
{
    (void)addr;
    mSubscribed = false;
}

void HidService::onDisconnect(uint8_t reason)
{
    (void)reason;
    mSubscribed = false;
}

void HidService::onNotifyIndicate(Ble::CharacteristicHandle chrHandle,
        bool notify, bool indicate)
{
    (void)indicate;
    if (chrHandle == mChrReport) {
        mSubscribed = notify;
        LOG_INFO("Phone %s the remote\n", notify ? "subscribed to" : "unsubscribed from");
    }
}

void HidService::onWrite(Ble::CharacteristicHandle chrHandle,
        const uint8_t *pData, uint16_t len)
{
    if (chrHandle == mChrControlPoint && len >= 1) {
        // 0 = suspend, 1 = exit suspend. Nothing to save power on here.
        LOG_DEBUG("HID control point %u\n", pData[0]);
    }
}

}  /* namespace Ble */
