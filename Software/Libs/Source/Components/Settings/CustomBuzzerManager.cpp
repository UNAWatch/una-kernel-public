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

    const size_t fileSize = file->size();
    if (fileSize == 0 || fileSize >= kMaxFileBytes) {
        file->close();
        LOG_WARNING("Skipping %s: invalid size %u\n", path, static_cast<unsigned>(fileSize));
        return false;
    }

    static char sReadBuf[kMaxFileBytes];
    size_t bytesRead = 0;
    const bool ok = file->read(sReadBuf, fileSize, bytesRead);
    file->close();

    if (!ok || bytesRead != fileSize) {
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

CustomBuzzerSyncResult CustomBuzzerManager::reloadAndSyncLocalSettings(
    WatchSettingsLocal& outSettings, bool& outChanged)
{
    outChanged = false;
    if (!load()) {
        return CustomBuzzerSyncResult::NoConfig;
    }

    CustomBuzzerStore snapshot{};
    if (!mMutex.lock()) {
        return CustomBuzzerSyncResult::PersistFailed;
    }
    snapshot = mStore;
    mMutex.release();

    Settings::LocalManager& slm = Settings::LocalManager::GetInstance();
    bool synced = false;
    WatchSettingsLocal persisted{};

    // Atomic read-modify-write under LocalManager's mutex: preserves concurrent
    // changes to unrelated local settings and only updates the live cache once
    // persisted to flash.
    const bool saved = slm.updateSettings([&](WatchSettingsLocal& sett) {
        synced = syncCustomBuzzerToLocalSound(snapshot, sett.sound.buttons,
                                              sett.sound.msgCalls, sett.sound.alerts);
        persisted = sett;
    });

    if (!saved) {
        LOG_ERROR("Failed to persist synced local_settings.json sound flags\n");
        return CustomBuzzerSyncResult::PersistFailed;
    }

    outSettings = persisted;
    outChanged  = synced;
    if (outChanged) {
        LOG_INFO("Synced local_settings.json sound flags (btn=%u, msgCalls=%u, alerts=%u)\n",
                 static_cast<unsigned>(persisted.sound.buttons),
                 static_cast<unsigned>(persisted.sound.msgCalls),
                 static_cast<unsigned>(persisted.sound.alerts));
    }
    return CustomBuzzerSyncResult::Persisted;
}

} // namespace Settings
