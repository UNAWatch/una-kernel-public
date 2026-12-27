/**
 ******************************************************************************
 * @file    SleepWatch.hpp
 * @brief   Estimates when the wearer slept from how still the wrist was.
 *          Header-only and free of hardware, so it is host-tested.
 ******************************************************************************
 */

#ifndef SHARED_SLEEP_WATCH_HPP
#define SHARED_SLEEP_WATCH_HPP

#include <algorithm>
#include <cstdint>

/// A night as the morning card shows it.
struct SleepNight {
    uint16_t startMin      = 0;     ///< Fell asleep, minutes after local midnight
    uint16_t endMin        = 0;     ///< Woke up, minutes after local midnight
    uint16_t asleepMin     = 0;     ///< Without the interruptions
    uint16_t interruptions = 0;

    /// As shown, to five minutes: the estimate is no better than that.
    SleepNight rounded() const
    {
        auto toFive = [](uint16_t minutes) { return static_cast<uint16_t>((minutes + 2) / 5 * 5); };
        constexpr uint16_t kDay = 24 * 60;
        return {static_cast<uint16_t>(toFive(startMin) % kDay), static_cast<uint16_t>(toFive(endMin) % kDay),
                toFive(asleepMin), interruptions};
    }
};

// shortcut: lying still counts as sleep, so a film in bed does too. The
// thresholds are first guesses; tune them with the logs of real nights.
class SleepWatch {
public:
    enum class Phase : uint8_t {
        DAY,
        ASLEEP,
        AWAKE,      ///< Up, but the night may go on
    };

    enum class Event : uint8_t {
        NONE,
        WOKE_UP,    ///< night() is ready to be shown
        CARD_OVER,  ///< Asleep again, or the morning is long gone
    };

    /// What the watch saw in one minute.
    struct Minute {
        uint8_t  motionS = 0;       ///< Seconds in motion
        uint32_t steps   = 0;
        uint8_t  hr      = 0;       ///< 0 when unknown
        bool     worn    = false;
    };

    static constexpr uint8_t  kStirS          = 15;     ///< Motion that makes a minute restless
    static constexpr uint32_t kWalkSteps      = 10;     ///< Steps in a minute that mean being up
    static constexpr uint16_t kRestlessMin    = 3;      ///< Restless minutes in a row that mean being awake
    static constexpr uint16_t kFallAsleepMin  = 15;     ///< Still minutes that start a night
    static constexpr uint16_t kSleepOnMin     = 10;     ///< Still minutes that continue one
    static constexpr uint16_t kUpMin          = 10;     ///< Awake this long: show the card
    static constexpr uint16_t kNightOverMin   = 90;     ///< Awake this long: the night is over
    static constexpr uint16_t kShortestMin    = 180;    ///< Less sleep than this is no night
    static constexpr uint16_t kDozeMin        = 90;     ///< A doze before bed: at most this long,
    static constexpr uint16_t kDozeGapMin     = 15;     ///< and at least this long before the night
    static constexpr uint16_t kCardMin        = 4 * 60; ///< The card goes away by itself this long after waking
    // shortcut: whoever sleeps by day gets no card.
    static constexpr uint16_t kFromMin        = 19 * 60;    ///< A night starts between these two
    static constexpr uint16_t kToMin          = 7 * 60;

    /**
     * @brief   Take the minute that just ended. To be called once a minute.
     * @param   m: What was measured.
     * @param   restingHr: Resting heart rate, 0 when unknown.
     * @param   nowMin: Minutes after local midnight.
     */
    Event update(const Minute &m, uint8_t restingHr, uint16_t nowMin)
    {
        if (restingHr > 0) {
            mRestingHr = restingHr;     // unknown again after midnight, so keep the last one
        }

        mRestless = (m.motionS > kStirS) ? mRestless + 1 : 0;
        const bool up = !m.worn || m.steps >= kWalkSteps || mRestless >= kRestlessMin;
        // Awake, a pulse well above rest is somebody reading.
        const bool calm = m.hr == 0 || mRestingHr == 0 || m.hr * 5 <= mRestingHr * 6;
        mStill = (up || (mPhase != Phase::ASLEEP && !calm)) ? 0 : mStill + 1;

        if (mCardMin > 0 && --mCardMin == 0) {
            step(m, up, nowMin);
            return Event::CARD_OVER;
        }
        return step(m, up, nowMin);
    }

    Phase phase() const { return mPhase; }
    const SleepNight& night() const { return mNight; }

private:
    static constexpr uint16_t kDayMin = 24 * 60;

    static uint16_t before(uint16_t nowMin, uint32_t minutes)
    {
        return static_cast<uint16_t>((nowMin + kDayMin - minutes % kDayMin) % kDayMin);
    }

    void startNight(uint16_t nowMin)
    {
        mPhase = Phase::ASLEEP;
        mNight = {};
        mNight.startMin  = before(nowMin, mStill);
        mNight.asleepMin = static_cast<uint16_t>(mStill);
        mHrMin = 0;
    }

    Event step(const Minute &m, bool up, uint16_t nowMin)
    {
        switch (mPhase) {
        case Phase::DAY:
            // Not '==': being still may begin before the window does.
            if (mStill >= kFallAsleepMin && (nowMin >= kFromMin || nowMin < kToMin)) {
                mStill = std::min<uint32_t>(mStill, kFallAsleepMin);
                startNight(nowMin);
            }
            break;

        case Phase::ASLEEP:
            ++mNight.asleepMin;
            mHrMin += m.hr > 0;
            if (up) {
                mAwakeMin = static_cast<uint16_t>(std::clamp<uint32_t>(mRestless, 1, kRestlessMin));
                mNight.asleepMin -= mAwakeMin;
                mNight.endMin = before(nowMin, mAwakeMin);
                mPhase = Phase::AWAKE;
            }
            break;

        case Phase::AWAKE:
            ++mAwakeMin;
            if (mStill >= kSleepOnMin) {
                if (mNight.asleepMin <= kDozeMin && mAwakeMin - mStill >= kDozeGapMin) {
                    startNight(nowMin);
                } else {
                    ++mNight.interruptions;
                    mNight.asleepMin = static_cast<uint16_t>(mNight.asleepMin + mStill);
                    mPhase = Phase::ASLEEP;
                }
                if (mCardMin > 0) {
                    mCardMin = 0;
                    return Event::CARD_OVER;
                }
            } else if (mAwakeMin >= kNightOverMin) {
                mPhase = Phase::DAY;
            } else if (mCardMin == 0 && mAwakeMin - mStill >= kUpMin &&
                       mNight.asleepMin >= kShortestMin && mHrMin * 4 >= mNight.asleepMin) {
                // The pulse tells a sleeper from a watch on the bedside table.
                mCardMin = kCardMin;
                return Event::WOKE_UP;
            }
            break;
        }
        return Event::NONE;
    }

    Phase      mPhase = Phase::DAY;
    SleepNight mNight {};
    uint32_t   mStill     = 0;      ///< Minutes in a row without being up
    uint32_t   mRestless  = 0;      ///< Restless minutes in a row
    uint32_t   mHrMin     = 0;      ///< Minutes asleep with a pulse
    uint16_t   mAwakeMin  = 0;
    uint16_t   mCardMin   = 0;      ///< Minutes the card has left, 0 when there is none
    uint8_t    mRestingHr = 0;
};

#endif // SHARED_SLEEP_WATCH_HPP
