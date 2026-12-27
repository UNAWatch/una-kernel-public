/**
 ******************************************************************************
 * @file    FaceData.hpp
 * @brief   The once-a-minute readings of the watch face, and the arithmetic
 *          behind them. Header-only and free of hardware, so it is host-tested.
 ******************************************************************************
 */

#ifndef SHARED_FACE_DATA_HPP
#define SHARED_FACE_DATA_HPP

#include <cmath>
#include <cstdint>

struct FaceData {
    static constexpr int kNone = -32768;    ///< Not known: shown as "--"

    int degC        = kNone;    ///< Sensor in the case; worn, above the air temperature
    int hPa         = kNone;    ///< Pressure as measured here, not reduced to sea level
    int altitudeM   = kNone;
    int restingHr   = kNone;    ///< bpm
    int walkedM     = kNone;    ///< Today, estimated from the steps
    int kcal        = kNone;    ///< Today, estimated from the walked distance
    int sunriseMin  = kNone;    ///< Local time, minutes after midnight
    int sunsetMin   = kNone;
    /// E-bike battery, 0..100 %. kNone while no e-bike is connected, which
    /// shows the sunset instead; kEbikeNoReading, shown as "--", while one is
    /// connected but has not reported its level yet.
    int ebikePct    = kNone;
    static constexpr int kEbikeNoReading = -1;

    bool hasEbike() const { return ebikePct != kNone; }

    bool operator==(const FaceData &o) const
    {
        return degC == o.degC && hPa == o.hPa && altitudeM == o.altitudeM &&
               restingHr == o.restingHr && walkedM == o.walkedM && kcal == o.kcal &&
               sunriseMin == o.sunriseMin && sunsetMin == o.sunsetMin &&
               ebikePct == o.ebikePct;
    }
};

namespace FaceMath
{

/// Inverse of BaroP0Adjuster::computeP0FromAltitude().
inline int altitudeM(float pa, float seaLevelPa)
{
    if (!(pa > 0.0f) || !(seaLevelPa > 0.0f)) {
        return FaceData::kNone;
    }
    return static_cast<int>(std::lround(44330.0f * (1.0f - std::pow(pa / seaLevelPa, 1.0f / 5.255877f))));
}

/// Walking step length taken as 41.4 % of body height. Heights no adult has
/// mean the phone never sent one.
inline int walkedM(uint32_t steps, uint32_t heightCm)
{
    if (heightCm < 100 || heightCm > 250) {
        return FaceData::kNone;
    }
    return static_cast<int>(static_cast<float>(steps) * static_cast<float>(heightCm) * 0.00414f);
}

/// Energy of walking on the level on top of resting: 0.5 kcal per kg and km.
inline int walkKcal(int metres, float weightKg)
{
    if (metres == FaceData::kNone || !(weightKg >= 20.0f && weightKg <= 300.0f)) {
        return FaceData::kNone;
    }
    return static_cast<int>(static_cast<float>(metres) * weightKg * 0.0005f);
}

/**
 * @brief   Sunrise and sunset by NOAA's short formula, good to a few minutes.
 * @param   yearDay: 0 to 365, as tm_yday.
 * @param   utcOffsetMin: Local time minus UTC, minutes.
 * @retval  'false' where the sun does not rise or set that day.
 */
inline bool sunTimes(float latDeg, float lonDeg, int yearDay, int utcOffsetMin, int &riseMin, int &setMin)
{
    constexpr float kRad = 3.14159265f / 180.0f;
    const float g = 2.0f * 3.14159265f / 365.0f * (static_cast<float>(yearDay) + 0.5f);

    const float eqTimeMin = 229.18f * (0.000075f + 0.001868f * std::cos(g) - 0.032077f * std::sin(g)
                                       - 0.014615f * std::cos(2 * g) - 0.040849f * std::sin(2 * g));
    const float decl = 0.006918f - 0.399912f * std::cos(g) + 0.070257f * std::sin(g)
                       - 0.006758f * std::cos(2 * g) + 0.000907f * std::sin(2 * g)
                       - 0.002697f * std::cos(3 * g) + 0.00148f * std::sin(3 * g);

    // 90.833 degrees: the upper rim on the horizon, with refraction.
    const float lat = latDeg * kRad;
    const float c = std::cos(90.833f * kRad) / (std::cos(lat) * std::cos(decl)) - std::tan(lat) * std::tan(decl);
    if (!(c >= -1.0f && c <= 1.0f)) {
        return false;
    }

    const float halfDayMin = 4.0f * std::acos(c) / kRad;
    const float noonMin = 720.0f - 4.0f * lonDeg - eqTimeMin + static_cast<float>(utcOffsetMin);
    auto wrap = [](float m) { return ((static_cast<int>(std::lround(m)) % 1440) + 1440) % 1440; };
    riseMin = wrap(noonMin - halfDayMin);
    setMin  = wrap(noonMin + halfDayMin);
    return true;
}

/// Whether the sun is up. 'false' when its times are not known.
inline bool isDaylight(int riseMin, int setMin, int minute)
{
    if (riseMin == FaceData::kNone || setMin == FaceData::kNone) {
        return false;
    }
    // Local time set to another zone than the location's can put midnight
    // into the day.
    return (riseMin <= setMin) ? (minute >= riseMin && minute < setMin)
                               : (minute >= riseMin || minute < setMin);
}

} // namespace FaceMath

#endif // SHARED_FACE_DATA_HPP
