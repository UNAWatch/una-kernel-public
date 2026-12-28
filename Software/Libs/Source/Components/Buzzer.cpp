/**
 ******************************************************************************
 * @file    Buzzer.cpp
 * @brief   Buzzer Driver.
 ******************************************************************************
 *
 ******************************************************************************
 */

#include "Buzzer.hpp"

#define LOG_MODULE_PRX      "Buzzer"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "Logger.h"

#include <cassert>
#include "main.h"

#if (USE_SYSTEM_SLEEP == 1)
#include "Sleep.hpp"
static void Pause()
{
    Driver::Sleep::Pause();
}

static void Resume()
{
    Driver::Sleep::Resume();
}
#else
static void Pause(){}
static void Resume(){}
#endif // (USE_SYSTEM_SLEEP == 1)

#include "Gpio.hpp"
#include "Pwm.hpp"

bool Buzzer::init()
{
    assert(mEn1 != nullptr);
    assert(mEn2 != nullptr);
    assert(mPwm != nullptr);

    if (mIsInit) {
        return true;
    }

    mMutex.init(LOG_MODULE_PRX, true);

    if (mMutex.lock()) {
        mEn1->init(Interface::IGpo::Type::PP, false);
        mEn2->init(Interface::IGpo::Type::PP, false);
        mPwm->init();
        // The piezo resonates far higher (about 8 kHz in the case), so the
        // default sets how loud every unpitched alert is, not just its pitch.
        mPwm->setFrequency(skDefaultFrequencyHz);

        mQueue.init(LOG_MODULE_PRX);
        mTimer.init(LOG_MODULE_PRX, this, &Buzzer::nextNote);

        mIsInit = true;

        LOG_INFO("Initialized\n");
        mMutex.release();
    }

    return mIsInit;
}

bool Buzzer::deinit()
{
    if (!mIsInit) {
        return true;
    }

    if (mMutex.lock()) {

        disable();

        // It makes no sense to de-initialize RTOS components
        // in a static object
        // De-initialize hardware recourses only
        mPwm->deinit();
        mEn2->deinit();
        mEn1->deinit();

        mIsInit = false;

        LOG_INFO("Deinitialized\n");
        mMutex.release();
    }

    return !mIsInit;
}

bool Buzzer::enable()
{
    if (!mIsInit) {
        return false;
    }

    if (mMutex.lock()) {
        mIsEnabled.store(true);
        LOG_INFO("Enabled\n");
        mMutex.release();
    }
    return true;
}

bool Buzzer::disable()
{
    if (!mIsInit) {
        return false;
    }

    if (mMutex.lock()) {
        stop();
        mIsEnabled.store(false);
        LOG_INFO("Disabled\n");
        mMutex.release();
    }
    return true;
}

bool Buzzer::play()
{
    Note note {};
    return play(note);
}

bool Buzzer::play(Note note)
{
    return play(&note, 1);
}

bool Buzzer::play(const Note melody[], uint8_t len)
{
    uint32_t ignoredSession = 0;
    return playTracked(melody, len, ignoredSession);
}

bool Buzzer::playTracked(const Note melody[], uint8_t len, uint32_t& outSession)
{
    return playTrackedInternal(melody, len, false, 0, outSession);
}

bool Buzzer::playTrackedIfStopGen(const Note melody[],
                                  uint8_t    len,
                                  uint32_t   expectedStopGen,
                                  uint32_t&  outSession)
{
    return playTrackedInternal(melody, len, true, expectedStopGen, outSession);
}

bool Buzzer::playTrackedInternal(const Note melody[],
                                 uint8_t    len,
                                 bool       useExpectedStopGen,
                                 uint32_t   expectedStopGen,
                                 uint32_t&  outSession)
{
    outSession = 0;
    if (!mIsEnabled.load()) {
        return false;
    }

    if (len == 0) {
        if (useExpectedStopGen) {
            return false;
        }
        // Empty melody stops playback
        stop();
        return true;
    }

    if (melody == nullptr || len > Interface::IBuzzer::skMaxNotes) {
        return false;
    }

    if (!mMutex.lock()) {
        return false;
    }
    if (!mIsEnabled.load()) {
        mMutex.release();
        return false;
    }

    const uint32_t startStopGen = useExpectedStopGen ? expectedStopGen : mStopGen.load();
    if (mStopGen.load() != startStopGen) {
        mMutex.release();
        return false;
    }

    // Serialize all mQueue mutations under mMutex so concurrent playTracked(),
    // isSessionActive(), and stopIfSession() calls cannot interleave notes or
    // steal a slot during queue rotation. Counted in polls rather than timed
    // via OS::GetTimeMs(), which does not wrap at 2^32 (1024 Hz tick).
    static constexpr uint8_t  skMaxEnqueuePolls = 10;
    static constexpr uint32_t skEnqueuePollMs   = 10;
    for (uint8_t poll = 0; mQueue.available() < len; ++poll) {
        if (!mIsOn.load() || poll >= skMaxEnqueuePolls) {
            mMutex.release();
            LOG_ERROR("Failed to put note in queue\n");
            return false;
        }
        mMutex.release();
        OS::Delay(skEnqueuePollMs);
        if (!mMutex.lock()) {
            return false;
        }
        if (!mIsEnabled.load() || mStopGen.load() != startStopGen) {
            mMutex.release();
            return false;
        }
    }

    if (++mNextSessionId == 0) {
        mNextSessionId = 1;
    }
    const uint32_t session = mNextSessionId;

    for (uint8_t i = 0; i < len; i++) {
        QueuedNote qn { melody[i], session };
        if (!mQueue.push(qn, 0)) {
            LOG_ERROR("Failed to put note in queue\n");
            const size_t queued = mQueue.size();
            for (size_t k = 0; k < queued; ++k) {
                QueuedNote item {};
                if (mQueue.pop(item, 0) && item.session != session) {
                    mQueue.push(item, 0);
                }
            }
            mMutex.release();
            return false;
        }
    }

    bool started = true;
    if (!mIsOn.load()) {
        mIsOn.store(true);
        Pause();
        LOG_DEBUG("Start\n");
        started = startNextNoteLocked();
    }
    if (started) {
        outSession = session;
    }
    mMutex.release();

    return started;
}

