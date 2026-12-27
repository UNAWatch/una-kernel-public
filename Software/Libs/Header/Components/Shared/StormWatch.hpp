/**
 ******************************************************************************
 * @file    StormWatch.hpp
 * @brief   Tells a falling barometer from a climbing wrist, and says when the
 *          air pressure falls fast enough for a storm. Header-only and free of
 *          hardware, so it is host-tested.
 ******************************************************************************
 */

#ifndef SHARED_STORM_WATCH_HPP
#define SHARED_STORM_WATCH_HPP

#include <algorithm>
#include <cmath>
#include <cstdint>

class StormWatch {
public:
    /// Uid of the warning in the notification list. Not one of the phone's.
    static constexpr uint32_t kNotificationUid = 0xFFFFFFFE;

    static constexpr float    kFallHPa        = 4.0f;   ///< Within the window: "falling quickly" in shipping forecasts
    static constexpr uint32_t kWindowMin      = 180;
    static constexpr uint32_t kQuietMin       = 180;    ///< Between two warnings

    /// A change per minute above this is altitude, about 0.8 m of it. Weather
    /// stays well below: 10 hPa in three hours is 0.06.
    static constexpr float    kMaxWeatherHPa  = 0.1f;

    /// More steps than this in a minute is walking, and a gentle slope would
    /// pass for weather.
    // shortcut: weather is not followed while walking, so a storm that comes up
    // during a long hike is noticed late; use the GPS altitude to do better.
    static constexpr uint32_t kMaxSteps       = 20;

    /**
     * @brief   Take the reading of this minute. To be called once a minute.
     * @param   hPa: Pressure as measured, NAN when there is none.
     * @param   steps: Step counter; may start over, as at midnight.
     * @retval  'true' when a storm warning is due.
     */
    bool update(float hPa, uint32_t steps)
    {
        const float change   = hPa - mLastHPa;      // NAN after a missing reading
        const bool  walking  = steps > mLastSteps && steps - mLastSteps > kMaxSteps;
        mLastHPa   = hPa;
        mLastSteps = steps;

        if (!walking && std::fabs(change) <= kMaxWeatherHPa) {
            mLevel += change;
        }

        if (mMinute % kSlotMin == 0) {
            mHistory[mMinute / kSlotMin % kSlots] = mLevel;
        }
        ++mMinute;

        if (mQuietMin > 0) {
            --mQuietMin;
            return false;
        }
        if (*std::max_element(mHistory, mHistory + kSlots) - mLevel < kFallHPa) {
            return false;
        }
        mQuietMin = kQuietMin;
        return true;
    }

private:
    static constexpr uint32_t kSlotMin = 10;
    static constexpr uint32_t kSlots   = kWindowMin / kSlotMin;

    float    mLastHPa   = NAN;
    uint32_t mLastSteps = 0;
    float    mLevel     = 0.0f;     ///< Weather's share of the changes so far, hPa
    float    mHistory[kSlots] {};   ///< mLevel every kSlotMin
    uint32_t mMinute    = 0;
    uint32_t mQuietMin  = 0;
};

#endif // SHARED_STORM_WATCH_HPP
