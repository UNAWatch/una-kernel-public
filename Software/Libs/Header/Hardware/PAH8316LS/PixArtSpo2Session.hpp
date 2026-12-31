/**
 ******************************************************************************
 * @file    PixArtSpo2Session.hpp
 * @brief   SpO2 session on PixArt's SpO2 algorithm.
 *
 * Experimental. The vendor library is binary only and its header does not say
 * what units or channel order it expects. The assumptions made here are marked
 * in PixArtSpo2Session.cpp. The readings have not been calibrated or validated.
 ******************************************************************************
 */

#ifndef PIXART_SPO2_SESSION_HPP
#define PIXART_SPO2_SESSION_HPP

#include <cstdint>

namespace Hardware {

class PixArtSpo2Session
{
public:
    /**
     * @brief   Run the algorithm on one batch. The first batch after close()
     *          opens a new session.
     * @param   timePeriod  Length of the batch, ms
     * @param   ppgData     channelNum * ppgLength samples, channels interleaved
     * @param   accData     accLength x, y, z triples
     * @param   isTouched   Touch status from the driver: 2 means no contact
     * @param   heartRate   Current heart rate, bpm
     * @param   spo2        Saturation, percent; set only when true is returned
     * @return  true if the algorithm has a reading
     */
    bool process(uint32_t timePeriod, uint32_t *ppgData, uint32_t ppgLength,
                 uint8_t channelNum, int16_t *accData, uint32_t accLength,
                 uint8_t isTouched, uint8_t heartRate, float &spo2);

    /// End the session, if one is open, and release the algorithm's memory
    void close();

private:
    void *mpAlgBuffer = nullptr;
    bool mOpen = false;

    bool open();
};

} // namespace Hardware

#endif // PIXART_SPO2_SESSION_HPP