bool Buzzer::isSessionActive(uint32_t session)
{
    if (session == 0 || !mIsEnabled.load()) {
        return false;
    }

    bool active = false;
    if (mMutex.lock()) {
        if (mIsOn.load()) {
            if (mCurrentSessionId == session) {
                active = true;
            } else {
                const size_t queued = mQueue.size();
                for (size_t i = 0; i < queued; ++i) {
                    QueuedNote item {};
                    if (mQueue.pop(item, 0)) {
                        if (item.session == session) {
                            active = true;
                        }
                        mQueue.push(item, 0);
                    }
                }
            }
        }
        mMutex.release();
    }
    return active;
}

void Buzzer::stopIfSession(uint32_t session)
{
    if (session == 0 || !mIsEnabled.load()) {
        return;
    }

    if (mMutex.lock()) {
        const size_t queued = mQueue.size();
        for (size_t i = 0; i < queued; ++i) {
            QueuedNote item {};
            if (mQueue.pop(item, 0) && item.session != session) {
                mQueue.push(item, 0);
            }
        }

        if (mIsOn.load() && mCurrentSessionId == session) {
            mTimer.stop();
            if (mQueue.size() > 0) {
                if (!startNextNoteLocked()) {
                    mStopGen.fetch_add(1);
                }
            } else {
                mStopGen.fetch_add(1);
                stopPrv();
            }
        }
        mMutex.release();
    }
}

bool Buzzer::isPlaying()
{
    return mIsOn.load();
}

void Buzzer::stop()
{
    if (!mIsEnabled.load()) {
        return;
    }

    if (mMutex.lock()) {
        mStopGen.fetch_add(1);
        mTimer.stop();
        mQueue.clear();
        stopPrv();
        mMutex.release();
    }
}

bool Buzzer::startNextNoteLocked()
{
    QueuedNote qn {};
    if (mQueue.size() > 0 && mQueue.pop(qn, 0)) {
        mCurrentSessionId = qn.session;
        const Note& note  = qn.note;
        const uint32_t durMs = (note.time > 0) ? note.time : 1u;
        uint32_t durTicks = pdMS_TO_TICKS(durMs);
        if (durTicks == 0) {
            durTicks = 1u;
        }
        LOG_DEBUG("Note: time %u, level %u, %u Hz\n", note.time, note.level, note.frequency);
        setFrequency(note.frequency);
        setLevel(note.level);
        setPwm(50);
        mNoteStartTick = osKernelGetTickCount();
        mNoteDurTicks  = durTicks;
        if (!mTimer.start(durMs)) {
            LOG_ERROR("Failed to start note timer\n");
            mQueue.clear();
            stopPrv();
            return false;
        }
        return true;
    } else {
        LOG_DEBUG("End\n");
        stopPrv();
        return false;
    }
}

void Buzzer::nextNote(void *arg)
{
    (void)arg;
    if (mMutex.lock()) {
        // Ignore stale timer expirations that were already preempted by stop(),
        // stopIfSession(), or a fresh idle->active startNextNoteLocked().
        if (!mIsOn.load() ||
            static_cast<uint32_t>(osKernelGetTickCount() - mNoteStartTick) < mNoteDurTicks) {
            mMutex.release();
            return;
        }
        startNextNoteLocked();
        mMutex.release();
    }
}

void Buzzer::stopPrv()
{
    mCurrentSessionId = 0;
    mNoteDurTicks     = 0;
    if (mIsOn.load()) {
        mIsOn.store(false);
        setPwm(0);
        setLevel(0);
        Resume();
        LOG_DEBUG("Stop\n");
    }
}

void Buzzer::setFrequency(uint16_t frequency)
{
    const float hz = (frequency != 0) ? static_cast<float>(frequency) : skDefaultFrequencyHz;

    // Each change restarts the timer, so a run of notes at one pitch is left
    // alone.
    if (hz == mPwm->getFrequency()) {
        return;
    }
    if (!mPwm->setFrequency(hz)) {
        mPwm->setFrequency(skDefaultFrequencyHz);
    }
}

void Buzzer::setLevel(uint8_t level)
{
    switch (level) {
        case 1:
            mEn1->set(false);
            mEn2->set(true);
            break;

        case 2:
            mEn1->set(true);
            mEn2->set(false);
            break;

        case 3:
            mEn1->set(true);
            mEn2->set(true);
            break;

        default:
            mEn1->set(false);
            mEn2->set(false);
            break;
    }
}

void Buzzer::setPwm(uint8_t duty)
{
    static bool sTimOn;
    mPwm->setDuty(duty, 0);
    if (duty > 0) {
        if (!sTimOn) {
            mPwm->start(true);
            sTimOn = true;
        }
    } else {
        if (sTimOn) {
            mPwm->stop();
            sTimOn = false;
        }
    }
}

