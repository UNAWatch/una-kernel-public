/**
 ******************************************************************************
 * @file    HeartRateService.hpp
 * @brief   BLE Heart Rate Service (0x180D) broadcast for apps.
 ******************************************************************************
 * Makes the watch a standard Bluetooth heart-rate sensor while an app asks
 * for it (REQUEST_HR_BROADCAST), so a gym machine, a bike computer, Zwift or
 * a phone app can show the wearer's heart rate. The app sends the readings.
 *
 * The BlueNRG-2 has no room for this service next to the phone link's, so it
 * is broadcast-only: while broadcasting, Bluetooth runs with this service
 * alone (IBle::setBroadcastMode) and the phone link pauses. Backend does the
 * switch on its own thread when asked through Callback; a broadcast that gets
 * no reading for SDK::HrBroadcast::kStaleMs is stopped (Backend's BLE
 * monitor asks stale()).
 ******************************************************************************
 */

#ifndef __COMPONENT_BLE_SERVICE_HRS_HPP
#define __COMPONENT_BLE_SERVICE_HRS_HPP

#include "IBle.hpp"
#include "SDK/Messages/HrBroadcastMessages.hpp"

namespace Ble
{

class HeartRateService : virtual public Interface::IBle::StatusCallback,
        virtual public Interface::IBle::CharacteristicCallback {
public:
    class Callback {
    public:
        /// The wanted mode changed: switch Bluetooth on Backend's thread,
        /// then call onModeApplied().
        virtual void onHrBroadcastModeWanted() = 0;
    protected:
        virtual ~Callback() = default;
    };

    HeartRateService(Interface::IBle &ble, Callback *pCallback);
    virtual ~HeartRateService();

    /// The one instance, or nullptr before Backend creates it.
    static HeartRateService* instance() { return spInstance; }

    /**
     * @brief   An app's request (on that app's kernel thread; does not block).
     * @param   command: SDK::HrBroadcast::Command.
     * @param   bpm: for UPDATE, the heart rate; 0 = no reading.
     * @param   pid: the app's process.
     * @param   state: [out] SDK::HrBroadcast::State.
     * @param   sent: [out] readings delivered since START.
     * @retval  'true' if the command was taken.
     */
    bool request(uint8_t command, uint8_t bpm, uint32_t pid, uint8_t &state, uint32_t &sent);

    /// Whether Bluetooth should be in broadcast mode now.
    bool wanted() const { return mWanted; }

    /// Backend: the switch to the wanted mode finished, or failed.
    void onModeApplied(bool on, bool ok);

    /// Backend's BLE monitor: the broadcast got no reading for too long.
    bool stale(uint32_t nowMs) const;

    /// Stop the broadcast because the app went quiet (see stale()).
    void stopStale();

private:
    static HeartRateService *spInstance;

    Interface::IBle &mBle;
    Callback *mpCallback;
    ServiceHandle mSrv { };
    CharacteristicHandle mChrMeasurement { };
    CharacteristicHandle mChrLocation { };

    volatile bool mWanted = false;      // an app asked for the broadcast
    volatile bool mFailed = false;      // the last switch into it failed
    volatile bool mConnected = false;   // a receiver is connected
    volatile bool mSubscribed = false;  // ... and asked for readings
    volatile uint32_t mOwner = 0;       // the broadcasting app's process
    volatile uint32_t mLastFeedMs = 0;  // last START or UPDATE
    volatile uint32_t mSent = 0;        // readings delivered since START
    volatile bool mActive = false;      // in the live attribute table (set in onEnable)

    SDK::HrBroadcast::State state(uint32_t pid) const;
    void setWanted(bool on);
    void send(uint8_t bpm);
    /// Broadcasting and in the table, without waiting on Bluetooth's lock:
    /// apps ask from the kernel's app thread, which mustn't wait for a restart.
    bool live() const;

    // IBle::StatusCallback
    virtual void onEnable() override;
    virtual void onConnect(const Ble::Address &addr) override;
    virtual void onDisconnect(uint8_t reason) override;

    // IBle::CharacteristicCallback
    virtual void onNotifyIndicate(Ble::CharacteristicHandle chrHandle,
            bool notify, bool indicate) override;
};

}  /* namespace Ble */

#endif /* __COMPONENT_BLE_SERVICE_HRS_HPP */
