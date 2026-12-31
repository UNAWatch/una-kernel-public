/**
 ******************************************************************************
 * @file    BodySubSensorSpo2.hpp
 * @brief   SubSensor for blood-oxygen saturation (SpO2)
 ******************************************************************************
 */

#ifndef BODY_SUB_SENSOR_SPO2_HPP
#define BODY_SUB_SENSOR_SPO2_HPP

#include "SensorLayer/Core/ISubSensor.hpp"
#include "SensorLayer/Core/ISensor.hpp"
#include "SensorLayer/Core/SourceTick.hpp"
#include "OS.hpp"

#include <cstdint>

using namespace Interface;

namespace Sensor
{
    class BodySubSensorSpo2 : public Sensor::ISubSensor,
                              public Interface::ISensor
    {
    public:
        BodySubSensorSpo2(Sensor::ISensorDriverCtrl& ctrl);

        //// ISubSensor
        Sensor::Driver& getDriver()                override;
        bool            isActive()                 override;
        float           start(float period)        override;
        void            stop()                     override;
        float           updatePeriod(float period) override;
        float           getMinPeriod()             override;
        float           getCurrentPeriod()         override;
        const char*     getDescription()           override;
        void            newConnection()            override;

        //// ISensor
        void sensorRefresh() override;

        /// A finished spot measurement
        void setData(float saturation, uint32_t nowMs);

        /// The watch came off the wrist: the reading no longer applies
        void clear();

    private:
        static constexpr float    kMinPeriod = 1000.0f; // ms
        /// A new listener is not sent a reading older than this
        static constexpr uint32_t kMaxAgeMs  = 15u * 60u * 1000u;

        Sensor::Driver     mDriver;
        Sensor::SourceTick mTick;
        float              mSaturation = 0.0f;
        uint32_t           mMeasuredAt = 0;
        bool               mPending = false;   ///< Not yet published
        OS::Mutex          mDataMutex;
    };

} // namespace Sensor

#endif // BODY_SUB_SENSOR_SPO2_HPP
