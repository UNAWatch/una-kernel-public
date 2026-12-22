/**
 ******************************************************************************
 * @file    FuelGauge.hpp
 * @brief   Fuel Gauge.
 ******************************************************************************
 *
 ******************************************************************************
 */

#ifndef __COMPONENT_FUEL_GAUGE_HPP
#define __COMPONENT_FUEL_GAUGE_HPP

#include <atomic>
#include <cstdint>
#include <cstdbool>

#include "MAX17262.hpp"

class FuelGauge {

public:

    /**
     * @brief   Get FuelGauge instance.
     * @retval  FuelGauge instance.
     */
    static FuelGauge& GetInstance()
    {
        static FuelGauge sInstance;
        return sInstance;
    }

    /**
     * @brief   Configure chip with I2C driver.
     * @param   pI2c: pointer to an I2C.
     * @param   devAddr: Target device address. 7 bit, not shifted.
     * @retval  Execution status. 'true' if success, 'false' otherwise.
     */
    bool config(Interface::II2c &i2c, uint8_t devAddr =
            Hardware::MAX17262::skI2cAddr)
    {
        return mMAX17262.config(&i2c, devAddr);
    }

    /**
     * @brief   Initialize FuelGauge component.
     *
     * @note    The MAX17262 is powered either by the battery (Vsens line) or,
     *          if there is no battery, then by the PMIC (Vbat line). In the
     *          second case, the PMIC sends short pulses to Vbat to detect the
     *          presence of a battery. So, it is important to initialize the
     *          MAX17262 exactly when it is powered up.
     *
     * @retval  Execution status. 'true' if success, 'false' otherwise.
     */
    bool init();

    /**
     * @brief   Get actual battery level.
     * @retval  Actual battery level (0 - 100%).
     */
    float getBatteryLevel();

    /**
     * @brief   Get raw battery level, unclamped (getBatteryLevel clamps to
     *          100%; this may read slightly higher in the saturation zone).
     * @retval  Battery level in %.
     */
    float getRawBatteryLevel();

    /**
     * @brief   Get actual battery voltage.
     * @retval  Actual battery voltage in volts.
     */
    float getBatteryVoltage();

    /**
     * @brief   Get averaged battery voltage (immune to short load-spike dips
     *          in the instantaneous reading).
     * @retval  Averaged battery voltage in volts.
     */
    float getAvgBatteryVoltage();

    /**
     * @brief   Get actual capacity of the battery.
     * @retval  Actual capacity in mAh.
     */
    float getCapacity();

    /**
     * @brief   Get theoretical capacity of the battery.
     * @retval  Theoretical capacity in mAh.
     */
    float getFullCapacity();

    /**
     * @brief   Get actual current which flows in (or out) the battery.
     * @retval  Actual current in mA. ( >0 - in, <0 - out )
     */
    float getCurrent();

    /**
     * @brief   Get average current which flows in (or out) the battery.
     * @retval  Average current in mA. ( >0 - in, <0 - out )
     */
    float getAvgCurrent();

    /**
     * @brief   Read from the specified register
     * @retval  Register value
     */
    uint16_t readReg(uint8_t addr);

    /**
     * @brief   Whether init() found the gauge in a POR state (battery was
     *          disconnected since last boot, so the m5 learning state was
     *          lost). Sticky for this firmware session: the live hardware
     *          flag is cleared at the end of init(), so callers that arrive
     *          later still get an honest answer.
     */
    bool wasPowerOnReset() const { return mWasPowerOnReset; }

    /**
     * @brief   Read a decoded telemetry snapshot in a single I2C burst.
     * @param   t: destination telemetry.
     * @retval  'true' on success, 'false' if the gauge is absent or the read
     *          failed.
     */
    bool getTelemetry(Hardware::MAX17262::Telemetry& t);

    /**
     * @brief   Tell the gauge whether a charger is attached.
     * @note    Off the charger the end-of-charge gate (FullSOCThr) is raised
     *          out of reach, so current noise near rest cannot qualify a
     *          false "full" and drag FullCapRep down to RepCap. The state is
     *          kept even before a successful init(); a failed write, or a
     *          failed init(), is retried by applyChargerState(). Never runs
     *          init() itself, so it is safe on the PMIC interrupt path. Power
     *          thread (the first init() runs from main before it starts).
     * @param   attached: 'true' when USB power is present.
     */
    void setChargerAttached(bool attached);

    /**
     * @brief   Re-run a failed init() (at most once per skInitRetryMs), then
     *          write a pending FullSOCThr switch: the value for the last valid
     *          cable sample, or the no-charger value before the first one or
     *          once that sample is older than skCableStaleMs. Call on every
     *          gauge poll; cheap when there is nothing to do.
     *          Power thread.
     */
    void applyChargerState();

    /**
     * @brief   Detect a gauge reset during the session from a telemetry
     *          Status value, and schedule a re-init. Power thread.
     * @param   status: Status register (Telemetry::status).
     * @retval  'true' if the gauge reset since init(); the snapshot comes from
     *          an unconfigured gauge and should be skipped.
     */
    bool checkGaugeReset(uint16_t status);

protected:

    /**
     * @brief   Constructor.
     */
    FuelGauge() = default;

    /**
     * @brief   Destructor.
     */
    virtual ~FuelGauge() = default;

private:

    // Write a pending FullSOCThr switch, then retry a pending HibCFG
    // restore. Requires mInited.
    void writeChargerThreshold();

    // Mark the cable state unknown (and the FullSOCThr write pending) when no
    // valid sample has arrived for skCableStaleMs.
    void expireStaleCableSample();

    // Hardware components
    Hardware::MAX17262 mMAX17262;

    // Driver found on I2C bus. Also re-probed by getTelemetry(), which runs
    // on the Power and BatteryLogger threads, hence atomic.
    std::atomic<bool> mIsPresent {false};

    bool mInited = false;

    // Set by init() when it finds the gauge in POR state, at boot or on a
    // re-init after a mid-session reset. Stays sticky after the live flag is
    // cleared. Atomic: init() can run on the Power thread while
    // BatteryLogger reads it through wasPowerOnReset().
    std::atomic<bool> mWasPowerOnReset {false};

    // FullSOCThr switching (see setChargerAttached()). Pending from the
    // start: the register may hold either value after a reboot. Until a valid
    // cable sample has set mChargerKnown, the no-charger value is written.
    bool mChargerAttached = false;
    bool mChargerKnown = false;
    bool mThrPending = true;

    // A failed init() is retried from applyChargerState(), no more often than
    // this: a model load can block the Power thread for over a second.
    static constexpr uint32_t skInitRetryMs = 60000;
    uint32_t mLastInitTryMs = 0;

    // Time of the last valid cable sample, changed or not. With VBUS reads
    // failing for this long (the gauge poll resamples every 5 s), the cable
    // state is unknown again and the no-charger value is written, so a cable
    // pulled meanwhile cannot leave 95% in place off the charger.
    static constexpr uint32_t skCableStaleMs = 30000;
    uint32_t mLastCableSampleMs = 0;

    // A model load was started and did not complete. The retry reloads even
    // if checkProfile() matches: the config registers are written before the
    // Refresh, so a half-applied load can match while the learned state from
    // the old config was never reset.
    bool mModelLoadPending = false;

    // The last init() could not clear Status.POR, so a POR seen by
    // checkGaugeReset() may be that stale flag rather than a new reset.
    bool mPorClearFailed = false;

};

#endif /* __COMPONENT_FUEL_GAUGE_HPP */
