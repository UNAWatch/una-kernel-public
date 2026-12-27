/**
 ******************************************************************************
 * @file    AccessoryManager.cpp
 * @brief   Orchestrates external BLE accessory acquisition for apps.
 ******************************************************************************
 */

#define LOG_MODULE_PRX      "App.Accessory"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "Logger.h"

#include "App/AccessoryManager.hpp"

#include <cstring>
#include <cstdio>

#include "SDK/Messages/AccessoryMessages.hpp"
#include "SettingsAccessories.hpp"
#include "FaceData.hpp"
#include "Accessory/AccessoryProfiles.hpp"
#include "Instances/InstanceSensorLayer.hpp"
#include "App/Manager.hpp"
#include "App/Application.hpp"

namespace App
{

static_assert(AccessoryManager::kEbikeNoReading == FaceData::kEbikeNoReading,
        "the watch face shows \"--\" for this value");

namespace {

// The stored "AA:BB:..:FF" string is display order (addr[5]..addr[0]); reverse
// to BLE wire order (addr[0]=LSB) so it matches advertising-report addresses.
bool parseAddr(const std::string &text, uint8_t addr[6])
{
    unsigned b[6];
    if (std::sscanf(text.c_str(), "%x:%x:%x:%x:%x:%x",
            &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6) {
        return false;
    }
    for (int i = 0; i < 6; ++i) {
        addr[i] = static_cast<uint8_t>(b[5 - i] & 0xFF);
    }
    return true;
}

} // namespace

AccessoryManager::AccessoryManager()
{
    if (!mMutex.init("AccessoryMgr", /*recursive=*/true)) {
        LOG_ERROR("mutex creation failed (RTOS heap?)\n");
    }
}

void AccessoryManager::attachSampleCallback(Ble::AccessoryCentral &central)
{
    if (!mCallbackAttached) {
        central.attachSampleCallback(this);
        mCallbackAttached = true;
    }
}

bool AccessoryManager::prepare(uint32_t kinds, uint32_t ownerPid)
{
    OS::MutexCS lock(mMutex);
    if ((kinds & SDK::Accessory::Kind::HRM) == 0) {
        return false;  // nothing we support requested
    }

    // One link: while the e-bike holds it, the strap stays off and the app
    // gets wrist HR. Turning the e-bike off frees it for the next workout.
    if (mEbikeActive) {
        LOG_INFO("prepare ignored: the e-bike holds the accessory link\n");
        return false;
    }
    if (mDiscovering) {
        LOG_INFO("prepare ignored: settings scan running\n");
        return false;
    }

    // Don't let a second app hijack a link another app already owns. (The owner
    // re-preparing is fine; a crashed owner is cleared first via onAppStopped.)
    if (mActive && mOwnerPid != 0 && mOwnerPid != ownerPid) {
        LOG_WARNING("prepare ignored: HRM owned by 0x%08lX (caller 0x%08lX)\n",
                (unsigned long)mOwnerPid, (unsigned long)ownerPid);
        return false;
    }

    // Reload so a freshly-edited (settings screen) enable/strap list is honored.
    Settings::Accessories::GetInstance().load();
    WatchSettingsAccessories cfg =
            Settings::Accessories::GetInstance().getSettings();
    if (!cfg.isEnabled()) {
        LOG_INFO("prepare ignored: feature disabled\n");
        return false;
    }
    Ble::AccessoryCentral *central = Ble::AccessoryCentral::instance();
    Ble::AccessoryProfiles *profiles = Ble::AccessoryProfiles::instance();
    if (central == nullptr || profiles == nullptr) {
        LOG_WARNING("prepare ignored: no BLE accessory link\n");
        return false;
    }

    // Not mid-acquisition (mActive is false here unless this owner is
    // re-preparing, and then the strap profile is already selected). Checked
    // before the allow-list is touched, which a busy link is still using.
    if (!mActive && !central->isIdle()) {
        LOG_WARNING("prepare ignored: accessory link busy\n");
        return false;
    }

    // Strict filtering: acquisition connects only to remembered straps -- not
    // to the remembered e-bike. With none there is nothing to acquire: pair
    // one first.
    uint8_t straps[WatchSettingsAccessories::kMaxAccessories][6];
    uint8_t allowed = 0;
    for (const RememberedAccessory &a : cfg.accessories) {
        if (allowed < WatchSettingsAccessories::kMaxAccessories &&
                a.isHrm() && parseAddr(a.addr, straps[allowed])) {
            ++allowed;
        }
    }
    if (allowed == 0) {
        LOG_INFO("prepare ignored: no remembered straps\n");
        return false;
    }

    if (!mActive) {
        profiles->active.select(profiles->hrs);
        central->setPersistent(false);
    }
    central->clearAllowedDevices();
    for (uint8_t i = 0; i < allowed; ++i) {
        central->addAllowedDevice(straps[i]);
    }

    attachSampleCallback(*central);

    // Source policy: External Only disables wrist-optical fallback (HR reads
    // invalid when the strap has no fresh data); External & Wrist keeps it.
    Instance::SensorLayer::getInstance().getSensorBody()
            .setHrExternalOnly(cfg.isExternalOnly());

    mOwnerPid = ownerPid;
    mActive = true;
    LOG_INFO("prepare: acquiring HRM (owner 0x%08lX, mode %u)\n",
            (unsigned long)ownerPid, static_cast<unsigned>(cfg.mode));
    central->requestAcquire();
    return true;
}

void AccessoryManager::release(uint32_t callerPid)
{
    OS::MutexCS lock(mMutex);
    if (!mActive) {
        return;
    }
    // Only the owning app may release the link.
    if (callerPid != mOwnerPid) {
        LOG_WARNING("release ignored: caller 0x%08lX != owner 0x%08lX\n",
                (unsigned long)callerPid, (unsigned long)mOwnerPid);
        return;
    }
    releaseActive();
}

void AccessoryManager::releaseActive()
{
    OS::MutexCS lock(mMutex);
    LOG_INFO("release\n");
    if (Ble::AccessoryCentral *central = Ble::AccessoryCentral::instance()) {
        central->release();
    }
    Sensor::Body &body = Instance::SensorLayer::getInstance().getSensorBody();
    // Restore wrist-optical fallback for background (non-workout) HR, and forget
    // the last strap sample so the arbiter can't prefer stale strap HR for the
    // freshness window after release.
    body.setHrExternalOnly(false);
    body.clearExternalHr();
    mActive = false;
    mOwnerPid = 0;

    // The link is free again: back to the e-bike if it is wanted.
    applyEbike();
}

void AccessoryManager::applyEbike()
{
    OS::MutexCS lock(mMutex);
    Ble::AccessoryCentral *central = Ble::AccessoryCentral::instance();
    Ble::AccessoryProfiles *profiles = Ble::AccessoryProfiles::instance();
    if (central == nullptr || profiles == nullptr) {
        return;
    }

    const WatchSettingsAccessories cfg =
            Settings::Accessories::GetInstance().getSettings();
    const RememberedAccessory *bike = cfg.findEbike();

    uint8_t addr[6];
    const bool wanted = cfg.ebike && bike != nullptr && parseAddr(bike->addr, addr);

    if (mEbikeActive) {
        if (wanted && bike->addr == mEbikeAddr) {
            // Already after this bike. A search that ended in FAILED (the
            // controller wedged, say) is started again, since this runs once
            // a minute with the watch face.
            if (central->isIdle()) {
                LOG_INFO("e-bike acquisition had stopped; restarting\n");
                central->requestAcquire();
            }
            return;
        }
        stopEbike();  // switched off, forgotten, or replaced by another bike
    }
    if (!wanted) {
        return;
    }

    // Wait for the link: applyEbike() runs again when the strap or the
    // settings scan lets go of it.
    if (mActive || mDiscovering) {
        LOG_INFO("e-bike waits for the accessory link\n");
        return;
    }
    if (!central->isIdle()) {
        LOG_WARNING("e-bike not started: accessory link busy\n");
        return;
    }

    profiles->active.select(profiles->ebike);
    central->clearAllowedDevices();
    central->addAllowedDevice(addr);
    // Search for as long as the switch is on: the bike may not be on yet.
    central->setPersistent(true);
    attachSampleCallback(*central);

    mEbikeAddr = bike->addr;
    mEbikeConnected = false;
    mEbikePercent = kEbikeNoReading;
    mEbikeActive = true;
    LOG_INFO("acquiring e-bike %s\n", mEbikeAddr.c_str());
    central->requestAcquire();
}

void AccessoryManager::stopEbike()
{
    LOG_INFO("releasing e-bike\n");
    // Cleared first so the status the release emits is not taken for the bike.
    mEbikeActive = false;
    mEbikeConnected = false;
    mEbikePercent = kEbikeNoReading;
    mEbikeAddr.clear();
    if (Ble::AccessoryCentral *central = Ble::AccessoryCentral::instance()) {
        central->release();
        central->setPersistent(false);
    }
}

bool AccessoryManager::startDiscovery(uint32_t kind,
        Ble::AccessoryCentral::ScanCallback *cb)
{
    OS::MutexCS lock(mMutex);
    Ble::AccessoryCentral *central = Ble::AccessoryCentral::instance();
    Ble::AccessoryProfiles *profiles = Ble::AccessoryProfiles::instance();
    if (central == nullptr || profiles == nullptr) {
        return false;
    }
    if (mActive) {
        LOG_WARNING("settings scan refused: a strap is in use\n");
        return false;
    }

    // The scan needs the radio and the profile: let the e-bike go meanwhile.
    if (mEbikeActive) {
        stopEbike();
    }
    if (mDiscovering) {
        central->stopDiscoveryScan();
    }

    profiles->active.select(kind == kKindEbike ? static_cast<Ble::IAccessoryProfile &>(profiles->ebike)
                                               : static_cast<Ble::IAccessoryProfile &>(profiles->hrs));
    mDiscoveryKind = kind;
    mDiscovering = central->startDiscoveryScan(cb);
    if (!mDiscovering) {
        applyEbike();
    }
    return mDiscovering;
}

void AccessoryManager::stopDiscovery()
{
    OS::MutexCS lock(mMutex);
    if (Ble::AccessoryCentral *central = Ble::AccessoryCentral::instance()) {
        central->stopDiscoveryScan();
    }
    if (mDiscovering) {
        mDiscovering = false;
        applyEbike();
    }
}

void AccessoryManager::onLinkStatus(Ble::AccessoryCentral::LinkStatus status)
{
    if (!mEbikeActive) {
        return;
    }
    // The last level stays until the switch goes off: a bike switched off and
    // on again still has about the battery it had.
    mEbikeConnected = (status == Ble::AccessoryCentral::LinkStatus::Connected);
}

int AccessoryManager::ebikePercent() const
{
    if (!mEbikeActive || !mEbikeConnected) {
        return FaceData::kNone;
    }
    return mEbikePercent;
}

void AccessoryManager::applyModeChange(uint8_t mode)
{
    OS::MutexCS lock(mMutex);
    if (!mActive) {
        return;  // nothing acquiring; the next prepare() picks up the new mode
    }
    if (mode == static_cast<uint8_t>(WatchSettingsAccessories::Mode::Off)) {
        // User turned external HR off mid-session: stop acquisition now rather
        // than letting the scan/link run until the owning app exits.
        LOG_INFO("external HR disabled mid-session; releasing\n");
        releaseActive();
    } else {
        // External & Wrist <-> External Only: re-apply the fallback policy live.
        Instance::SensorLayer::getInstance().getSensorBody().setHrExternalOnly(
                mode == static_cast<uint8_t>(
                        WatchSettingsAccessories::Mode::ExternalOnly));
    }
}

void AccessoryManager::onAppStopped(uint32_t pid)
{
    OS::MutexCS lock(mMutex);
    if (mActive && pid == mOwnerPid) {
        LOG_INFO("owner app stopped; releasing accessory\n");
        release(pid);
    }
}

void AccessoryManager::forwardStatusToOwner(uint8_t sdkState, const char *name)
{
    if (mOwnerPid == 0) {
        return;  // no app owns the link (e.g. settings-screen activity only)
    }
    App::Application *app = App::Manager::GetInstance().findByPID(mOwnerPid);
    if (app == nullptr) {
        return;  // owner app has gone
    }

    // Runs on the Backend thread (the BLE-thread status callback defers the
    // forward here through the event queue). The pool is Manager-owned and
    // outlives the app, so alloc/release are safe. The queue push goes through
    // the app's lifecycle-locked sendToService(), which returns false when the
    // app is not instantiated -- so a stale instance's service queue is never
    // touched, and the message we still own is released below either way.
    App::MessageManager &mm = app->getMessageManager();
    auto *msg = mm.allocateMessage<SDK::Message::Accessory::EventStatus>();
    if (msg == nullptr) {
        return;
    }
    msg->kind  = SDK::Accessory::Kind::HRM;  // v1: HRM only
    msg->state = sdkState;
    if (name != nullptr) {
        strncpy(msg->name, name, sizeof(msg->name) - 1);
    }
    app->sendToService(msg);
    mm.releaseMessage(msg);
}

void AccessoryManager::onAccessorySample(const Ble::AccessorySample &sample)
{
    if (sample.kind == Ble::AccessorySample::Kind::BatteryLevel) {
        if (mEbikeActive) {
            mEbikePercent = static_cast<int>(sample.value);
        }
        return;
    }

    // Route on kind. AccessorySample carries cycling payloads too, and
    // `value` is meaningless for those -- without this guard a power or cadence
    // sample would be submitted as a heart rate. Cycling kinds are not yet
    // wired to Sensor::Cycling, so they are deliberately dropped.
    if (sample.kind != Ble::AccessorySample::Kind::HeartRate) {
        return;
    }

    // Bridge the strap sample into the sensor layer; the HR source arbiter in
    // Sensor::Body arbitrates external vs optical and feeds BodySubSensorHeartRate.
    uint8_t bpm = sample.value > 255 ? 255
                                     : static_cast<uint8_t>(sample.value);
    Instance::SensorLayer::getInstance().getSensorBody()
            .submitExternalHr(bpm, sample.trust);
}

} /* namespace App */
