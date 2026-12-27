/**
 ******************************************************************************
 * @file    WatchSettingsAccessories.hpp
 * @brief   Watch-local settings for remembered external BLE accessories.
 ******************************************************************************
 *
 * Persisted list of remembered accessories (HR straps for v1) plus the
 * external-HR source mode. Watch-local, not phone-synced for v1. Shaped for
 * multiple accessory kinds; only "hrm" ships now.
 *
 * @code{.json}
 * { "version": 3,
 *   "mode": 0,
 *   "ebike": true,
 *   "accessories": [
 *     { "kind": "hrm", "addrType": 1, "addr": "AA:BB:CC:DD:EE:FF",
 *       "name": "Garmin HRM-Pro", "encrypted": false },
 *     { "kind": "ebike", "addrType": 0, "addr": "C3:FC:37:79:B7:C2",
 *       "name": "EkanoAL 4DB", "encrypted": false }
 *   ] }
 * @endcode
 *
 * `mode` replaces the v1 boolean `enabled`; v1 files migrate on read
 * (enabled:true -> ExternalAndWrist, false -> Off).
 *
 * v3 adds the e-bike: an accessory of kind "ebike" (at most one) whose battery
 * the watch face shows while `ebike` is on. Files without the key read as off.
 */

#ifndef __WATCH_SETTINGS_ACCESSORIES_HPP
#define __WATCH_SETTINGS_ACCESSORIES_HPP

#include <cstdint>
#include <string>
#include <vector>

/**
 * @brief   One remembered accessory.
 */
struct RememberedAccessory {
    static constexpr const char *kKindHrm   = "hrm";
    static constexpr const char *kKindEbike = "ebike";

    std::string kind;       // accessory kind, "hrm" or "ebike"
    uint8_t     addrType;   // BLE peer address type
    std::string addr;       // "AA:BB:CC:DD:EE:FF"
    std::string name;       // human-readable, from advertising/discovery
    bool        encrypted;  // strap requires pairing/encryption

    bool operator==(const RememberedAccessory& o) const
    {
        return kind == o.kind && addrType == o.addrType && addr == o.addr &&
               name == o.name && encrypted == o.encrypted;
    }
    bool operator!=(const RememberedAccessory& o) const { return !(*this == o); }

    bool isEbike() const { return kind == kKindEbike; }
    // Anything that is not an e-bike is a strap, as every entry was before v3.
    bool isHrm() const { return !isEbike(); }
};

/**
 * @brief   External-accessory settings (watch-local).
 */
struct WatchSettingsAccessories {
    static constexpr uint8_t kVersion = 3;
    static constexpr uint8_t kMaxAccessories = 8;

    // External-HR source policy. Default Off: the feature stays inert until the
    // user enables it (keeps main releasable through the rollout).
    enum class Mode : uint8_t {
        Off              = 0,  // external HR disabled — wrist optical only
        ExternalAndWrist = 1,  // prefer the strap, fall back to wrist optical
        ExternalOnly     = 2,  // strap only — HR is invalid when no strap data
    };

    uint32_t version = kVersion;
    Mode     mode    = Mode::Off;
    std::vector<RememberedAccessory> accessories;
    // Show the e-bike's battery: connect to the remembered e-bike whenever no
    // strap is in use. Off by default.
    bool     ebike   = false;

    // The remembered e-bike, or nullptr.
    const RememberedAccessory* findEbike() const
    {
        for (const RememberedAccessory& a : accessories) {
            if (a.isEbike()) {
                return &a;
            }
        }
        return nullptr;
    }

    // True when the external-HR feature should acquire a strap at all.
    bool isEnabled() const { return mode != Mode::Off; }
    // True when wrist-optical fallback is disallowed (report invalid instead).
    bool isExternalOnly() const { return mode == Mode::ExternalOnly; }

    bool operator==(const WatchSettingsAccessories& o) const
    {
        return version == o.version && mode == o.mode &&
               accessories == o.accessories && ebike == o.ebike;
    }
    bool operator!=(const WatchSettingsAccessories& o) const
    {
        return !(*this == o);
    }
};

#endif // __WATCH_SETTINGS_ACCESSORIES_HPP
