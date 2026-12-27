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

/// Bitmask flags matching WatchSettingsLocal::sound toggles.
inline constexpr uint8_t kCustomBuzzerSoundButtons  = 1u << 0;
inline constexpr uint8_t kCustomBuzzerSoundMsgCalls = 1u << 1;
inline constexpr uint8_t kCustomBuzzerSoundAlerts   = 1u << 2;

/// Sync per-profile enabled states into WatchSettingsLocal::sound flags.
/// Only categories explicitly configured via `<profile>.en` are updated.
/// Returns true if any flag changed.
bool syncCustomBuzzerToLocalSound(const CustomBuzzerStore& store,
                                  bool&                    soundButtons,
                                  bool&                    soundMsgCalls,
                                  bool&                    soundAlerts);

/// Apply an explicit user toggle edit from Settings > Sounds (indicated by
/// kCustomBuzzerSound* bits) into an already-loaded CustomBuzzerStore so
/// native sound toggles are never locked out by a stale `<profile>.en` value.
void applyLocalSoundEditToCustomBuzzer(CustomBuzzerStore& store,
                                       uint8_t            soundChangedMask,
                                       bool               soundButtons,
                                       bool               soundMsgCalls,
                                       bool               soundAlerts);

/// Reconcile a freshly loaded CustomBuzzerStore against persisted
/// WatchSettingsLocal::sound flags (e.g. at boot or after an unchanged MSD
/// session) while preserving split Messages vs Calls settings unless
/// explicitly overridden via @p soundOverrideMask.
void reconcileCustomBuzzerWithLocalSound(CustomBuzzerStore& store,
                                         bool               soundButtons,
                                         bool               soundMsgCalls,
                                         bool               soundAlerts,
                                         uint8_t            soundOverrideMask = 0);

/// True when an app-relative SharedData path refers to chimelab.json or chimelab.bak
/// (tolerating redundant slashes, `./` segments, and case differences on FatFs).
bool isCustomBuzzerSharedPath(const char* relativePath);

} // namespace Settings

#endif // SETTINGS_CUSTOM_BUZZER_CONFIG_HPP
