/**
 ******************************************************************************
 * @file    Spo2Scheduler.hpp
 * @brief   Decides when the optical sensor takes an SpO2 spot measurement.
 *
 * The sensor runs one register profile at a time, so heart rate stops while
 * SpO2 is measured. A measurement therefore runs only while the watch is worn
 * and seen to be still, ends as soon as it has enough readings, and is
 * rationed. Attempts that time out wait twice as long each time.
 *
 * No hardware access and no clock of its own, so it can be tested on a PC.
 * Not thread safe: the owner serialises the calls.
 ******************************************************************************
 */

#ifndef SPO2_SCHEDULER_HPP
#define SPO2_SCHEDULER_HPP

#include <cstdint>

namespace Sensor
{

class Spo2Scheduler
{
public:
    static constexpr uint32_t kIntervalMs       = 10u * 60u * 1000u; ///< After a result
    static constexpr uint32_t kRetryMs          = 2u * 60u * 1000u;  ///< After a failure
    static constexpr uint32_t kMaxRetryMs       = 60u * 60u * 1000u; ///< Limit of the backoff
    static constexpr float    kMinSaturation    = 70.0f;
    static constexpr float    kMaxSaturation    = 100.0f;
    static constexpr uint32_t kTimeoutMs        = 40u * 1000u;
    static constexpr uint32_t kStillMs          = 10u * 1000u;       ///< Quiet time before a start
    static constexpr uint32_t kUntouchedGraceMs = 5u * 1000u;        ///< Covers the profile switch
    static constexpr uint32_t kAccelMaxGapMs    = 5u * 1000u;        ///< Batches come every second
    static constexpr uint8_t  kReadings         = 5;                 ///< The last one is reported

    /**
     * @brief   Advance the schedule. Call about once a second.
     * @param   wanted   An app is subscribed to SpO2 and no activity is running
     * @param   touched  The sensor reports skin contact
     * @param   hasHr    A recent heart rate is available for the algorithm
     * @return  true while the sensor should run its SpO2 profile
     */
    bool update(uint32_t now, bool wanted, bool touched, bool hasHr)
    {
        if (touched) {
            mTouchedAt = now;
        }

        if (mMeasuring) {
            if (!wanted || isContactLost(now, touched) || !isAccelFresh(now)) {
                finish(now, kRetryMs);
            } else if ((now - mStartedAt) >= kTimeoutMs) {
                // No lock: likely to fail again, so back off
                finish(now, mBackoffMs);
                mBackoffMs = (mBackoffMs >= kMaxRetryMs / 2) ? kMaxRetryMs : mBackoffMs * 2;
            }
        } else if (wanted && touched && hasHr && isStill(now) && isDue(now)) {
            mMeasuring = true;
            mStartedAt = now;
            mCount     = 0;
        }

        return mMeasuring;
    }

    /// Off the wrist for longer than a profile switch can explain
    bool isContactLost(uint32_t now, bool touched) const
    {
        return !touched && (now - mTouchedAt) > kUntouchedGraceMs;
    }

    /// A batch of accelerometer samples arrived
    void onAccel(uint32_t now)
    {
        if (!isAccelFresh(now)) {
            // First batch, or movement may have been missed in a gap
            mAccelSince = now;
        }
        mHasAccel = true;
        mAccelAt  = now;
    }

    /// The accelerometer was off: stillness has to be observed again
    void resetStillness()
    {
        mHasAccel = false;
        mHasMoved = false;
    }

    /// The wearer moved: a running measurement is abandoned
    void onMotion(uint32_t now)
    {
        mMovedAt  = now;
        mHasMoved = true;
        if (mMeasuring) {
            finish(now, kRetryMs);
        }
    }

    /**
     * @brief   The algorithm produced a reading. Implausible values, such as
     *          the 0 the library forces out without a signal, are ignored.
     * @return  true if this is the reading to report; the measurement is over
     */
    bool onReading(uint32_t now, float saturation)
    {
        if (!mMeasuring || !(saturation >= kMinSaturation && saturation <= kMaxSaturation)) {
            return false;
        }
        if (++mCount < kReadings) {
            return false;
        }
        mBackoffMs = kRetryMs;
        finish(now, kIntervalMs);
        return true;
    }

    /// The sensor was switched off. The wait between measurements still applies.
    void abort(uint32_t now)
    {
        if (mMeasuring) {
            finish(now, kRetryMs);
        }
    }

    bool isMeasuring() const { return mMeasuring; }

private:
    bool isStill(uint32_t now) const
    {
        return isAccelFresh(now) && (now - mAccelSince) >= kStillMs &&
               (!mHasMoved || (now - mMovedAt) >= kStillMs);
    }
    /// Without the accelerometer, movement would go unnoticed
    bool isAccelFresh(uint32_t now) const
    {
        return mHasAccel && (now - mAccelAt) <= kAccelMaxGapMs;
    }
    bool isDue(uint32_t now) const { return mWaitMs == 0 || (now - mFinishedAt) >= mWaitMs; }

    void finish(uint32_t now, uint32_t waitMs)
    {
        mMeasuring  = false;
        mFinishedAt = now;
        mWaitMs     = waitMs;
    }

    bool     mMeasuring  = false;
    bool     mHasMoved   = false;
    bool     mHasAccel   = false;
    uint8_t  mCount      = 0;
    uint32_t mStartedAt  = 0;
    uint32_t mFinishedAt = 0;
    uint32_t mWaitMs     = 0;
    uint32_t mMovedAt    = 0;
    uint32_t mAccelSince = 0;   ///< Start of the unbroken run of batches
    uint32_t mAccelAt    = 0;   ///< Latest batch
    uint32_t mBackoffMs  = kRetryMs;
    uint32_t mTouchedAt  = 0;
};

} // namespace Sensor

#endif // SPO2_SCHEDULER_HPP
