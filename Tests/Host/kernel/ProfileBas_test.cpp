/**
 * Host unit tests for Ble::ProfileBas -- the Battery Service (0x180F / 0x2A19)
 * profile that reads an e-bike's state of charge -- and for Ble::ProfileSwitch,
 * which lets it share the one accessory link with the heart-rate strap.
 */

#include <array>
#include <cstdint>

#include <gtest/gtest.h>

#include "Components/External/BLE/Accessory/AccessoryProfiles.hpp"

namespace {

using Ble::AccessorySample;
using Ble::ProfileBas;

// A char-by-uuid declaration value: properties | valueHandle(LE) | uuid16(LE).
std::array<uint8_t, 5> declValue(uint8_t props, uint16_t valueHandle, uint16_t uuid16)
{
    return { props,
             static_cast<uint8_t>(valueHandle & 0xFF),
             static_cast<uint8_t>(valueHandle >> 8),
             static_cast<uint8_t>(uuid16 & 0xFF),
             static_cast<uint8_t>(uuid16 >> 8) };
}

constexpr uint8_t kRead   = 0x02;
constexpr uint8_t kNotify = 0x10;

} // namespace

TEST(ProfileBas, UsesBatteryServiceUuids)
{
    ProfileBas p;
    EXPECT_EQ(p.serviceUuid(), 0x180F);
    EXPECT_EQ(p.characteristicUuid(), 0x2A19);
    EXPECT_EQ(p.advertisedCompanyId(), 0);
    EXPECT_EQ(p.valueHandle(), 0);
    EXPECT_EQ(p.cccdHandle(), 0);
}

TEST(ProfileBas, CarriesTheCompanyIdItIsGiven)
{
    ProfileBas p { ProfileBas::kCompanyShimano };
    EXPECT_EQ(p.advertisedCompanyId(), 0x044A);
}

TEST(ProfileBas, DiscoveryRecordsHandlesAndNotify)
{
    // nRF Connect on an EP801 shows Battery Level as "Read, Notify".
    ProfileBas p;
    auto v = declValue(kRead | kNotify, 0x0031, 0x2A19);
    EXPECT_TRUE(p.onCharByUuidResp(0x0030, v.data(), static_cast<uint8_t>(v.size())));
    EXPECT_EQ(p.valueHandle(), 0x0031);
    EXPECT_EQ(p.cccdHandle(), 0x0032);
    EXPECT_TRUE(p.canNotify());
}

TEST(ProfileBas, DiscoveryNotesAReadOnlyLevel)
{
    ProfileBas p;
    auto v = declValue(kRead, 0x0031, 0x2A19);
    EXPECT_TRUE(p.onCharByUuidResp(0x0030, v.data(), static_cast<uint8_t>(v.size())));
    EXPECT_FALSE(p.canNotify());
}

TEST(ProfileBas, DiscoveryRejectsOtherCharacteristicsAndShortData)
{
    ProfileBas p;
    auto other = declValue(kNotify, 0x0031, 0x2A37);
    EXPECT_FALSE(p.onCharByUuidResp(0x0030, other.data(), static_cast<uint8_t>(other.size())));
    EXPECT_EQ(p.valueHandle(), 0);

    const uint8_t shortVal[4] = { kNotify, 0x31, 0x00, 0x19 };
    EXPECT_FALSE(p.onCharByUuidResp(0x0030, shortVal, sizeof(shortVal)));
    EXPECT_FALSE(p.onCharByUuidResp(0x0030, nullptr, 5));
    EXPECT_EQ(p.valueHandle(), 0);
}

TEST(ProfileBas, DecodesAPercentage)
{
    ProfileBas p;
    auto v = declValue(kNotify, 0x0031, 0x2A19);
    ASSERT_TRUE(p.onCharByUuidResp(0x0030, v.data(), static_cast<uint8_t>(v.size())));

    const uint8_t level[] = { 75 };
    AccessorySample s;
    ASSERT_TRUE(p.parseNotification(0x0031, level, sizeof(level), s));
    EXPECT_EQ(s.kind, AccessorySample::Kind::BatteryLevel);
    EXPECT_EQ(s.value, 75);
    EXPECT_EQ(s.trust, 3);
    EXPECT_EQ(s.fields, 0);
}

