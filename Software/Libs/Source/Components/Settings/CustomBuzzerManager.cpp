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
constexpr size_t kMaxFileBytes = kMaxCustomJsonBytes;

uint64_t fnv1a64(const char* data, size_t len)
{
    uint64_t hash = 14695981039346656037ull;
    for (size_t i = 0; i < len; ++i) {
        hash ^= static_cast<uint8_t>(data[i]);
        hash *= 1099511628211ull;
    }
    return hash;
}
} // namespace

CustomBuzzerManager::CustomBuzzerManager()
{
    mMutex.init(LOG_MODULE_PRX);
}

CustomBuzzerManager::LoadPathStatus CustomBuzzerManager::loadFromPath(
    const char* path, CustomBuzzerStore& out, uint64_t& outHash)
{
    outHash = 0;
    auto& fs = FS::FileSystem::GetInstance();
    auto file = fs.file(path);
    if (!file) {
        return LoadPathStatus::TransientError;
    }
    if (!file->open(false, false)) {
        return fs.exist(path) ? LoadPathStatus::TransientError : LoadPathStatus::AbsentOrInvalid;
    }

    const size_t fileSize = file->size();
    if (fileSize == 0 || fileSize >= kMaxFileBytes) {
        file->close();
        LOG_WARNING("Skipping %s: invalid size %u\n", path, static_cast<unsigned>(fileSize));
        return LoadPathStatus::AbsentOrInvalid;
    }

    // Protected by mMutex (all callers go through loadLocked()).
    static char sReadBuf[kMaxFileBytes];
    size_t bytesRead = 0;
    const bool ok = file->read(sReadBuf, fileSize, bytesRead);
    file->close();

    if (!ok || bytesRead != fileSize) {
        return LoadPathStatus::TransientError;
    }
    sReadBuf[bytesRead] = '\0';

    if (!parseCustomBuzzerJson(sReadBuf, bytesRead, out)) {
        return LoadPathStatus::AbsentOrInvalid;
    }
    outHash = fnv1a64(sReadBuf, bytesRead);
    return LoadPathStatus::Loaded;
}

bool CustomBuzzerManager::loadLocked(bool& outDiskChanged, bool& outTransientError)
{
    outDiskChanged    = false;
    outTransientError = false;
    mLoadScratch.reset();
    uint64_t hash = 0;
    const LoadPathStatus primaryStatus = loadFromPath(kPrimaryPath, mLoadScratch, hash);
    LoadPathStatus backupStatus = LoadPathStatus::AbsentOrInvalid;
    bool ok = (primaryStatus == LoadPathStatus::Loaded);
    if (!ok) {
        mLoadScratch.reset();
        backupStatus = loadFromPath(kBackupPath, mLoadScratch, hash);
        ok = (backupStatus == LoadPathStatus::Loaded);
    }

    if (ok) {
        outDiskChanged = (!mHasLoadedFile || hash != mLastFileHash);
        mStore         = mLoadScratch;
        mHasLoadedFile = true;
        mLastFileHash  = hash;
        LOG_INFO("Loaded custom buzzer profiles\n");
    } else if (primaryStatus == LoadPathStatus::TransientError ||
               backupStatus == LoadPathStatus::TransientError) {
        outTransientError = true;
    } else {
        outDiskChanged = mHasLoadedFile;
        mStore.reset();
        mHasLoadedFile = false;
        mLastFileHash  = 0;
    }
    return ok;
}

bool CustomBuzzerManager::load()
{
    if (!mMutex.lock()) {
        return false;
    }

    bool diskChanged = false;
    bool transientError = false;
    const bool ok = loadLocked(diskChanged, transientError);
    if (!ok && !transientError) {
        mHasSyncedFile  = false;
        mLastSyncedHash = 0;
    }
    mMutex.release();
    return ok;
}

