/**
 ******************************************************************************
 * @file    Backlight.cpp
 * @brief   Backlight component.
 ******************************************************************************
 *
 ******************************************************************************
 */

#define LOG_MODULE_PRX      "Backlight"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "Logger.h"

#include "Backlight.hpp"

bool Backlight::init()
{
    if (mIsInit) {
        return true;
    }

    mTimer.init(LOG_MODULE_PRX, this, &Backlight::timCallback, false, nullptr);

    // Inverse logic.
    mIsInit = mMutex.init(LOG_MODULE_PRX) && mPin.init(Interface::IGpo::Type::OD, true);

    if (mIsInit) {
        LOG_INFO("Initialized\n");
    } else {
        LOG_ERROR("Initialization failed\n");
    }

    return mIsInit;
}

bool Backlight::deinit()
{
    OS::MutexCS cs(mMutex);

    if (mIsInit) {
        mTimer.stop();
        mOffPending.store(false);
        mIsInit = !mPin.deinit();
    }

    return !mIsInit;
}

bool Backlight::on(uint32_t timeout)
{
    if (!mIsInit) {
        return false;
    }

    OS::MutexCS cs(mMutex);

    if (timeout > 0) {
        // Extend a pending auto off, never cut it short: a wrist lift or a
        // key press with the regular timeout must not end a longer light
        // that is already running, such as a notification popup's. The
        // pending state is set before the start is queued, so a later call
        // that skips the start still has a turn off on its way.
        const uint32_t offAtTick = osKernelGetTickCount() + pdMS_TO_TICKS(timeout);
        if (!mOffPending.load()
                || static_cast<int32_t>(offAtTick - mOffAtTick) > 0) {
            mOffAtTick = offAtTick;
            mOffPending.store(true);
            if (!mTimer.start(timeout)) {
                mOffPending.store(false);
                mPin.set(true); // fallback
                return false;
            }
        }
    }

    LOG_DEBUG("timeout %d\n", timeout);

    return mPin.set(false); // Inverse logic
}

bool Backlight::off()
{
    if (!mIsInit) {
        return false;
    }

    OS::MutexCS cs(mMutex);

    mTimer.stop();
    mOffPending.store(false);

    LOG_DEBUG("\n");
    return mPin.set(true); // Inverse logic
}

bool Backlight::isOn()
{
    if (!mIsInit) {
        return false;
    }

    return !mPin.get(); // Inverse logic
}

void Backlight::timCallback(void *arg)
{
    LOG_DEBUG("off\n");
    mOffPending.store(false);
    mPin.set(true); // Inverse logic
}
