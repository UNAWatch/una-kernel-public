/**
 ******************************************************************************
 * @file    ProfileSwitch.hpp
 * @brief   One accessory profile slot whose profile can be swapped while idle.
 ******************************************************************************
 *
 * The firmware has a single accessory link, built around one profile. The
 * heart-rate strap and the e-bike take turns on it, so AccessoryCentral is
 * given this switch and every call is forwarded to the profile selected last.
 *
 * Select only while the link is idle: discovered handles live in the profile,
 * so swapping it mid-connection would decode one peer's data with another's
 * profile. AccessoryManager owns that rule.
 *
 ******************************************************************************
 */

#ifndef PROFILE_SWITCH_HPP
#define PROFILE_SWITCH_HPP

#include <cstdint>

#include "IAccessoryProfile.hpp"

namespace Ble
{

class ProfileSwitch : public IAccessoryProfile {
public:

    explicit ProfileSwitch(IAccessoryProfile &initial) : mpActive(&initial) {}

    /// Make `profile` the one in use, forgetting the old one's handles.
    void select(IAccessoryProfile &profile)
    {
        if (mpActive != &profile) {
            mpActive->reset();
            mpActive = &profile;
            mpActive->reset();
        }
    }

    bool isSelected(const IAccessoryProfile &profile) const
    {
        return mpActive == &profile;
    }

    uint16_t serviceUuid() const override { return mpActive->serviceUuid(); }
    uint16_t advertisedCompanyId() const override
    {
        return mpActive->advertisedCompanyId();
    }
    uint16_t characteristicUuid() const override
    {
        return mpActive->characteristicUuid();
    }
    bool onCharByUuidResp(uint16_t declHandle, const uint8_t *value,
            uint8_t len) override
    {
        return mpActive->onCharByUuidResp(declHandle, value, len);
    }
    uint16_t valueHandle() const override { return mpActive->valueHandle(); }
    uint16_t cccdHandle() const override { return mpActive->cccdHandle(); }
    bool parseNotification(uint16_t attrHandle, const uint8_t *data,
            uint8_t len, AccessorySample &out) override
    {
        return mpActive->parseNotification(attrHandle, data, len, out);
    }
    void reset() override { mpActive->reset(); }

private:
    IAccessoryProfile *mpActive;
};

}  /* namespace Ble */

#endif /* PROFILE_SWITCH_HPP */
