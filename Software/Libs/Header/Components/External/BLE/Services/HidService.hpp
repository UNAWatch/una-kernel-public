/**
 ******************************************************************************
 * @file    HidService.hpp
 * @brief   BLE HID over GATT (HOGP) remote: consumer-control keys.
 ******************************************************************************
 *
 * Makes the watch a Bluetooth media remote for the phone it is paired with.
 * The phone's operating system (not the UNA app) subscribes to the Report
 * characteristic, so a key sent here behaves like a key on a selfie-stick
 * remote: Volume Up takes a photo in the iPhone and Android camera apps.
 *
 * One input report (ID 1), one byte, one bit per key, in the order of
 * SDK::Remote::Key: Volume Up, Volume Down, Play/Pause, Next, Previous, Mute.
 *
 * The service is optional: if the BLE chip has no room for it, BLE starts
 * without it and state() reports UNAVAILABLE.
 ******************************************************************************
 */

#ifndef __COMPONENT_BLE_SERVICE_HID_HPP
#define __COMPONENT_BLE_SERVICE_HID_HPP

#include "IBle.hpp"
#include "OS.hpp"
#include "SDK/Messages/RemoteMessages.hpp"

namespace Ble
{

class HidService : virtual public Interface::IBle::StatusCallback,
        virtual public Interface::IBle::CharacteristicCallback {
public:
    explicit HidService(Interface::IBle &ble);
    virtual ~HidService();

    /// The one instance, or nullptr before Backend creates it.
    static HidService* instance() { return spInstance; }

    /// What the phone can receive right now. Never waits on Bluetooth's lock:
    /// UNAVAILABLE while Bluetooth restarts for a heart-rate broadcast.
    SDK::Remote::State state();

    /**
     * @brief   Press the keys, hold them, release them. One press at a time:
     *          a second caller waits for the first to finish. Never waits for
     *          a Bluetooth restart.
     * @param   keys: SDK::Remote::Key bitmask; bits beyond the six keys are ignored.
     * @param   holdMs: time the keys stay down; 0 = default.
     * @retval  'true' if both reports were handed to the BLE chip.
     */
    bool press(uint32_t keys, uint32_t holdMs);

private:
    static HidService *spInstance;

    static constexpr uint32_t skKeyMask = 0x3F;
    static constexpr uint32_t skDefaultHoldMs = 60;
    static constexpr uint32_t skMaxHoldMs = 1000;
    static constexpr uint32_t skSendBudgetMs = 250;     // per report, for a full TX pool
    static constexpr uint32_t skReleaseAttempts = 3;
    // Longest a press takes: the hold, and each report's wait for the
    // driver's lock (100 ms), its TX pool budget and the retry pause
    static constexpr uint32_t skPressMaxMs = skMaxHoldMs
            + (1 + skReleaseAttempts) * (100 + skSendBudgetMs + 20);

    OS::Mutex mPressLock { };

    Interface::IBle &mBle;
    ServiceHandle mSrv { };
    CharacteristicHandle mChrInfo { };
    CharacteristicHandle mChrReportMap { };
    CharacteristicHandle mChrControlPoint { };
    CharacteristicHandle mChrReport { };

    volatile bool mSubscribed = false;
    volatile bool mReady = false;       // in the table and set up (onEnable)

    bool sendReport(uint8_t bits);

    // IBle::StatusCallback
    virtual void onEnable() override;
    virtual void onConnect(const Ble::Address &addr) override;
    virtual void onDisconnect(uint8_t reason) override;

    // IBle::CharacteristicCallback
    virtual void onNotifyIndicate(Ble::CharacteristicHandle chrHandle,
            bool notify, bool indicate) override;
    virtual void onWrite(Ble::CharacteristicHandle chrHandle,
            const uint8_t *pData, uint16_t len) override;
};

}  /* namespace Ble */

#endif /* __COMPONENT_BLE_SERVICE_HID_HPP */
