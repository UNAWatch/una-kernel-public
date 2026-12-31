/**
 ******************************************************************************
 * @file    PixArtSpo2Session.cpp
 * @brief   SpO2 session on PixArt's SpO2 algorithm.
 ******************************************************************************
 */

#define LOG_MODULE_PRX      "PixArtSpo2"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "Logger/Logger.h"

#include "PixArtSpo2Session.hpp"

#include <cstdlib>

extern "C" {
#include "pxialg_spo2.h"
}

namespace Hardware {

namespace {
/// Touch status the driver reports for no skin contact
constexpr uint8_t kTouchStatusOff = 2;
} // namespace

bool PixArtSpo2Session::process(uint32_t timePeriod, uint32_t *ppgData, uint32_t ppgLength,
                                uint8_t channelNum, int16_t *accData, uint32_t accLength,
                                uint8_t isTouched, uint8_t heartRate, float &spo2)
{
    if (!mOpen && !open()) {
        return false;
    }

    // Assumption: accelerometer samples in the same raw units the HR algorithm
    // takes are acceptable here
    if (accLength > 0) {
        SpO2_SetMems(reinterpret_cast<SpO2_mems_t *>(accData), static_cast<int>(accLength));
    }
    SpO2_SetHrValue(heartRate);

    // Assumptions: time_in is the batch length in ms, as for the HR algorithm,
    // and the default channel mapping matches register profile 2
    const int touch = (isTouched < kTouchStatusOff) ? 1 : 0;
    SpO2_Process(touch, channelNum, reinterpret_cast<int *>(ppgData),
                 static_cast<int>(ppgLength), static_cast<float>(timePeriod));

    uint8_t ready = 0;
    SpO2_GetReadyFlag(&ready);
    float value = 0.0f;
    if (ready == 0) {
        return false;
    }
    SpO2_GetSpO2(&value);

    // For comparing with a reference oximeter. The firmware's printf has no %f.
    SpO2_info_t info {};
    SpO2_GetInfo(&info);
    const float ratio = info.R_IR_Ratio;
    const float pi = info.PI;
    LOG_INFO("spo2 x10 %d, R/IR x1000 %d, PI x1000 %d, hr %u\n",
             static_cast<int>(value * 10.0f), static_cast<int>(ratio * 1000.0f),
             static_cast<int>(pi * 1000.0f), heartRate);

    spo2 = value;
    return true;
}

void PixArtSpo2Session::close()
{
    if (!mOpen) {
        return;
    }

    mOpen = false;
    SpO2_Close();
    std::free(mpAlgBuffer);
    mpAlgBuffer = nullptr;
}

bool PixArtSpo2Session::open()
{
    // On failure, the next batch tries again
    const uint32_t openSize = SpO2_OpenSize();
    mpAlgBuffer = std::malloc(openSize);
    if (mpAlgBuffer == nullptr) {
        LOG_ERROR("No memory for the SpO2 algorithm (%u bytes)\n",
                  static_cast<unsigned>(openSize));
        return false;
    }

    if (SpO2_Open(mpAlgBuffer) != SPO2_MSG_SUCCESS) {
        LOG_ERROR("SpO2_Open failed\n");
        std::free(mpAlgBuffer);
        mpAlgBuffer = nullptr;
        return false;
    }

    LOG_INFO("SpO2 algorithm %d open, %u bytes\n", SpO2_Version(),
             static_cast<unsigned>(openSize));
    mOpen = true;
    return true;
}

} // namespace Hardware
