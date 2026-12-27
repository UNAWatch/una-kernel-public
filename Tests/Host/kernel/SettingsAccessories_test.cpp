// accessories.json: the e-bike switch and the remembered e-bike, added in v3,
// beside the straps that v2 files already hold.

#include "Settings/SettingsAccessories.hpp"

#include <gtest/gtest.h>

#include <string>

#include "main.h"  // The fake's: SETTINGS_ACCESSORIES_FILE_FULL_PATH

namespace {

class SettingsAccessoriesFile : public ::testing::Test {
protected:
    void SetUp() override
    {
        FS::FakeVolume::Reset();
        manager().setDefault();
    }
    void TearDown() override { FS::FakeVolume::Reset(); }

    static Settings::Accessories &manager() { return Settings::Accessories::GetInstance(); }
    static std::string &file() { return FS::FakeVolume::files[SETTINGS_ACCESSORIES_FILE_FULL_PATH]; }

    static WatchSettingsAccessories loaded(const std::string &json)
    {
        file() = json;
        EXPECT_TRUE(manager().load());
        return manager().getSettings();
    }
};

RememberedAccessory entry(const char *kind, const char *addr, const char *name)
{
    RememberedAccessory a {};
    a.kind = kind;
    a.addrType = 0;
    a.addr = addr;
    a.name = name;
    a.encrypted = false;
    return a;
}

}  // namespace

TEST_F(SettingsAccessoriesFile, EbikeIsOffByDefault)
{
    const WatchSettingsAccessories s = manager().getSettings();
    EXPECT_FALSE(s.ebike);
    EXPECT_EQ(s.findEbike(), nullptr);
}

TEST_F(SettingsAccessoriesFile, VersionTwoFileLoadsWithTheEbikeOff)
{
    const WatchSettingsAccessories s = loaded(
        R"({"version":2,"mode":1,"accessories":[)"
        R"({"kind":"hrm","addrType":1,"addr":"AA:BB:CC:DD:EE:FF","name":"H10","encrypted":false}]})");
    EXPECT_FALSE(s.ebike);
    EXPECT_EQ(s.mode, WatchSettingsAccessories::Mode::ExternalAndWrist);
    ASSERT_EQ(s.accessories.size(), 1u);
    EXPECT_TRUE(s.accessories[0].isHrm());
    EXPECT_EQ(s.findEbike(), nullptr);
}

TEST_F(SettingsAccessoriesFile, EbikeSurvivesARestart)
{
    WatchSettingsAccessories s = manager().getSettings();
    s.ebike = true;
    s.accessories.push_back(entry("hrm", "AA:BB:CC:DD:EE:FF", "H10"));
    s.accessories.push_back(entry("ebike", "C3:FC:37:79:B7:C2", "EkanoAL 4DB"));
    ASSERT_TRUE(manager().saveSettings(s));
    EXPECT_NE(file().find("\"ebike\":true"), std::string::npos) << file();
    EXPECT_NE(file().find("\"kind\":\"ebike\""), std::string::npos) << file();

    const WatchSettingsAccessories back = loaded(file());
    EXPECT_TRUE(back.ebike);
    ASSERT_NE(back.findEbike(), nullptr);
    EXPECT_EQ(back.findEbike()->addr, "C3:FC:37:79:B7:C2");
    EXPECT_EQ(back.findEbike()->name, "EkanoAL 4DB");
    EXPECT_EQ(back.version, WatchSettingsAccessories::kVersion);
    EXPECT_TRUE(back == s);
}

TEST_F(SettingsAccessoriesFile, EntryWithoutKindIsAStrap)
{
    const WatchSettingsAccessories s = loaded(
        R"({"version":1,"enabled":true,"accessories":[{"addr":"AA:BB:CC:DD:EE:FF","name":"Old"}]})");
    ASSERT_EQ(s.accessories.size(), 1u);
    EXPECT_TRUE(s.accessories[0].isHrm());
    EXPECT_FALSE(s.accessories[0].isEbike());
}

TEST_F(SettingsAccessoriesFile, SwitchAloneIsNotABike)
{
    // The switch can be on with the bike forgotten; nothing to connect then.
    const WatchSettingsAccessories s = loaded(R"({"version":3,"mode":0,"ebike":true,"accessories":[]})");
    EXPECT_TRUE(s.ebike);
    EXPECT_EQ(s.findEbike(), nullptr);
}
