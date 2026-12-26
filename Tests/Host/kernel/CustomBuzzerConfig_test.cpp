#include <gtest/gtest.h>

#include <cstring>

#include "Components/Settings/CustomBuzzerConfig.hpp"

using namespace Settings;

TEST(CustomBuzzerConfigTest, UnloadedStoreFallsBackToDefault)
{
    CustomBuzzerStore store{};
    Interface::IBuzzer::Note notes[Interface::IBuzzer::skMaxNotes] {};
    uint8_t count = 99;

    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Buttons, notes, count),
              CustomBuzzerResolve::UseDefault);
    EXPECT_EQ(count, 0u);
}

TEST(CustomBuzzerConfigTest, ParsesAllFourProfilesFromSharedDataJson)
{
    static constexpr const char kJson[] =
        "{\"version\":1,"
        "\"buttons\":{\"en\":true,\"notes\":[{\"t\":45,\"l\":2,\"f\":4200}]},"
        "\"alerts\":{\"en\":false,\"notes\":[{\"t\":80,\"l\":3,\"f\":5000}]},"
        "\"messages\":{\"en\":true,\"notes\":["
            "{\"t\":70,\"l\":3,\"f\":4000},"
            "{\"t\":60,\"l\":0,\"f\":0},"
            "{\"t\":90,\"l\":3,\"f\":6500}]},"
        "\"calls\":{\"en\":true,\"notes\":["
            "{\"t\":120,\"l\":3,\"f\":5500},"
            "{\"t\":80,\"l\":0,\"f\":0},"
            "{\"t\":120,\"l\":3,\"f\":7500}]}}";

    CustomBuzzerStore store{};
    ASSERT_TRUE(parseCustomBuzzerJson(kJson, std::strlen(kJson), store));
    EXPECT_TRUE(store.loaded);

    Interface::IBuzzer::Note notes[Interface::IBuzzer::skMaxNotes] {};
    uint8_t count = 0;

    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Buttons, notes, count),
              CustomBuzzerResolve::PlayCustom);
    ASSERT_EQ(count, 1u);
    EXPECT_EQ(notes[0].time, 45u);
    EXPECT_EQ(notes[0].level, 2u);
    EXPECT_EQ(notes[0].frequency, 4200u);

    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Alerts, notes, count),
              CustomBuzzerResolve::Muted);
    EXPECT_EQ(count, 0u);

    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Messages, notes, count),
              CustomBuzzerResolve::PlayCustom);
    ASSERT_EQ(count, 3u);
    EXPECT_EQ(notes[0].frequency, 4000u);
    EXPECT_EQ(notes[1].level, 0u);
    EXPECT_EQ(notes[1].frequency, 0u);
    EXPECT_EQ(notes[2].frequency, 6500u);

    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Calls, notes, count),
              CustomBuzzerResolve::PlayCustom);
    ASSERT_EQ(count, 3u);
    EXPECT_EQ(notes[0].frequency, 5500u);
    EXPECT_EQ(notes[2].frequency, 7500u);
}

TEST(CustomBuzzerConfigTest, RejectsInvalidJson)
{
    CustomBuzzerStore store{};
    EXPECT_FALSE(parseCustomBuzzerJson("{broken", 7, store));
    EXPECT_FALSE(store.loaded);
}

TEST(CustomBuzzerConfigTest, SyncsEnabledProfilesToLocalSoundFlags)
{
    static constexpr const char kJson[] =
        "{\"version\":1,"
        "\"buttons\":{\"en\":true,\"notes\":[{\"t\":40,\"l\":2,\"f\":4000}]},"
        "\"alerts\":{\"en\":false,\"notes\":[{\"t\":80,\"l\":3,\"f\":5000}]},"
        "\"messages\":{\"en\":false,\"notes\":[{\"t\":70,\"l\":3,\"f\":4000}]},"
        "\"calls\":{\"en\":true,\"notes\":[{\"t\":100,\"l\":3,\"f\":4500}]}}";

    CustomBuzzerStore store{};
    ASSERT_TRUE(parseCustomBuzzerJson(kJson, std::strlen(kJson), store));

    bool soundButtons  = false;
    bool soundMsgCalls = false;
    bool soundAlerts   = true;

    EXPECT_TRUE(syncCustomBuzzerToLocalSound(store, soundButtons, soundMsgCalls, soundAlerts));
    EXPECT_TRUE(soundButtons);
    EXPECT_TRUE(soundMsgCalls);
    EXPECT_FALSE(soundAlerts);

    EXPECT_FALSE(syncCustomBuzzerToLocalSound(store, soundButtons, soundMsgCalls, soundAlerts));

    CustomBuzzerStore empty{};
    EXPECT_FALSE(syncCustomBuzzerToLocalSound(empty, soundButtons, soundMsgCalls, soundAlerts));
}
