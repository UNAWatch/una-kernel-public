/**
 ******************************************************************************
 * @file    ProfileBas.cpp
 * @brief   Battery Service (0x180F) accessory profile, for e-bike batteries.
 ******************************************************************************
 *
 * Pure parsing logic only (no BlueNRG/OS deps) so it is host-unit-tested.
 *
 ******************************************************************************
 */

#include "ProfileBas.hpp"

namespace Ble
{

bool ProfileBas::onCharByUuidResp(uint16_t declHandle, const uint8_t *value,
        uint8_t len)
{
    (void)declHandle;

    uint16_t handle = 0;
    if (!matchCharDeclaration(value, len, kLevelUuid, handle)) {
        return false;
    }

    mValueHandle = handle;
    // The CCCD descriptor sits immediately after the value attribute.
    mCccdHandle = static_cast<uint16_t>(handle + 1);
    mCanNotify = (value[0] & kPropNotify) != 0;
    return true;
}

bool ProfileBas::parseNotification(uint16_t attrHandle, const uint8_t *data,
        uint8_t len, AccessorySample &out)
{
    if (data == nullptr || len < 1) {
        return false;
    }

    // Once discovery has recorded our handle, reject notifications for any
    // other attribute: an e-bike notifies on its own services too.
    if (mValueHandle != 0 && attrHandle != mValueHandle) {
        return false;
    }

    // Battery Level is a single uint8 percentage; anything above 100 is not
    // one.
    if (data[0] > kMaxPercent) {
        return false;
    }

    out = AccessorySample {};
    out.kind  = AccessorySample::Kind::BatteryLevel;
    out.value = data[0];
    out.trust = kTrustGood;
    return true;
}

void ProfileBas::reset()
{
    mValueHandle = 0;
    mCccdHandle = 0;
    mCanNotify = false;
}

}  /* namespace Ble */