TEST(ProfileBas, AcceptsTheEnds)
{
    ProfileBas p;
    AccessorySample s;
    const uint8_t empty[] = { 0 };
    ASSERT_TRUE(p.parseNotification(0x0031, empty, sizeof(empty), s));
    EXPECT_EQ(s.value, 0);
    const uint8_t full[] = { 100 };
    ASSERT_TRUE(p.parseNotification(0x0031, full, sizeof(full), s));
    EXPECT_EQ(s.value, 100);
}

TEST(ProfileBas, RejectsAboveHundredAndEmptyPayloads)
{
    ProfileBas p;
    AccessorySample s;
    const uint8_t over[] = { 101 };
    EXPECT_FALSE(p.parseNotification(0x0031, over, sizeof(over), s));
    EXPECT_FALSE(p.parseNotification(0x0031, over, 0, s));
    EXPECT_FALSE(p.parseNotification(0x0031, nullptr, 1, s));
}

TEST(ProfileBas, IgnoresOtherHandlesOnceDiscovered)
{
    // The bike also notifies on its own services (assist mode, gear); those
    // bytes must not be read as a battery level.
    ProfileBas p;
    auto v = declValue(kNotify, 0x0031, 0x2A19);
    ASSERT_TRUE(p.onCharByUuidResp(0x0030, v.data(), static_cast<uint8_t>(v.size())));

    const uint8_t mode[] = { 2 };
    AccessorySample s;
    EXPECT_FALSE(p.parseNotification(0x0040, mode, sizeof(mode), s));
}

TEST(ProfileBas, ResetForgetsHandles)
{
    ProfileBas p;
    auto v = declValue(kNotify, 0x0031, 0x2A19);
    ASSERT_TRUE(p.onCharByUuidResp(0x0030, v.data(), static_cast<uint8_t>(v.size())));
    p.reset();
    EXPECT_EQ(p.valueHandle(), 0);
    EXPECT_EQ(p.cccdHandle(), 0);
    EXPECT_FALSE(p.canNotify());
}

// --- ProfileSwitch ----------------------------------------------------------

TEST(ProfileSwitch, StartsOnTheHeartRateStrap)
{
    Ble::AccessoryProfiles profiles;
    EXPECT_TRUE(profiles.active.isSelected(profiles.hrs));
    EXPECT_EQ(profiles.active.serviceUuid(), 0x180D);
    EXPECT_EQ(profiles.active.advertisedCompanyId(), 0);
    EXPECT_EQ(Ble::AccessoryProfiles::instance(), &profiles);
}

TEST(ProfileSwitch, ForwardsToTheSelectedProfile)
{
    Ble::AccessoryProfiles profiles;
    profiles.active.select(profiles.ebike);
    EXPECT_EQ(profiles.active.serviceUuid(), 0x180F);
    EXPECT_EQ(profiles.active.characteristicUuid(), 0x2A19);
    EXPECT_EQ(profiles.active.advertisedCompanyId(), 0x044A);

    auto v = declValue(kNotify, 0x0031, 0x2A19);
    ASSERT_TRUE(profiles.active.onCharByUuidResp(0x0030, v.data(), static_cast<uint8_t>(v.size())));
    EXPECT_EQ(profiles.active.valueHandle(), 0x0031);
    EXPECT_EQ(profiles.ebike.valueHandle(), 0x0031);

    const uint8_t level[] = { 42 };
    AccessorySample s;
    ASSERT_TRUE(profiles.active.parseNotification(0x0031, level, sizeof(level), s));
    EXPECT_EQ(s.kind, AccessorySample::Kind::BatteryLevel);
    EXPECT_EQ(s.value, 42);
}

TEST(ProfileSwitch, SwitchingForgetsTheOldPeersHandles)
{
    Ble::AccessoryProfiles profiles;
    profiles.active.select(profiles.ebike);
    auto v = declValue(kNotify, 0x0031, 0x2A19);
    ASSERT_TRUE(profiles.active.onCharByUuidResp(0x0030, v.data(), static_cast<uint8_t>(v.size())));

    profiles.active.select(profiles.hrs);
    EXPECT_EQ(profiles.ebike.valueHandle(), 0);
    EXPECT_EQ(profiles.active.valueHandle(), 0);
    EXPECT_EQ(profiles.active.serviceUuid(), 0x180D);
}

TEST(ProfileSwitch, InstanceIsClearedOnDestruction)
{
    {
        Ble::AccessoryProfiles profiles;
        ASSERT_NE(Ble::AccessoryProfiles::instance(), nullptr);
    }
    EXPECT_EQ(Ble::AccessoryProfiles::instance(), nullptr);
}
