/**
 ******************************************************************************
 * @file    CustomBuzzerConfig.hpp
 * @brief   Pure custom buzzer profile structures, JSON parser, and resolver
 *          shared between CustomBuzzerManager and host unit tests.
 ******************************************************************************
 */

#ifndef SETTINGS_CUSTOM_BUZZER_CONFIG_HPP
#define SETTINGS_CUSTOM_BUZZER_CONFIG_HPP

#include <cstddef>
#include <cstdint>

#include "Interfaces/Components/IBuzzer.hpp"

namespace Settings
{

enum class CustomBuzzerProfile : uint8_t {
    Buttons  = 0,
    Alerts   = 1,
    Messages = 2,
    Calls    = 3,
    Count    = 4,
};

struct CustomBuzzerPattern {
    bool                     hasEnabled = false;
    bool                     enabled    = true;
    uint8_t                  notesCount = 0;
    Interface::IBuzzer::Note notes[Interface::IBuzzer::skMaxNotes] {};
};

struct CustomBuzzerStore {
    bool                loaded = false;
    CustomBuzzerPattern profiles[static_cast<uint8_t>(CustomBuzzerProfile::Count)] {};
};

enum class CustomBuzzerResolve : uint8_t {
    UseDefault, ///< No custom buzzer file loaded; play kernel default
    PlayCustom, ///< Custom pattern enabled; play returned notes
    Muted,      ///< Profile explicitly disabled in custom buzzer config
};

/// Parse a custom buzzer JSON payload (from 2:/Apps/SharedData/chimelab.json).
/// Returns false if the buffer is not valid JSON.
bool parseCustomBuzzerJson(const char* buff, size_t len, CustomBuzzerStore& out);

/// Resolve a profile against a loaded CustomBuzzerStore.
CustomBuzzerResolve resolveCustomBuzzerPattern(const CustomBuzzerStore& store,
                                               CustomBuzzerProfile      profile,
                                               Interface::IBuzzer::Note outNotes[],
                                               uint8_t&                 outCount);

/// Sync per-profile enabled states into WatchSettingsLocal::sound flags.
/// Only categories explicitly configured via `<profile>.en` are updated.
/// Returns true if any flag changed.
bool syncCustomBuzzerToLocalSound(const CustomBuzzerStore& store,
                                  bool&                    soundButtons,
                                  bool&                    soundMsgCalls,
                                  bool&                    soundAlerts);

/// True when an app-relative SharedData path refers to chimelab.json or chimelab.bak
/// (tolerating redundant slashes, `./` segments, and case differences on FatFs).
bool isCustomBuzzerSharedPath(const char* relativePath);

} // namespace Settings

#endif // SETTINGS_CUSTOM_BUZZER_CONFIG_HPP
