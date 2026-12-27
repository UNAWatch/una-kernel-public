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
    static constexpr const char* kPrimaryPath = "2:/Apps/SharedData/chimelab.json";
    static constexpr const char* kBackupPath  = "2:/Apps/SharedData/chimelab.bak";

    static CustomBuzzerManager& GetInstance()
    {
        static CustomBuzzerManager sInstance;
        return sInstance;
    }

    /// Load custom buzzer profiles from flash (falls back to .bak if primary fails).
    bool load();

    /// Reload custom buzzer profiles and sync enabled flags into local_settings.json.
    CustomBuzzerSyncResult reloadAndSyncLocalSettings(WatchSettingsLocal& outSettings, bool& outChanged);

    /// Thread-safe pattern lookup for a system sound category.
    CustomBuzzerResolve resolve(CustomBuzzerProfile      profile,
                                Interface::IBuzzer::Note outNotes[],
                                uint8_t&                 outCount);

private:
    CustomBuzzerManager();

    bool loadFromPath(const char* path, CustomBuzzerStore& out);

    OS::Mutex         mMutex;
    CustomBuzzerStore mStore {};
};

} // namespace Settings

#endif // SETTINGS_CUSTOM_BUZZER_MANAGER_HPP
