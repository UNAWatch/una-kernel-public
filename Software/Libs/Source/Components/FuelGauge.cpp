/**
 ******************************************************************************
 * @file    FuelGauge.hpp
 * @brief   Fuel Gauge.
 ******************************************************************************
 *
 ******************************************************************************
 */

#include "FuelGauge.hpp"

#define LOG_MODULE_PRX      "FuelGauge"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "Logger.h"

#include "main.h"
#include "Gpio.hpp"
#include "I2c.hpp"
#include "OS.hpp"

// Configuration defined in main.h
//
// The battery-hardware fallbacks below match the MAX17262 power-on defaults
// (datasheet), so a build with no main.h override encodes those registers
// back to the chip's reset values. SOCHold is set to a non-default value
// unconditionally, so checkProfile() on a fresh gauge reports a mismatch and
// the model is reloaded once to apply it. (FullSOCThr no longer helps there:
// 95% is the power-on default, and checkProfile() accepts 95% or 127%.)

#if !defined (BATTERY_CAPACITY)
#define BATTERY_CAPACITY            (1500)   // DesignCap default 0x0BB8 (3000 * 0.5 mAh)
#endif

#if !defined (BATTERY_TERM_CURRENT)
#define BATTERY_TERM_CURRENT        (250)    // IChgTerm default 0x0640 (1600 * 0.15625 mA)
#endif

#if !defined (BATTERY_EMPTY_VOLTAGE)
#define BATTERY_EMPTY_VOLTAGE       (3300)   // VEmpty.VE default from 0xA561
#endif

#if !defined (BATTERY_RECOVERY_VOLTAGE)
#define BATTERY_RECOVERY_VOLTAGE    (3880)   // VEmpty.VR default from 0xA561
#endif

#if !defined (POWER_BAT_VOLTAGE_MAX)
#define POWER_BAT_VOLTAGE_MAX       (4400)   // ModelCFG.VChg default 1 -> >4.25 V cell
#endif

// Design battery capacity, mAh.
static const uint16_t skBatteryCapacity = BATTERY_CAPACITY;

// EZ-algorithm tuning.
static const uint16_t skTermCurrent      = BATTERY_TERM_CURRENT;       // mA
static const uint16_t skEmptyVoltage     = BATTERY_EMPTY_VOLTAGE;      // mV
static const uint16_t skRecoveryVoltage  = BATTERY_RECOVERY_VOLTAGE;   // mV

// Algorithm-tuning registers (not battery-hardware specific).
// FullSOCThr (0x13), %: 95 = power-on default. The EZ Performance value of
// 80% (UG6597 p.29) let the gauge declare end-of-charge while unplugged:
// with IChgTerm at 14 mA, +/-1 mA of current noise near rest passed the
// termination check whenever RepSOC was above 80%, snapping RepSOC back to
// ~100% and shrinking FullCapRep. 95% keeps that window to the top of charge.
static const uint16_t skFullSocThr       = 95;
// FullSOCThr while no charger is attached: above any VFSOC the gauge reports
// (up to ~107% right after a full charge), so an end of charge can only be
// qualified on the charger. See setChargerAttached().
// Keep it at 127% or below. UG6597 gives the register a 0..256% range, but
// with the gauge in hibernate 255% (0xFF05) did not block the end of charge:
// FQ set 30 times in 3 h off the cable at 85-91% VFSOC. With 127% (0x7F05) it
// did not set in 45 h at 46-107% VFSOC. The gauge seems to compare the register
// as signed (0xFF05 = about -1%); that is a guess from these runs.
static const uint16_t skFullSocThrIdle   = 127;
static_assert((skFullSocThrIdle >= 110) && (skFullSocThrIdle <= 127),
        "must be above the VFSOC after a full charge, and 255% does not block FQ");