bool CustomBuzzerManager::loadAndReconcileLocalSettings(bool hasPersistedLocalSettings)
{
    Settings::LocalManager& slm = Settings::LocalManager::GetInstance();
    const WatchSettingsLocal local = slm.getSettings();

    if (!mMutex.lock()) {
        return false;
    }

    bool diskChanged = false;
    bool transientError = false;
    const bool ok = loadLocked(diskChanged, transientError);
    if (!ok) {
        if (!transientError) {
            mHasSyncedFile               = false;
            mLastSyncedHash              = 0;
            mHasFailedSync               = false;
            mFailedSyncHash              = 0;
            mOverrideMaskAfterFailedSync = 0;
        }
        mMutex.release();
        return false;
    }
    if (hasPersistedLocalSettings) {
        reconcileCustomBuzzerWithLocalSound(mStore, local.sound.buttons,
                                            local.sound.msgCalls, local.sound.alerts,
                                            local.soundOverrideMask);
        mHasSyncedFile  = true;
        mLastSyncedHash = mLastFileHash;
        mMutex.release();
        return true;
    }
    const CustomBuzzerEnabledFlags snapshot = extractCustomBuzzerEnabledFlags(mStore);
    const uint64_t loadedHash = mLastFileHash;
    mMutex.release();

    const bool saved = slm.updateSettings([&](WatchSettingsLocal& sett) {
        syncCustomBuzzerToLocalSound(snapshot, sett.sound.buttons,
                                     sett.sound.msgCalls, sett.sound.alerts, 0u);
        sett.soundOverrideMask = 0;
    });
    if (!saved) {
        if (mMutex.lock()) {
            mHasSyncedFile               = false;
            mLastSyncedHash              = 0;
            mHasFailedSync               = true;
            mFailedSyncHash              = loadedHash;
            mOverrideMaskAfterFailedSync = 0;
            mMutex.release();
        }
        LOG_ERROR("Failed to persist initial synced local_settings.json sound flags\n");
        return false;
    }
    if (mMutex.lock()) {
        if (mHasLoadedFile && mLastFileHash == loadedHash) {
            mHasSyncedFile  = true;
            mLastSyncedHash = loadedHash;
        }
        mMutex.release();
    }
    return true;
}

bool CustomBuzzerManager::hasPendingSyncRetry()
{
    if (!mMutex.lock()) {
        return false;
    }
    const bool pending = mHasFailedSync;
    mMutex.release();
    return pending;
}

bool CustomBuzzerManager::refreshAfterMsd()
{
    Settings::LocalManager& slm = Settings::LocalManager::GetInstance();
    const WatchSettingsLocal local = slm.getSettings();

    if (!mMutex.lock()) {
        return false;
    }

    bool diskChanged = false;
    bool transientError = false;
    const bool ok = loadLocked(diskChanged, transientError);
    if (!ok) {
        if (transientError) {
            mMutex.release();
            return true;
        }
        mHasSyncedFile               = false;
        mLastSyncedHash              = 0;
        mHasFailedSync               = false;
        mFailedSyncHash              = 0;
        mOverrideMaskAfterFailedSync = 0;
        mMutex.release();
        return false;
    } else if (!diskChanged) {
        // chimelab.json was untouched over USB MSD: keep any user sound-toggle
        // state from local_settings.json rather than overwriting it.
        reconcileCustomBuzzerWithLocalSound(mStore, local.sound.buttons,
                                            local.sound.msgCalls, local.sound.alerts,
                                            local.soundOverrideMask);
    }
    mMutex.release();
    return ok && diskChanged;
}

