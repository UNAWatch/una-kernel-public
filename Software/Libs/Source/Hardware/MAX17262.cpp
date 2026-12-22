/**
 ******************************************************************************
 * @file    MAX17262.cpp
 * @brief   1-Cell Fuel Gauge.
 ******************************************************************************
 *
 ******************************************************************************
 */

#include "MAX17262.hpp"

#define LOG_MODULE_PRX      "MAX17262"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "Logger.h"

#include <cassert>
#include "System.hpp"

namespace Hardware
{

MAX17262::MAX17262(Interface::II2c *pI2c, uint8_t devAddr)
{
    config(pI2c, devAddr);
}

bool MAX17262::config(Interface::II2c *pI2c, uint8_t devAddr)
{
    assert(pI2c != nullptr);

    mpI2c = pI2c;
    mAddr = devAddr;

    mIsConfigured = true;

    return true;
}

bool MAX17262::isReady()
{
    if (!mIsConfigured) {
        LOG_ERROR("not configured\n");
        assert(false);
    }

    return mpI2c->isDeviceReady(mAddr);
}

bool MAX17262::readReg(uint8_t reg, uint16_t &v)
{
    assert(mIsConfigured == true);

    uint32_t retries = skI2cRetries;

    while (true) {
        if (mpI2c->readMem(mAddr, (uint8_t)reg, sizeof(reg), (uint8_t*)&v, sizeof(v))) {
            return true;
        }

        if (--retries == 0) {
            LOG_ERROR("Failed to read reg 0x%02X\n", reg);
            return false;
        }

        LOG_WARNING("Retry\n");
    }
}

bool MAX17262::writeReg(uint8_t reg, uint16_t v)
{
    assert(mIsConfigured == true);

    uint32_t retries = skI2cRetries;

    while (true) {
        if (mpI2c->writeMem(mAddr, (uint8_t)reg, sizeof(reg), (uint8_t*)&v, sizeof(v))) {
            return true;
        }

        if (--retries == 0) {
            LOG_ERROR("Failed to write reg(s) 0x%02X\n", reg);
            return false;
        }

        LOG_WARNING("Retry\n");
    }
}

bool MAX17262::readBlock(uint8_t startReg, uint8_t* buf, uint8_t regCount)
{
    assert(mIsConfigured == true);

    uint32_t       retries = skI2cRetries;
    const uint16_t size    = static_cast<uint16_t>(regCount) * 2;

    while (true) {
        if (mpI2c->readMem(mAddr, startReg, sizeof(startReg), buf, size)) {
            return true;
        }

        if (--retries == 0) {
            LOG_ERROR("Failed to read block at 0x%02X\n", startReg);
            return false;
        }

        LOG_WARNING("Retry\n");
    }
}

bool MAX17262::readTelemetry(Telemetry& t)
{
    uint8_t buf[skTelemetryBlockBytes];
    if (!readBlock(0x00, buf, skTelemetryBlockRegs)) {
        return false;
    }

    auto raw = [&buf](uint8_t reg) -> uint16_t {
        return static_cast<uint16_t>(buf[reg * 2] | (buf[reg * 2 + 1] << 8));
    };
    auto sraw = [&raw](uint8_t reg) -> int16_t {
        return static_cast<int16_t>(raw(reg));
    };

    t.status     = raw(0x00);
    t.repSoc     = raw(0x06)  * kSocScaler;
    t.temp       = sraw(0x08) * kTempScaler;
    t.vCell      = raw(0x09)  * kVoltageScaler;
    t.current    = sraw(0x0A) * kCurrentScaler;
    t.avgCurrent = sraw(0x0B) * kCurrentScaler;
    t.qResidual  = raw(0x0C)  * kCapScaler;
    t.fullCapRep = raw(0x10)  * kCapScaler;
    t.cycles     = raw(0x17);
    t.avgVCell   = raw(0x19)  * kVoltageScaler;
    t.fullCapNom = raw(0x23)  * kCapScaler;
    t.rComp0     = raw(0x38);
    t.tempCo     = raw(0x39);
    t.fStat      = raw(0x3D);
    t.dQAcc      = raw(0x45);
    t.dPAcc      = raw(0x46);
    t.qh         = sraw(0x4D) * kCapScaler;

    return true;
}

bool MAX17262::isPowerOnReset()
{
    bool por = false;
    (void)readPowerOnReset(por);
    return por;
}

bool MAX17262::readPowerOnReset(bool& por)
{
    uint16_t reg = 0;
    if (!readReg(0x00, reg)) {
        return false;
    }

    por = (reg & 0x02) != 0;
    return true;
}

bool MAX17262::clearPowerOnFlag()
{
    // Read Status, clear only the POR bit (D1) and write it back,
    // preserving the other flags, then verify POR is cleared.
    uint16_t reg = 0;
    if (!readReg(0x00, reg)) {
        return false;
    }

    reg &= 0xFFFD;

    if (!writeReg(0x00, reg)) {
        return false;
    }

    if (!readReg(0x00, reg)) {
        return false;
    }

    return (reg & 0x0002) == 0;
}

bool MAX17262::loadModel(const Config& cfg)
{
    // Wait for FStat.DNR (Data Not Ready) to clear. This bit is set at
    // cell insertion and clears once the gauge has updated its output
    // registers (~710 ms from power-up).
    uint32_t startTick = getTick();
    while (true) {
        if ((getTick() - startTick) >= 750) {
            return false;
        }

        uint16_t reg;
        if (!readReg(0x3D, reg)) {
            return false;
        }

        if ((reg & 0x01) == 0) {
            break;
        }

        delay(10);
    }

    // Store original HibCFG so we can restore it after the model load. Kept
    // across a failed attempt: by then HibCFG reads 0x0000 (written below to
    // leave hibernate), and a retry must not take that as the original.
    if (!mHibCfgSaved) {
        if (!readReg(0xBA, mHibCfgOrig)) {
            return false;
        }
        // 0x0000 here means an older firmware's load failed after leaving
        // hibernate. Restoring that would keep hibernate off for good; use
        // the power-on default instead.
        if (mHibCfgOrig == 0x0000) {
            mHibCfgOrig = kHibCfgDefault;
        }
        mHibCfgSaved = true;
    }

    // From here on, a failed load puts hibernate back (best effort) so the
    // gauge does not sit at its higher active current until the next try.
    // SOCHold is the "load incomplete" marker: it is set to its power-on
    // default, which never matches our profile, before anything else, and
    // gets cfg.socHold only once the learned-state reset has succeeded. A
    // reboot before that sees a mismatch and reloads, instead of keeping the
    // old learned state. fail() writes the marker again in case it was
    // already replaced.
    auto fail = [this]() {
        writeReg(0xD3, kSocHoldDefault);
        writeReg(0xBA, mHibCfgOrig);
        return false;
    };

    // Exit hibernate. Results are not checked: a failed write here shows up
    // as a failed profile write or Refresh timeout below.
    writeReg(0x60, 0x90); // Exit Hibernate Mode step 1
    writeReg(0xBA, 0x00); // Exit Hibernate Mode step 2
    writeReg(0x60, 0x00); // Exit Hibernate Mode step 3

    const MAX17262::ProfileItem profile[] = {
            {0xD3, kSocHoldDefault},    // marker first; cfg.socHold after the reset
            {0x18, encodeDesignCap(cfg.designCapMah)},
            {0x1E, encodeTermCurrent(cfg.termCurrentMa)},
            {0x3A, encodeVEmpty(cfg.emptyVoltageMv, cfg.recoveryVoltageMv)},
            {0x13, encodeFullSocThr(cfg.fullSocThrPct)},
            {0xDB, static_cast<uint16_t>(encodeModelCfg(cfg.highVoltageBattery) | kModelCFG_RefreshRequest)}
    };

    if (!writeProfile(profile, sizeof(profile) / sizeof(profile[0]))) {
        return fail();
    }

    // Poll ModelCFG.Refresh - the gauge self-clears it once the model
    // is loaded. 500 ms was seen to time out on a watch (the retry then
    // succeeded), so allow a full second.
    startTick = getTick();
    while (true) {
        if ((getTick() - startTick) >= 1000) {
            return fail();
        }

        uint16_t reg;
        if (!readReg(0xDB, reg)) {
            return fail();
        }

        if ((reg & 0x8000) == 0) {
            break;
        }

        delay(10);
    }

    // Wipe stale learned state. loadModel runs only on a profile mismatch, so
    // the old learning belongs to the previous config; relearn from scratch.
    // A reset that did not complete fails the load, so the retry reloads
    // instead of keeping the old learned capacity.
    if (!resetLearnedState(encodeDesignCap(cfg.designCapMah))) {
        return fail();
    }

    // Load complete: replace the marker with the real SOCHold.
    if (!writeReg(0xD3, cfg.socHold)) {
        return fail();
    }

    // Restore the original HibCFG value. The model is applied at this point,
    // so a failed restore or a missing battery is logged, not reported as a
    // failed load: the caller would otherwise redo the whole load every retry.
    // A failed restore stays pending for restoreHibCfg().
    if (!restoreHibCfg()) {
        LOG_WARNING("HibCFG restore failed, retried on the next poll\n");
    }

    if (!isBattDetected()) {
        LOG_WARNING("No battery detected after model load\n");
    }

    return true;
}

bool MAX17262::restoreHibCfg()
{
    if (!mHibCfgSaved) {
        return true;
    }
    if (!writeReg(0xBA, mHibCfgOrig)) {
        return false;
    }
    mHibCfgSaved = false;
    return true;
}

MAX17262::HibCfgRepair MAX17262::repairHibCfg()
{
    // A pending restore has the saved value: restoreHibCfg() handles it.
    if (mHibCfgSaved) {
        return HibCfgRepair::NOT_NEEDED;
    }
    uint16_t hibCfg = 0;
    if (!readReg(0xBA, hibCfg) || (hibCfg != 0x0000)) {
        return HibCfgRepair::NOT_NEEDED;
    }
    // Through the pending restore, so a failed write is retried.
    mHibCfgOrig  = kHibCfgDefault;
    mHibCfgSaved = true;
    return restoreHibCfg() ? HibCfgRepair::WRITTEN : HibCfgRepair::PENDING;
}

bool MAX17262::resetLearnedState(uint16_t designCapRaw)
{
    // Reset the capacity-learning accumulators to design defaults. The model
    // Refresh reloads the OCV curve but keeps FullCap/dQAcc/dPAcc/Cycles, so
    // they must be cleared explicitly. dPAcc is the fixed value Maxim pairs
    // with dQAcc = DesignCap/2; FullCapNom is derived from these, so retry
    // until it reads back as DesignCap. (UG6595 section 2.3.5.)
    bool ok = writeReg(0x10, designCapRaw);   // FullCapRep

    uint32_t retries = skI2cRetries;
    while (true) {
        bool accOk = writeReg(0x45, static_cast<uint16_t>(designCapRaw / 2)); // dQAcc
        accOk = writeReg(0x46, kDPAccReset) && accOk;                         // dPAcc
        delay(10);
        writeReg(0x23, designCapRaw);                            // FullCapNom

        // Retry until both accumulator writes succeeded and FullCapNom reads
        // back as DesignCap.
        uint16_t fcn = 0;
        if (accOk && readReg(0x23, fcn) && fcn == designCapRaw) {
            break;
        }
        if (--retries == 0) {
            LOG_WARNING("FullCapNom reset not verified\n");
            ok = false;
            break;
        }
    }

    ok &= writeReg(0x17, 0x0000);          // Cycles
    ok &= writeReg(0x38, kRComp0Default);  // RComp0  (learned resistance)
    ok &= writeReg(0x39, kTempCoDefault);  // TempCo  (its temperature coefficient)

    if (ok) {
        LOG_INFO("Learned state reset to design defaults\n");
    } else {
        LOG_WARNING("Learned state reset incomplete\n");
    }
    return ok;
}

bool MAX17262::setDesignCap(uint16_t mah)
{
    return writeReg(0x18, encodeDesignCap(mah));
}

bool MAX17262::setFullSocThr(uint16_t percent)
{
    return writeReg(0x13, encodeFullSocThr(percent));
}

bool MAX17262::isBattDetected()
{
    uint16_t reg = 0;
    if (!readReg(0x00, reg)) {
        return false;
    }

    return (reg & 0x0008) == 0;
}

float MAX17262::getSoc()
{
    uint16_t reg = 0;
    if (!readReg(0x06, reg)) {
        return 0;
    }
    return static_cast<float>(reg) * kSocScaler;
}

float MAX17262::getCapacity()
{
    uint16_t reg = 0;
    if (!readReg(0x05, reg)) {
        return 0;
    }
    return static_cast<float>(reg) * kCapScaler;
}

float MAX17262::getFullCapacity()
{
    uint16_t reg = 0;
    if (!readReg(0x10, reg)) {
        return 0;
    }
    return static_cast<float>(reg) * kCapScaler;
}

float MAX17262::getVoltage()
{
    uint16_t reg = 0;
    if (!readReg(0x09, reg)) {
        return 0;
    }
    return static_cast<float>(reg) * kVoltageScaler;
}

float MAX17262::getAvgVoltage()
{
    uint16_t reg = 0;
    if (!readReg(0x19, reg)) {
        return 0;
    }
    return static_cast<float>(reg) * kVoltageScaler;
}

float MAX17262::getCurrent()
{
    uint16_t reg = 0;
    if (!readReg(0x0A, reg)) {
        return 0;
    }
    return static_cast<float>(static_cast<int16_t>(reg)) * kCurrentScaler;
}

float MAX17262::getAvgCurrent()
{
    uint16_t reg = 0;
    if (!readReg(0x0B, reg)) {
        return 0;
    }
    return static_cast<float>(static_cast<int16_t>(reg)) * kCurrentScaler;
}

MAX17262::ProfileStatus MAX17262::checkProfile(const Config& cfg)
{
    const MAX17262::ProfileItem profile[] = {
            {0x18, encodeDesignCap(cfg.designCapMah)},
            {0x1E, encodeTermCurrent(cfg.termCurrentMa)},
            {0x3A, encodeVEmpty(cfg.emptyVoltageMv, cfg.recoveryVoltageMv)},
            {0xD3, cfg.socHold},
            {0xDB, encodeModelCfg(cfg.highVoltageBattery)}
    };

    const ProfileStatus status = checkProfile(profile, sizeof(profile) / sizeof(profile[0]));
    if (status != ProfileStatus::MATCHES) {
        return status;
    }

    // FullSOCThr is switched with the charger at run time, so a boot can find
    // either value in it; both belong to this profile.
    uint16_t thr = 0;
    if (!readReg(0x13, thr)) {
        return ProfileStatus::UNKNOWN;
    }
    if ((thr == encodeFullSocThr(cfg.fullSocThrPct)) ||
        ((cfg.fullSocThrIdlePct != 0) && (thr == encodeFullSocThr(cfg.fullSocThrIdlePct)))) {
        return ProfileStatus::MATCHES;
    }
    LOG_DEBUG("reg 0x13 has 0x%04X, not a FullSOCThr of this profile\n", thr);
    return ProfileStatus::NO_MATCHES;
}

uint32_t MAX17262::getTick()
{
    return Driver::System::GetTimeMs();
}

void MAX17262::delay(uint32_t ms)
{
    Driver::System::Delay(ms);
}

MAX17262::ProfileStatus MAX17262::checkProfile(const ProfileItem* profile, uint8_t size)
{
    for (uint8_t idx = 0; idx < size; ++idx) {
        uint16_t value;
        if (!readReg(profile[idx].reg, value)) {
            return ProfileStatus::UNKNOWN;
        }

        if (profile[idx].value != value) {
            LOG_DEBUG("reg 0x%02X should have value 0x%04X but it has 0x%04X\n", profile[idx].reg,
                                                                                 profile[idx].value,
                                                                                 value);
            return ProfileStatus::NO_MATCHES;
        }
    }

    return ProfileStatus::MATCHES;
}

bool MAX17262::writeProfile(const ProfileItem* profile, uint8_t size)
{
    for (uint8_t idx = 0; idx < size; ++idx) {
        if (!writeReg(profile[idx].reg, profile[idx].value)) {
            return false;
        }
    }

    return true;
}

} /* namespace Hardware */
