/**
 ******************************************************************************
 * @file    BodySubSensorSpo2.cpp
 * @brief   SubSensor for blood-oxygen saturation (SpO2)
 ******************************************************************************
 */

#define LOG_MODULE_PRX      "Body.Sub.SpO2"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "Logger/Logger.h"

#include "SensorLayer/Sensors/Body/BodySubSensorSpo2.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserSpo2.hpp"
#include "System.hpp"

using namespace Interface;

namespace Sensor
{

BodySubSensorSpo2::BodySubSensorSpo2(Sensor::ISensorDriverCtrl& ctrl)
    : mDriver(*this,
              SDK::Sensor::Type::SPO2,
              SDK::SensorDataParser::Spo2::getFieldsNumber(),
              ctrl)
    , mTick()
    , mDataMutex()
{
    mDriver.setSourceTick(&mTick);
    mDataMutex.init(LOG_MODULE_PRX);
}

Sensor::Driver& BodySubSensorSpo2::getDriver()
{
    return mDriver;
}

bool BodySubSensorSpo2::isActive()
{
    return mTick.isActive();
}

float BodySubSensorSpo2::start(float period)
{
    LOG_INFO("start the SpO2 subsensor\n");
    mTick.start(period);
    mDriver.setSourceStepUs(mTick.stepUs());

    return period;
}

void BodySubSensorSpo2::stop()
{
    LOG_INFO("stop the SpO2 subsensor\n");
    mTick.stop();
}

float BodySubSensorSpo2::updatePeriod(float period)
{
    mTick.start(period);
    mDriver.setSourceStepUs(mTick.stepUs());
    return period;
}

float BodySubSensorSpo2::getMinPeriod()
{
    return kMinPeriod;
}

float BodySubSensorSpo2::getCurrentPeriod()
{
    return static_cast<float>(mTick.intervalMs());
}

const char* BodySubSensorSpo2::getDescription()
{
    return "SpO2 sensor (experimental)";
}

void BodySubSensorSpo2::sensorRefresh()
{
    if (!mDriver.tickDue()) {
        return;
    }

    float saturation;
    uint32_t measuredAt;
    {
        OS::MutexCS locker(mDataMutex);
        if (!mPending) {
            return;
        }
        mPending   = false;
        saturation = mSaturation;
        measuredAt = mMeasuredAt;
    }

    auto& sample = mDriver.getDataSample();
    sample.setTimestamp(measuredAt);
    sample.f[SDK::SensorDataParser::Spo2::Field::SATURATION]  = saturation;
    // Uncalibrated, so never more than the lowest non-zero trust
    sample.f[SDK::SensorDataParser::Spo2::Field::TRUST_LEVEL] = 1.0f;
    mDriver.pushDataSample();
}

void BodySubSensorSpo2::newConnection()
{
    OS::MutexCS locker(mDataMutex);
    mPending = mSaturation > 0.0f &&
               (::Driver::System::GetTimeMs() - mMeasuredAt) <= kMaxAgeMs;
}

void BodySubSensorSpo2::setData(float saturation, uint32_t nowMs)
{
    OS::MutexCS locker(mDataMutex);
    mSaturation = saturation;
    mMeasuredAt = nowMs;
    mPending    = true;
}

void BodySubSensorSpo2::clear()
{
    OS::MutexCS locker(mDataMutex);
    mSaturation = 0.0f;
    mPending    = false;
}

} // namespace Sensor
