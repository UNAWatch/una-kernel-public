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

inline constexpr uint8_t kMaxCustomNotes = 32;
inline constexpr uint8_t kMaxCustomChunks =
    (kMaxCustomNotes + Interface::IBuzzer::skMaxNotes - 1u) /
    Interface::IBuzzer::skMaxNotes;
inline constexpr size_t  kMaxCustomJsonBytes = 4096;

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
    Interface::IBuzzer::Note notes[kMaxCustomNotes] {};

    void reset()
    {
        hasEnabled = false;
        enabled    = true;
        notesCount = 0;
        for (uint8_t i = 0; i < kMaxCustomNotes; ++i) {
            notes[i] = Interface::IBuzzer::Note{};
        }
    }
};

struct CustomBuzzerStore {
    bool                loaded = false;
    CustomBuzzerPattern profiles[static_cast<uint8_t>(CustomBuzzerProfile::Count)] {};

    void reset()
    {
        loaded = false;
        for (uint8_t i = 0; i < static_cast<uint8_t>(CustomBuzzerProfile::Count); ++i) {
            profiles[i].reset();
        }
    }
};

struct CustomBuzzerEnabledFlags {
    bool loaded = false;
    bool hasEnabled[static_cast<uint8_t>(CustomBuzzerProfile::Count)] {};
    bool enabled[static_cast<uint8_t>(CustomBuzzerProfile::Count)] {};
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
/// When @p outNotes is non-null, it must hold at least kMaxCustomNotes entries.
CustomBuzzerResolve resolveCustomBuzzerPattern(const CustomBuzzerStore& store,
                                               CustomBuzzerProfile      profile,
                                               Interface::IBuzzer::Note outNotes[],
                                               uint8_t&                 outCount);

/// Enqueue a resolved custom buzzer melody (up to kMaxCustomNotes) in
/// back-to-back chunks of at most Interface::IBuzzer::skMaxNotes notes.
/// Stops and returns false if @p notes is null, @p count is 0, or any chunk fails.
template <typename PlayChunkFn>
bool playCustomBuzzerInChunks(const Interface::IBuzzer::Note* notes,
                              uint8_t                         count,
                              PlayChunkFn&&                   playChunk)
{
    if (notes == nullptr || count == 0) {
        return false;
    }

    constexpr uint8_t kChunkMax = Interface::IBuzzer::skMaxNotes;
    const uint8_t total = (count <= kMaxCustomNotes) ? count : kMaxCustomNotes;
    uint8_t offset = 0;
    while (offset < total) {
        const uint8_t remaining = static_cast<uint8_t>(total - offset);
        const uint8_t chunkLen  = (remaining > kChunkMax) ? kChunkMax : remaining;
        if (!playChunk(notes + offset, chunkLen)) {
            return false;
        }
        offset = static_cast<uint8_t>(offset + chunkLen);
    }
    return true;
}

/// Bitmask flags matching WatchSettingsLocal::sound toggles.
inline constexpr uint8_t kCustomBuzzerSoundButtons  = 1u << 0;
inline constexpr uint8_t kCustomBuzzerSoundMsgCalls = 1u << 1;
inline constexpr uint8_t kCustomBuzzerSoundAlerts   = 1u << 2;

/// Extract a small snapshot of per-profile enabled flags (avoids copying a full
/// CustomBuzzerStore onto a task stack when syncing across mutex boundaries).
CustomBuzzerEnabledFlags extractCustomBuzzerEnabledFlags(const CustomBuzzerStore& store);

/// Sync per-profile enabled states into WatchSettingsLocal::sound flags.
/// Only categories explicitly configured via `<profile>.en` and not excluded
/// by @p preserveOverrideMask are updated. Returns true if any flag changed.
bool syncCustomBuzzerToLocalSound(const CustomBuzzerEnabledFlags& flags,
                                  bool&                           soundButtons,
                                  bool&                           soundMsgCalls,
                                  bool&                           soundAlerts,
                                  uint8_t                         preserveOverrideMask = 0);

/// Convenience overload syncing directly from a CustomBuzzerStore.
bool syncCustomBuzzerToLocalSound(const CustomBuzzerStore& store,
                                  bool&                    soundButtons,
                                  bool&                    soundMsgCalls,
                                  bool&                    soundAlerts,
                                  uint8_t                  preserveOverrideMask = 0);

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

static constexpr const char* kCustomBuzzerPrimaryPath = "2:/Apps/SharedData/chimelab.json";
static constexpr const char* kCustomBuzzerBackupPath  = "2:/Apps/SharedData/chimelab.bak";

/// True when an app-relative SharedData path refers to chimelab.json or chimelab.bak
/// (tolerating redundant slashes, `./` segments, and case differences on FatFs).
bool isCustomBuzzerSharedPath(const char* relativePath);

/// True when a normalized full FatFs path refers to chimelab.json or chimelab.bak
/// (case-insensitive to match FatFs LFN comparisons).
bool isCustomBuzzerFullPath(const char* fullPath);

} // namespace Settings

#endif // SETTINGS_CUSTOM_BUZZER_CONFIG_HPP
