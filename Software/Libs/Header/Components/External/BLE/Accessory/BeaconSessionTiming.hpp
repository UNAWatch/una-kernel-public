/**
 ******************************************************************************
 * @file    BeaconSessionTiming.hpp
 * @brief   Deadline arithmetic for an app scan session.
 ******************************************************************************
 *
 * Pure integer logic, deliberately free of OS/BlueNRG headers so the two rules
 * that are easy to get wrong -- a duration the signed deadline comparison
 * cannot represent, and a timer scheduled past the session deadline -- are
 * host-unit-tested.
 *
 ******************************************************************************
 */

#ifndef BLE_BEACON_SESSION_TIMING_HPP
#define BLE_BEACON_SESSION_TIMING_HPP

#include <cstdint>

namespace Ble
{

/// Largest session duration the signed 32-bit deadline comparison can express.
/// A longer one would be read as already elapsed and end the session at once.
constexpr uint32_t kMaxBeaconDurationMs = 0x7FFFFFFFu;

/// Smallest delay handed to the OS timer; osTimerStart(0) would not run.
constexpr uint32_t kMinBeaconTimerMs = 1u;

/**
 * @brief   Whether a requested session duration is representable.
 * @param   durationMs: requested bound; 0 means "until stopped".
 */
constexpr bool isBeaconDurationSupported(uint32_t durationMs)
{
    return durationMs <= kMaxBeaconDurationMs;
}

/**
 * @brief   Clamp a session timer so it fires no later than the deadline.
 *
 * The session deadline is compared with a signed 32-bit difference (see
 * AccessoryCentral::beginScan), so the delay must stay inside that window.
 * An unbounded session (deadline 0) keeps the requested delay.
 *
 * @param   nowMs: current tick count.
 * @param   deadlineMs: session deadline; 0 for no deadline.
 * @param   delayMs: requested delay.
 * @retval  The delay to use, never past the deadline.
 */
inline uint32_t boundBeaconDelay(uint32_t nowMs, uint32_t deadlineMs,
        uint32_t delayMs)
{
    if (deadlineMs == 0u) {
        return delayMs;             // unbounded session
    }

    const int32_t remaining = static_cast<int32_t>(deadlineMs - nowMs);
    if (remaining <= 0) {
        // Already at/past the deadline: fire promptly and let the caller end
        // the session, rather than scheduling past it.
        return kMinBeaconTimerMs;
    }

    const uint32_t available = static_cast<uint32_t>(remaining);
    return delayMs < available ? delayMs : available;
}

}  /* namespace Ble */

#endif /* BLE_BEACON_SESSION_TIMING_HPP */
