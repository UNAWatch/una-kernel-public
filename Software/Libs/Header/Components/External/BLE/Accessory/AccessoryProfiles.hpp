/**
 ******************************************************************************
 * @file    AccessoryProfiles.hpp
 * @brief   The profiles that take turns on the one accessory link.
 ******************************************************************************
 *
 * Built once by the ComponentFactory beside AccessoryCentral, which is given
 * `active`. AccessoryManager reaches them through instance() to choose between
 * the heart-rate strap and the e-bike before each acquisition.
 *
 ******************************************************************************
 */

#ifndef ACCESSORY_PROFILES_HPP
#define ACCESSORY_PROFILES_HPP

#include "ProfileBas.hpp"
#include "ProfileHrs.hpp"
#include "ProfileSwitch.hpp"

namespace Ble
{

struct AccessoryProfiles {
    ProfileHrs    hrs;
    ProfileBas    ebike { ProfileBas::kCompanyShimano };
    ProfileSwitch active { hrs };

    AccessoryProfiles() { spInstance = this; }
    ~AccessoryProfiles()
    {
        if (spInstance == this) {
            spInstance = nullptr;
        }
    }
    AccessoryProfiles(const AccessoryProfiles &) = delete;
    AccessoryProfiles &operator=(const AccessoryProfiles &) = delete;

    /// The constructed set, or nullptr if BLE is absent.
    static AccessoryProfiles *instance() { return spInstance; }

private:
    static inline AccessoryProfiles *spInstance = nullptr;
};

}  /* namespace Ble */

#endif /* ACCESSORY_PROFILES_HPP */
