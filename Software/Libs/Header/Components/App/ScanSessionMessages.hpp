/**
 * @file ScanSessionMessages.hpp
 * @brief App-requested BLE scan sessions (kernel <-> application).
 *
 * The missing piece for any app that needs to see raw advertising: an iBeacon
 * (c3nav, CCC indoor navigation) or an Eddystone frame has NO service UUID --
 * it is 0xFF manufacturer data -- so the accessory UUID filter can never match
 * one. The kernel already runs that scan for HR straps; this contract lets an
 * app ask for a bounded, duty-cycled session on it and receive each sighting
 * raw, so the app decides what an iBeacon or Eddystone payload means.
 *
 * Opt-in: an app that never sends RequestScanStart never triggers scanning.
 *
 * LIMITATION OF ACCEPT_ALL: the session runs on the BlueNRG general discovery
 * procedure, which the controller filters on the Flags AD discoverable bits
 * (ST UM1865, ACI 0xFC97). An advertiser that carries no Flags AD, or sets
 * neither the general nor the limited bit -- which real iBeacons frequently do
 * -- is NOT reported, even with ACCEPT_ALL. Receiving those needs the
 * observation procedure (0xFCA2), which the vendor library does not expose yet.
 * ACCEPT_ALL therefore means "no service-UUID filter", not "every packet".
 *
 * NOTE ON LOCATION: these definitions live in the kernel tree, not in
 * SDK/Libs/Header/SDK/Messages/, because SDK/ is a git submodule in this
 * repository. If this shape is accepted, they should move to the SDK (and their
 * type IDs to SDK::MessageType) so apps compile against them from one place;
 * the kernel's include is a single line to change.
 *
 * Shared between kernel and applications (once moved to the SDK).
 */

#pragma once

#include "SDK/Messages/MessageBase.hpp"
#include "SDK/Messages/MessageTypes.hpp"

#include <cstdint>

#pragma pack(push, 4)

namespace SDK::Message::Scanner
{

// Message type IDs. This range is unused by SDK::MessageType: the accessory
// acquisition messages sit at 0x0320xxxx..0x0322xxxx and the widget messages at
// 0x0330xxxx. Service-only, like the rest of that block.
constexpr SDK::MessageType::Type REQUEST_SCAN_START    = 0x03230000;
constexpr SDK::MessageType::Type REQUEST_SCAN_STOP     = 0x03240000;
constexpr SDK::MessageType::Type EVENT_SCAN_SIGHTING   = 0x03250000;
constexpr SDK::MessageType::Type EVENT_SCAN_ENDED      = 0x03260000;

/// Most 16-bit service UUIDs one session can filter on. Keeps the request small;
/// a beacon session uses accept-all and needs none.
constexpr uint8_t kMaxScanUuids = 4;

/// Largest legacy advertising payload (AD structures) carried in a sighting.
constexpr uint8_t kMaxScanAdvLen = 31;

/**
 * @brief RequestScanStart.flags bits.
 */
enum ScanFlags : uint8_t {
    /// Ignore the UUID list and report every advertiser. This is what a beacon
    /// consumer wants: iBeacons and Eddystone frames carry no service UUID.
    ACCEPT_ALL = 1u << 0,
};

/**
 * @brief Why a scan session ended (EventScanEnded.reason).
 */
enum class EndReason : uint8_t {
    STOPPED   = 0,  ///< RequestScanStop
    ELAPSED   = 1,  ///< durationMs reached
    PREEMPTED = 2,  ///< the radio was released or taken by acquisition
    FAILED    = 3,  ///< the controller radio was unavailable
};

/**
 * @brief Ask the kernel to start a scan session.
 *
 * The session reuses the single existing GAP scan: while it runs, HR-strap
 * acquisition cannot also scan (the radio is one global resource). The kernel
 * answers with EVENT_SCAN_SIGHTING per advertiser and one EVENT_SCAN_ENDED.
 */
struct RequestScanStart : public MessageBase {
    RequestScanStart()
        : MessageBase(REQUEST_SCAN_START)
        , durationMs(0)
        , burstMs(0)
        , gapMs(0)
        , uuids{}
        , uuidCount(0)
        , flags(0)
    {}

    uint32_t durationMs;   ///< session bound in ms; 0 = until RequestScanStop
    uint16_t burstMs;      ///< length of one scan burst; 0 = kernel default
    uint16_t gapMs;        ///< idle gap between bursts; 0 = kernel default
    uint16_t uuids[kMaxScanUuids]; ///< optional 16-bit service filter
    uint8_t  uuidCount;    ///< entries valid in uuids (0 with ACCEPT_ALL)
    uint8_t  flags;        ///< SDK::Message::Scanner::ScanFlags
};

/**
 * @brief Stop the running scan session (no-op if none is running).
 */
struct RequestScanStop : public MessageBase {
    RequestScanStop()
        : MessageBase(REQUEST_SCAN_STOP)
    {}
};

/**
 * @brief One advertiser seen during a scan session.
 *
 * Raw, not parsed: `adv` is the advertising payload exactly as it arrived, so
 * an iBeacon (Apple 0x004C / type 0x02, fixed UUID + major/minor) or an
 * Eddystone frame can be interpreted by the app.
 */
struct EventScanSighting : public MessageBase {
    EventScanSighting()
        : MessageBase(EVENT_SCAN_SIGHTING)
        , addrType(0)
        , addr{}
        , rssi(0)
        , advLen(0)
        , adv{}
    {}

    uint8_t addrType;   ///< 0 = public, 1 = random (controller's address type)
    uint8_t addr[6];    ///< BLE wire order (addr[0] = LSB); display is reversed
    int8_t  rssi;       ///< dBm
    uint8_t advLen;     ///< bytes valid in adv; 0..kMaxScanAdvLen
    uint8_t adv[kMaxScanAdvLen]; ///< raw AD structures, verbatim
};

/**
 * @brief The scan session ended, for the reason given.
 */
struct EventScanEnded : public MessageBase {
    EventScanEnded()
        : MessageBase(EVENT_SCAN_ENDED)
        , reason(static_cast<uint8_t>(EndReason::STOPPED))
    {}

    uint8_t reason;   ///< SDK::Message::Scanner::EndReason
};

// ABI guards. Sizes assume a 32-bit target (MessageBase is 32 bytes there);
// skipped on 64-bit host builds, matching AccessoryMessages.hpp.
#if __SIZEOF_POINTER__ == 4
static_assert(sizeof(RequestScanStart)  == 52, "RequestScanStart size must be 52 bytes");
static_assert(sizeof(RequestScanStop)   == 32, "RequestScanStop size must be 32 bytes");
static_assert(sizeof(EventScanSighting) == 72, "EventScanSighting size must be 72 bytes");
static_assert(sizeof(EventScanEnded)    == 36, "EventScanEnded size must be 36 bytes");
#endif

// The kernel's message pools drop anything over 256 bytes on the watch.
static_assert(sizeof(RequestScanStart)  <= 256, "scan message exceeds the pool limit");
static_assert(sizeof(EventScanSighting) <= 256, "scan message exceeds the pool limit");

} // namespace SDK::Message::Scanner

#pragma pack(pop)
