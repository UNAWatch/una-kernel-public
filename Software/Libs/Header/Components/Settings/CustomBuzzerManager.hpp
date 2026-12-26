/**
 ******************************************************************************
 * @file    CustomBuzzerManager.hpp
 * @brief   Kernel-side reader for custom buzzer profiles stored in
 *          2:/Apps/SharedData/chimelab.json.
 ******************************************************************************
 */

#ifndef SETTINGS_CUSTOM_BUZZER_MANAGER_HPP
#define SETTINGS_CUSTOM_BUZZER_MANAGER_HPP

#include <atomic>

#include "Components/Settings/CustomBuzzerConfig.hpp"
#include "WatchSettingsLocal.hpp"
#include "OS.hpp"

namespace Settings
{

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
    bool reloadAndSyncLocalSettings(WatchSettingsLocal& outSettings, bool& outChanged);

    /// Monotonic generation bumped atomically whenever custom buzzer sync
    /// updates WatchSettingsLocal::sound under LocalManager's mutex.
    uint32_t soundSyncGen() const { return mSoundSyncGen.load(); }

    /// Thread-safe pattern lookup for a system sound category.
    CustomBuzzerResolve resolve(CustomBuzzerProfile      profile,
                                Interface::IBuzzer::Note outNotes[],
                                uint8_t&                 outCount);

private:
    CustomBuzzerManager();

    bool loadFromPath(const char* path, CustomBuzzerStore& out);

    OS::Mutex             mMutex;
    CustomBuzzerStore     mStore {};
    std::atomic<uint32_t> mSoundSyncGen { 0 };
};

} // namespace Settings

#endif // SETTINGS_CUSTOM_BUZZER_MANAGER_HPP