// SOCHold (0xD3): 99%HoldEn on, Empty Hold off (0x1000). Empty Hold (default
// 0x1002) would pin RepSOC at 1% down to VEmpty, removing the power-off margin.
static const uint16_t skSocHold          = 0x1000;
// MAX17262::loadModel() marks an unfinished load with the SOCHold power-on
// default; a profile using that same value would hide the marker.
static_assert(skSocHold != Hardware::MAX17262::kSocHoldDefault,
        "SOCHold must differ from its power-on default (load marker)");

// ModelCFG.VChg: true for >4.25 V cells (high-voltage chemistry).
static constexpr bool  skHighVoltageBattery = (POWER_BAT_VOLTAGE_MAX > 4250);

bool FuelGauge::init()
{
    if (mInited) {
        return true;
    }

    mLastInitTryMs = OS::GetTimeMs();

    // Decide on the local result: getTelemetry() on another thread may store
    // its own probe result in between.
    const bool present = mMAX17262.isReady();
    mIsPresent = present;
    if (!present) {
        LOG_ERROR("MAX17262 not found\n");
        return false;
    }

    // init() can run again (applyChargerState() retries a failed one), so the
    // POR flag is only ever set here, never cleared, and a failed Status read
    // stops init() instead of reading as "no POR": clearPowerOnFlag() below
    // would otherwise erase a POR that was never recorded.
    bool por = false;
    if (!mMAX17262.readPowerOnReset(por)) {
        LOG_ERROR("failed to read Status\n");
        return false;
    }
    if (por && !mWasPowerOnReset) {
        mWasPowerOnReset = true;
        LOG_WARNING("Battery removal detected\n");
    }

    const Hardware::MAX17262::Config cfg = {
        skBatteryCapacity,      // designCapMah
        skTermCurrent,          // termCurrentMa
        skEmptyVoltage,         // emptyVoltageMv
        skRecoveryVoltage,      // recoveryVoltageMv
        skFullSocThr,           // fullSocThrPct
        skFullSocThrIdle,       // fullSocThrIdlePct
        skSocHold,              // socHold
        skHighVoltageBattery,   // highVoltageBattery
    };

    const Hardware::MAX17262::ProfileStatus status = mMAX17262.checkProfile(cfg);
    if (status == Hardware::MAX17262::ProfileStatus::UNKNOWN) {
        LOG_ERROR("failed to read the profile\n");
        return false;
    }

    if ((status != Hardware::MAX17262::ProfileStatus::MATCHES) || mModelLoadPending) {
        LOG_WARNING("%s - loading model\n",
                    mModelLoadPending ? "Previous load incomplete" : "Profile mismatch");
        mModelLoadPending = true;
        if (!mMAX17262.loadModel(cfg)) {
            LOG_ERROR("Failed to load MAX17262 model\n");
            return false;
        }
        mModelLoadPending = false;

        // Once per load: the registers set outside the model Refresh.
        uint16_t socHold = 0;
        uint16_t fullSocThr = 0;
        const bool readOk = mMAX17262.readReg(0xD3, socHold) &&
                            mMAX17262.readReg(0x13, fullSocThr);
        LOG_INFO("Model loaded: SOCHold 0x%04X, FullSOCThr 0x%04X%s\n",
                socHold, fullSocThr, readOk ? "" : " (read failed)");
    } else {
        const Hardware::MAX17262::HibCfgRepair hib = mMAX17262.repairHibCfg();
        if (hib != Hardware::MAX17262::HibCfgRepair::NOT_NEEDED) {
            LOG_WARNING("HibCFG read 0x0000: power-on default %s\n",
                    (hib == Hardware::MAX17262::HibCfgRepair::WRITTEN) ?
                    "written" : "pending, retried on the next poll");
        }
    }

    // Clear POR unconditionally on a successful init - whether we just
    // loaded the model or the profile already matched, the gauge is in
    // the right state and the power-cycle flag has been handled. A failed
    // clear makes checkGaugeReset() report a reset on the next poll and
    // re-run init() once a minute; log it so the cause shows.
    mPorClearFailed = !mMAX17262.clearPowerOnFlag();
    if (mPorClearFailed) {
        LOG_WARNING("failed to clear Status.POR\n");
    }

    // FullSOCThr may hold either value after a reboot: the next
    // writeChargerThreshold() (from setChargerAttached() or
    // applyChargerState()) writes the value for the cable.
    mThrPending = true;

    mInited = true;
    LOG_INFO("Initialized\n");
    return true;
}

