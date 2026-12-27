/**
 ******************************************************************************
 * @file    ProfileBas.hpp
 * @brief   Battery Service (0x180F) accessory profile, for e-bike batteries.
 ******************************************************************************
 *
 * Subscribes to Battery Level (0x2A19) and turns its notifications into
 * BatteryLevel samples. The firmware's BLE library can subscribe but cannot
 * issue a GATT read, so a value arrives only when the peer notifies: a Shimano
 * EP801 does so when its state of charge changes, which means the first
 * reading can take a while after connecting.
 *
 * Shimano drive units do not advertise 0x180F. They are found by the Shimano
 * company ID in their Manufacturer Specific Data instead, which the profile
 * reports through advertisedCompanyId().
 *
 * Pure logic, no BlueNRG/OS deps, so it is host-unit-tested.
 *
 ******************************************************************************
 */

#ifndef PROFILE_BAS_HPP
#define PROFILE_BAS_HPP

#include <cstdint>

#include "IAccessoryProfile.hpp"

namespace Ble
{

/**
 * @brief   Battery Service profile (0x180F / 0x2A19).
 */
class ProfileBas : public IAccessoryProfile {
public:

    /// Bluetooth SIG company identifier of Shimano Inc.
    static constexpr uint16_t kCompanyShimano = 0x044A;

    /**
     * @param   companyId: company ID to find the peer by in its advertising, or
     *          0 to match only peers that advertise the Battery Service.
     */
    explicit ProfileBas(uint16_t companyId = 0) : mCompanyId(companyId) {}

    uint16_t serviceUuid() const override { return kServiceUuid; }
    uint16_t advertisedCompanyId() const override { return mCompanyId; }
    uint16_t characteristicUuid() const override { return kLevelUuid; }

    bool onCharByUuidResp(uint16_t declHandle, const uint8_t *value,
            uint8_t len) override;

    uint16_t valueHandle() const override { return mValueHandle; }
    uint16_t cccdHandle() const override { return mCccdHandle; }

    /**
     * @brief   Whether the discovered Battery Level declares Notify. Without it
     *          no reading will ever arrive; kept for the log.
     */
    bool canNotify() const { return mCanNotify; }

    bool parseNotification(uint16_t attrHandle, const uint8_t *data,
            uint8_t len, AccessorySample &out) override;

    void reset() override;

private:

    static constexpr uint16_t kServiceUuid = 0x180F;
    static constexpr uint16_t kLevelUuid   = 0x2A19;

    static constexpr uint8_t kPropNotify = 0x10;   // characteristic properties
    static constexpr uint8_t kMaxPercent = 100;
    static constexpr uint8_t kTrustGood  = 3;

    uint16_t mCompanyId;
    uint16_t mValueHandle { 0 };
    uint16_t mCccdHandle  { 0 };
    bool     mCanNotify   { false };
};

}  /* namespace Ble */

#endif /* PROFILE_BAS_HPP */
