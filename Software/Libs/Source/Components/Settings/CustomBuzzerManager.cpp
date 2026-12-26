/**
 ******************************************************************************
 * @file    CustomBuzzerManager.cpp
 * @brief   Kernel-side reader for custom buzzer profiles stored in SharedData.
 ******************************************************************************
 */

#include "Components/Settings/CustomBuzzerManager.hpp"
#include "Components/Settings/SettingsLocalManager.hpp"

#include "FileSystem.hpp"

#define LOG_MODULE_PRX      "Settings.Buzzer"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "Logger.h"

namespace Settings
{

namespace
{
constexpr size_t kMaxFileBytes = 3072;
} // namespace

CustomBuzzerManager::CustomBuzzerManager()
{
    mMutex.init(LOG_MODULE_PRX);
}

bool CustomBuzzerManager::loadFromPath(const char* path, CustomBuzzerStore& out)
{
    auto file = FS::FileSystem::GetInstance().file(path);
    if (!file || !file->open(false, false)) {
        return false;
    }

    static char sReadBuf[kMaxFileBytes];
    size_t bytesRead = 0;
    const bool ok = file->read(sReadBuf, sizeof(sReadBuf) - 1, bytesRead);
    file->close();

    if (!ok || bytesRead == 0) {
        return false;
    }
    sReadBuf[bytesRead] = '\0';

    return parseCustomBuzzerJson(sReadBuf, bytesRead, out);
}

bool CustomBuzzerManager::load()
{
    if (!mMutex.lock()) {
        return false;
    }

    CustomBuzzerStore next{};
    bool ok = loadFromPath(kPrimaryPath, next);
    if (!ok) {
        ok = loadFromPath(kBackupPath, next);
    }

    if (ok) {
        mStore = next;
        LOG_INFO("Loaded custom buzzer profiles\n");
    } else {
        mStore = CustomBuzzerStore{};
    }

    mMutex.release();
    return ok;
}

CustomBuzzerResolve CustomBuzzerManager::resolve(CustomBuzzerProfile      profile,
                                                 Interface::IBuzzer::Note outNotes[],
                                                 uint8_t&                 outCount)
{
    if (!mMutex.lock()) {
        outCount = 0;
        return CustomBuzzerResolve::UseDefault;
    }

    const CustomBuzzerResolve res = resolveCustomBuzzerPattern(mStore, profile, outNotes, outCount);
    mMutex.release();
    return res;
}

bool CustomBuzzerManager::reloadAndSyncLocalSettings(WatchSettingsLocal& outSettings, bool& outChanged)
{
    outChanged = false;
    if (!load()) {
        return false;
    }

    CustomBuzzerStore snapshot{};
    if (!mMutex.lock()) {
        return false;
    }
    snapshot = mStore;
    mMutex.release();

    Settings::LocalManager& slm = Settings::LocalManager::GetInstance();
    WatchSettingsLocal sett = slm.getSettings();
    if (syncCustomBuzzerToLocalSound(snapshot, sett.sound.buttons,
                                     sett.sound.msgCalls, sett.sound.alerts)) {
        slm.saveSettings(sett);
        outSettings = sett;
        outChanged  = true;
        LOG_INFO("Synced local_settings.json sound flags (btn=%u, msgCalls=%u, alerts=%u)\n",
                 static_cast<unsigned>(sett.sound.buttons),
                 static_cast<unsigned>(sett.sound.msgCalls),
                 static_cast<unsigned>(sett.sound.alerts));
    }
    return true;
}

} // namespace Settings