void FuelGauge::setChargerAttached(bool attached)
{
    // Keep the cable state even while init() has not succeeded, so the right
    // threshold is written once it does.
    mLastCableSampleMs = OS::GetTimeMs();
    if (!mChargerKnown || (attached != mChargerAttached)) {
        mChargerAttached = attached;
        mChargerKnown = true;
        mThrPending = true;
    }
    // Never the init() retry here: this also runs from Power::pmicHandler(),
    // where a model load (DNR and Refresh waits, up to about 2 s) would delay
    // the USB and charging events. While the gauge is not initialized, the
    // next fuelGaugeHandler() poll retries init() and writes the value for
    // the cable through applyChargerState().
    if (mInited) {
        writeChargerThreshold();
    }
}

void FuelGauge::expireStaleCableSample()
{
    // No valid cable sample for skCableStaleMs: stop trusting the last one.
    // The next valid sample makes the state known again.
    if (mChargerKnown && ((OS::GetTimeMs() - mLastCableSampleMs) >= skCableStaleMs)) {
        mChargerKnown = false;
        mThrPending = true;
        LOG_WARNING("No valid cable sample for %u s, assuming no charger\n",
                (unsigned)(skCableStaleMs / 1000));
    }
}

void FuelGauge::applyChargerState()
{
    expireStaleCableSample();

    if (!mInited) {
        // init() failed at boot, or checkGaugeReset() saw the gauge reset.
        // FullSOCThr then holds whatever the last session left, or the 95%
        // power-on default after a reset. Retry init(), rate-limited, whether
        // or not the cable state is known yet.
        const bool retryDue = (OS::GetTimeMs() - mLastInitTryMs) >= skInitRetryMs;
        const bool inited = retryDue && init();
        // A model load in init() can block for about 2 s: check the cable
        // sample again before either threshold write below.
        expireStaleCableSample();
        if (!inited) {
            // Until init() succeeds, write the value for the cable on every
            // poll, best effort. Off the cable (or not known yet) that is
            // 127%, so a 95% cannot allow the false "full" in the meantime: a
            // stored value, the power-on default after a reset, or the profile
            // value a failed reload just wrote. On the cable it is 95%, so a
            // 127% left from an off-cable session does not block the end of
            // charge. mThrPending is left alone: a successful init() sets it,
            // and the code below then writes the value for the cable.
            if (mIsPresent) {
                const bool attached = mChargerKnown && mChargerAttached;
                (void)mMAX17262.setFullSocThr(attached ? skFullSocThr : skFullSocThrIdle);
                // A pending HibCFG restore (a load whose restore failed, say
                // a reload after a gauge reset) is retried here too, not only
                // once init() succeeds. After the threshold, which matters
                // more, so nothing sits between the cable check and its use.
                mMAX17262.restoreHibCfg();
            }
            return;
        }
    }
    writeChargerThreshold();
}

void FuelGauge::writeChargerThreshold()
{
    if (mThrPending) {
        // No valid cable sample yet, or none for skCableStaleMs: assume no
        // charger. 127% at worst delays a full-charge qualification on the
        // cable until the next valid sample (setChargerAttached() then marks
        // the write pending again); 95% off the cable would allow the false
        // "full" this switch exists to stop.
        const bool attached = mChargerKnown && mChargerAttached;
        const uint16_t thr = attached ? skFullSocThr : skFullSocThrIdle;
        if (mMAX17262.setFullSocThr(thr)) {
            mThrPending = false;
            LOG_DEBUG("FullSOCThr %u%% (%s)\n", thr,
                    attached ? "charger" : (mChargerKnown ? "no charger" : "cable unknown"));
        }
    }

    // A pending HibCFG restore (a load whose restore failed, or a 0x0000
    // repair) is retried here; otherwise hibernate would stay off for the
    // session. After the threshold, so nothing sits between the cable check
    // and its use.
    mMAX17262.restoreHibCfg();
}