void CustomBuzzerManager::applyLocalSoundEdit(uint8_t soundChangedMask,
                                              bool    soundButtons,
                                              bool    soundMsgCalls,
                                              bool    soundAlerts)
{
    if (soundChangedMask == 0) {
        return;
    }
    if (!mMutex.lock()) {
        return;
    }
    applyLocalSoundEditToCustomBuzzer(mStore, soundChangedMask,
                                      soundButtons, soundMsgCalls, soundAlerts);
    if (mHasFailedSync) {
        mOverrideMaskAfterFailedSync =
            static_cast<uint8_t>((mOverrideMaskAfterFailedSync | soundChangedMask) & 0x07u);
    }
    mMutex.release();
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
    Settings::LocalManager& slm = Settings::LocalManager::GetInstance();
    const WatchSettingsLocal currentLocal = slm.getSettings();

    CustomBuzzerEnabledFlags snapshot{};
    uint64_t loadedHash    = 0;
    uint8_t  preservedMask = 0;

    if (!mMutex.lock()) {
        return CustomBuzzerSyncResult::PersistFailed;
    }
    bool diskChanged = false;
    bool transientError = false;
    const bool ok = loadLocked(diskChanged, transientError);
    if (!ok) {
        if (transientError) {
            mMutex.release();
            return CustomBuzzerSyncResult::PersistFailed;
        }
        mHasSyncedFile               = false;
        mLastSyncedHash              = 0;
        mHasFailedSync               = false;
        mFailedSyncHash              = 0;
        mOverrideMaskAfterFailedSync = 0;
        mMutex.release();
        return CustomBuzzerSyncResult::NoConfig;
    }

    loadedHash = mLastFileHash;
    if (mHasSyncedFile && loadedHash == mLastSyncedHash && !mHasFailedSync) {
        // Duplicate reload notification for already-synced content: keep any
        // accepted sound overrides instead of re-applying the profile file.
        reconcileCustomBuzzerWithLocalSound(mStore, currentLocal.sound.buttons,
                                            currentLocal.sound.msgCalls,
                                            currentLocal.sound.alerts,
                                            currentLocal.soundOverrideMask);
        mMutex.release();
        outSettings = currentLocal;
        outChanged  = false;
        return CustomBuzzerSyncResult::Persisted;
    }
    if (mHasFailedSync && loadedHash == mFailedSyncHash) {
        preservedMask = static_cast<uint8_t>(mOverrideMaskAfterFailedSync & 0x07u);
        if (preservedMask != 0) {
            // Preserve sound edits accepted after the failed sync attempt so
            // retrying the unchanged file does not reverse a user toggle.
            applyLocalSoundEditToCustomBuzzer(mStore, preservedMask,
                                              currentLocal.sound.buttons,
                                              currentLocal.sound.msgCalls,
                                              currentLocal.sound.alerts);
        }
    } else if (mHasFailedSync) {
        // A genuinely new/modified profile file replaced the failed one.
        mHasFailedSync               = false;
        mFailedSyncHash              = 0;
        mOverrideMaskAfterFailedSync = 0;
    }
    snapshot = extractCustomBuzzerEnabledFlags(mStore);
    mMutex.release();

    bool synced      = false;
    bool hadOverride = false;
    WatchSettingsLocal persisted{};

    // Atomic read-modify-write under LocalManager's mutex: preserves concurrent
    // changes to unrelated local settings and only updates the live cache once
    // persisted to flash.
    const bool saved = slm.updateSettings([&](WatchSettingsLocal& sett) {
        const uint8_t keepMask = static_cast<uint8_t>(sett.soundOverrideMask & preservedMask);
        synced = syncCustomBuzzerToLocalSound(snapshot, sett.sound.buttons,
                                              sett.sound.msgCalls, sett.sound.alerts,
                                              keepMask);
        hadOverride = (sett.soundOverrideMask != keepMask);
        sett.soundOverrideMask = keepMask;
        persisted = sett;
    });

    if (!saved) {
        if (mMutex.lock()) {
            mHasSyncedFile  = false;
            mLastSyncedHash = 0;
            if (!mHasFailedSync || mFailedSyncHash != loadedHash) {
                mHasFailedSync               = true;
                mFailedSyncHash              = loadedHash;
                mOverrideMaskAfterFailedSync = 0;
            }
            mMutex.release();
        }
        LOG_ERROR("Failed to persist synced local_settings.json sound flags\n");
        return CustomBuzzerSyncResult::PersistFailed;
    }

    if (mMutex.lock()) {
        if (mHasLoadedFile && mLastFileHash == loadedHash) {
            mHasSyncedFile  = true;
            mLastSyncedHash = loadedHash;
        }
        if (mHasFailedSync && mFailedSyncHash == loadedHash) {
            mHasFailedSync               = false;
            mFailedSyncHash              = 0;
            mOverrideMaskAfterFailedSync = 0;
        }
        mMutex.release();
    }

    outSettings = persisted;
    outChanged  = synced || hadOverride;
    if (outChanged) {
        LOG_INFO("Synced local_settings.json sound flags (btn=%u, msgCalls=%u, alerts=%u)\n",
                 static_cast<unsigned>(persisted.sound.buttons),
                 static_cast<unsigned>(persisted.sound.msgCalls),
                 static_cast<unsigned>(persisted.sound.alerts));
    }
    return CustomBuzzerSyncResult::Persisted;
}

} // namespace Settings
