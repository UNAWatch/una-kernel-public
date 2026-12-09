/**
 * Host unit tests for the app-facing scan-session messages.
 *
 * This pins the half of the contract that can be checked without a radio: the
 * type IDs, the field layout/packing (a message is a fixed-layout POD crossing
 * the kernel/app boundary), the constructor defaults, and that a sighting can
 * carry a full 31-byte advertising payload.
 *
 * It does NOT exercise dispatch: there is no host harness for App::Application's
 * message switch or for AccessoryManager. Those need a mocked Application/
 * AccessoryCentral, which this repository does not have; see the PR notes.
 */

#include <cstdint>
#include <cstring>

#include <gtest/gtest.h>

#include "App/ScanSessionMessages.hpp"

namespace {

using namespace SDK::Message::Scanner;

} // namespace

TEST(ScanSessionMessages, TypeIdsAreDistinctAndInTheUnusedBlock)
{
    EXPECT_EQ(REQUEST_SCAN_START,  0x03230000u);
    EXPECT_EQ(REQUEST_SCAN_STOP,   0x03240000u);
    EXPECT_EQ(EVENT_SCAN_SIGHTING, 0x03250000u);
    EXPECT_EQ(EVENT_SCAN_ENDED,    0x03260000u);

    EXPECT_NE(REQUEST_SCAN_START, REQUEST_SCAN_STOP);
    EXPECT_NE(REQUEST_SCAN_START, EVENT_SCAN_SIGHTING);
    EXPECT_NE(EVENT_SCAN_SIGHTING, EVENT_SCAN_ENDED);
}

TEST(ScanSessionMessages, RequestScanStartDefaultsToNoFilterNoBound)
{
    RequestScanStart req;
    EXPECT_EQ(req.durationMs, 0u);   // until stopped
    EXPECT_EQ(req.burstMs, 0u);      // kernel default
    EXPECT_EQ(req.gapMs, 0u);        // kernel default
    EXPECT_EQ(req.uuidCount, 0u);
    EXPECT_EQ(req.flags, 0u);
    EXPECT_EQ(req.getType(), REQUEST_SCAN_START);
}

TEST(ScanSessionMessages, RequestScanStopCarriesNoPayload)
{
    RequestScanStop req;
    EXPECT_EQ(req.getType(), REQUEST_SCAN_STOP);
}

TEST(ScanSessionMessages, SightingCarriesAFullRawPayload)
{
    EventScanSighting evt;
    EXPECT_EQ(evt.getType(), EVENT_SCAN_SIGHTING);
    EXPECT_EQ(evt.advLen, 0u);

    evt.addrType = 0x01;
    const uint8_t addr[6] = { 1, 2, 3, 4, 5, 6 };
    std::memcpy(evt.addr, addr, sizeof(addr));
    evt.rssi = -63;
    evt.advLen = kMaxScanAdvLen;
    for (uint8_t i = 0; i < kMaxScanAdvLen; ++i) {
        evt.adv[i] = static_cast<uint8_t>(0xA0 + i);
    }

    EXPECT_EQ(evt.addrType, 0x01);
    EXPECT_EQ(std::memcmp(evt.addr, addr, sizeof(addr)), 0);
    EXPECT_EQ(evt.rssi, -63);
    EXPECT_EQ(evt.advLen, 31u);
    EXPECT_EQ(evt.adv[0], 0xA0u);
    EXPECT_EQ(evt.adv[30], 0xBEu);
}

TEST(ScanSessionMessages, EndedDefaultsToStopped)
{
    EventScanEnded evt;
    EXPECT_EQ(evt.getType(), EVENT_SCAN_ENDED);
    EXPECT_EQ(evt.reason, static_cast<uint8_t>(EndReason::STOPPED));
}

TEST(ScanSessionMessages, PayloadSizesAreStable)
{
    // MessageBase is 40 bytes on a 64-bit host and 32 on the watch; the payload
    // before 4-byte rounding is what must not drift.
    EXPECT_EQ(sizeof(RequestScanStart)  - sizeof(SDK::MessageBase), 20u);
    EXPECT_EQ(sizeof(RequestScanStop)   - sizeof(SDK::MessageBase),  0u);
    EXPECT_EQ(sizeof(EventScanSighting) - sizeof(SDK::MessageBase), 40u);
    EXPECT_EQ(sizeof(EventScanEnded)    - sizeof(SDK::MessageBase),  4u);

    // The watchdog drop limit on the watch.
    EXPECT_LE(sizeof(RequestScanStart), 256u);
    EXPECT_LE(sizeof(EventScanSighting), 256u);
}

TEST(ScanSessionMessages, FlagsAndEndReasonsHaveStableValues)
{
    EXPECT_EQ(static_cast<uint8_t>(ACCEPT_ALL), 0x01u);
    EXPECT_EQ(static_cast<uint8_t>(EndReason::STOPPED),   0u);
    EXPECT_EQ(static_cast<uint8_t>(EndReason::ELAPSED),   1u);
    EXPECT_EQ(static_cast<uint8_t>(EndReason::PREEMPTED), 2u);
    EXPECT_EQ(static_cast<uint8_t>(EndReason::FAILED),    3u);
}
