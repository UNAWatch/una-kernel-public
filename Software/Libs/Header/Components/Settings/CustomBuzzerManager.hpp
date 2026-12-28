/**
 ******************************************************************************
 * @file    CustomBuzzerManager.hpp
 * @brief   Kernel-side reader for custom buzzer profiles stored in
 *          2:/Apps/SharedData/chimelab.json.
 ******************************************************************************
 */

#ifndef SETTINGS_CUSTOM_BUZZER_MANAGER_HPP
#define SETTINGS_CUSTOM_BUZZER_MANAGER_HPP

#include "Components/Settings/CustomBuzzerConfig.hpp"
#include "WatchSettingsLocal.hpp"
#include "OS.hpp"

namespace Settings
{

enum class CustomBuzzerSyncResult : uint8_t {
    NoConfig,      ///< No valid chimelab.json/.bak present; store reset to defaults
    Persisted,     ///< Profiles loaded and local_settings.json synced/persisted
    PersistFailed, ///< Profiles loaded, but persisting synced local_settings.json failed
};

class CustomBuzzerManager
{
public:
    static constexpr const char* kPrimaryPath = kCustomBuzzerPrimaryPath;
    static constexpr const char* kBackupPath  = kCustomBuzzerBackupPath;

    static CustomBuzzerManager& GetInstance()
    {
        static CustomBuzzerManager sInstance;
        return sInstance;
    }

    /// Load custom buzzer profiles from flash (falls back to .bak if primary fails).
    bool load();

    /// Load custom buzzer profiles at boot and reconcile with persisted local_settings.json
    /// (including when recovered from its .bak fallback).
    bool loadAndReconcileLocalSettings(bool hasPersistedLocalSettings);

    /// Refresh after USB MSD closes: returns true if chimelab.json/.bak was
    /// newly added or modified on disk and needs a local_settings.json sync.
    bool refreshAfterMsd();

    /// Reload custom buzzer profiles and sync enabled flags into local_settings.json.
    CustomBuzzerSyncResult reloadAndSyncLocalSettings(WatchSettingsLocal& outSettings, bool& outChanged);

    /// True if an earlier sync attempt failed to persist and needs a Backend retry.
    bool hasPendingSyncRetry();

    /// Update in-memory enabled states when the user toggles Settings > Sounds.
    void applyLocalSoundEdit(uint8_t soundChangedMask,
                             bool    soundButtons,
                             bool    soundMsgCalls,
                             bool    soundAlerts);

    /// Thread-safe pattern lookup for a system sound category.
    CustomBuzzerResolve resolve(CustomBuzzerProfile      profile,
                                Interface::IBuzzer::Note outNotes[],
                                uint8_t&                 outCount);

private:
    enum class LoadPathStatus : uint8_t {
        Loaded,
        AbsentOrInvalid,
        TransientError,
    };

    CustomBuzzerManager();

    LoadPathStatus loadFromPath(const char* path, CustomBuzzerStore& out, uint64_t& outHash);
    bool loadLocked(bool& outDiskChanged, bool& outTransientError);

    OS::Mutex         mMutex;
    CustomBuzzerStore mStore {};
    CustomBuzzerStore mLoadScratch {};
    bool              mHasLoadedFile = false;
    uint64_t          mLastFileHash  = 0;
    bool              mHasSyncedFile = false;
    uint64_t          mLastSyncedHash = 0;
    bool              mHasFailedSync = false;
    uint64_t          mFailedSyncHash = 0;
    uint8_t           mOverrideMaskAfterFailedSync = 0;
};

} // namespace Settings

#endif // SETTINGS_CUSTOM_BUZZER_MANAGER_HPP