float FuelGauge::getBatteryLevel()
{
    if (mIsPresent == false) {
        return 0;
    }

    float batteryLevel = mMAX17262.getSoc();
    if (batteryLevel > 100) {
        batteryLevel = 100;
    }

    return batteryLevel;
}

float FuelGauge::getRawBatteryLevel()
{
    if (mIsPresent == false) {
        return 0;
    }

    return mMAX17262.getSoc();
}

float FuelGauge::getBatteryVoltage()
{
    if (mIsPresent == false) {
        return 0;
    }

    return mMAX17262.getVoltage();
}

float FuelGauge::getAvgBatteryVoltage()
{
    if (mIsPresent == false) {
        return 0;
    }

    return mMAX17262.getAvgVoltage();
}

float FuelGauge::getCapacity()
{
    if (mIsPresent == false) {
        return 0;
    }

    return mMAX17262.getCapacity();
}

float FuelGauge::getFullCapacity()
{
    if (mIsPresent == false) {
        return 0;
    }

    return mMAX17262.getFullCapacity();
}

float FuelGauge::getCurrent()
{
    if (mIsPresent == false) {
        return 0;
    }

    return mMAX17262.getCurrent();
}

float FuelGauge::getAvgCurrent()
{
    if (mIsPresent == false) {
        return 0;
    }

    return mMAX17262.getAvgCurrent();
}

uint16_t FuelGauge::readReg(uint8_t addr)
{
    uint16_t value;
    mMAX17262.readReg(addr, value);

    return value;
}


bool FuelGauge::checkGaugeReset(uint16_t status)
{
    // Status.POR set after a successful init() means the gauge reset during
    // the session (its supply dipped while the MCU stayed up) and lost the
    // model and FullSOCThr. Mark it uninitialized: applyChargerState() then
    // re-runs init(), which records the POR, reloads the model and writes
    // FullSOCThr again. A new reset is retried on the next poll, even within
    // skInitRetryMs of the last init(); only failed retries wait for the
    // rate limit. If the last init() could not clear POR, the flag is stale,
    // not a new reset, so keep the rate limit: otherwise init() would rerun
    // on every poll.
    //
    // Snapshots are skipped only on the poll that detects the reset. While a
    // re-init keeps failing they are published again, as after a failed boot
    // init(): an unconfigured gauge still reports VCell for the low-battery
    // floor, and skipping them would hold off the battery level and the
    // low-battery power-off for as long as the gauge cannot be set up.
    if (!mInited || ((status & 0x0002) == 0)) {
        return false;
    }
    mInited = false;
    if (!mPorClearFailed) {
        // Unsigned arithmetic: makes (now - mLastInitTryMs) == skInitRetryMs.
        mLastInitTryMs = OS::GetTimeMs() - skInitRetryMs;
    }
    LOG_WARNING("Gauge reset during the session, re-initializing\n");
    return true;
}

bool FuelGauge::getTelemetry(Hardware::MAX17262::Telemetry& t)
{
    if (mIsPresent == false) {
        // A failed probe (at boot, or in a rate-limited init() retry) must not
        // hold telemetry off until the next retry: probe again, which is only
        // an address ACK, so readings resume on the first poll after the bus
        // recovers. Decide on the local result: another thread may store its
        // own probe result in between.
        const bool present = mMAX17262.isReady();
        mIsPresent = present;
        if (!present) {
            return false;
        }
    }

    return mMAX17262.readTelemetry(t);
}
