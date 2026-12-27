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

TEST(CustomBuzzerConfigTest, PartialConfigPreservesDisabledCategories)
{
    static constexpr const char kButtonsOnly[] =
        "{\"version\":1,"
        "\"buttons\":{\"en\":true,\"notes\":[{\"t\":40,\"l\":2,\"f\":4000}]}}";

    CustomBuzzerStore store{};
    ASSERT_TRUE(parseCustomBuzzerJson(kButtonsOnly, std::strlen(kButtonsOnly), store));

    bool soundButtons  = false;
    bool soundMsgCalls = false;
    bool soundAlerts   = false;

    EXPECT_TRUE(syncCustomBuzzerToLocalSound(store, soundButtons, soundMsgCalls, soundAlerts));
    EXPECT_TRUE(soundButtons);
    EXPECT_FALSE(soundMsgCalls);
    EXPECT_FALSE(soundAlerts);

    // Partial config disabling only messages must not turn off shared msgCalls
    // when calls was not configured.
    static constexpr const char kMessagesOffOnly[] =
        "{\"version\":1,\"messages\":{\"en\":false,\"notes\":[]}}";
    ASSERT_TRUE(parseCustomBuzzerJson(kMessagesOffOnly, std::strlen(kMessagesOffOnly), store));

    soundMsgCalls = true;
    EXPECT_FALSE(syncCustomBuzzerToLocalSound(store, soundButtons, soundMsgCalls, soundAlerts));
    EXPECT_TRUE(soundMsgCalls);
}

TEST(CustomBuzzerConfigTest, RejectsNumericNarrowingAndMalformedProfilesCleanly)
{
    // Level 256 would narrow to 0; freq 65536 would narrow to 0; negative/string
    // durations and non-boolean "en" must fall back to UseDefault instead of muting.
    static constexpr const char kJson[] =
        "{\"version\":1,"
        "\"buttons\":{\"en\":true,\"notes\":[{\"t\":40,\"l\":256,\"f\":4000}]},"
        "\"alerts\":{\"en\":\"false\",\"notes\":[{\"t\":80,\"l\":3,\"f\":5000}]},"
        "\"messages\":{\"en\":true,\"notes\":[{\"t\":70,\"l\":3,\"f\":65536}]},"
        "\"calls\":{\"en\":true,\"notes\":[{\"t\":100,\"l\":3,\"f\":4500}]}}";

    CustomBuzzerStore store{};
    ASSERT_TRUE(parseCustomBuzzerJson(kJson, std::strlen(kJson), store));

    Interface::IBuzzer::Note notes[Interface::IBuzzer::skMaxNotes] {};
    uint8_t count = 0;

    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Buttons, notes, count),
              CustomBuzzerResolve::UseDefault);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Alerts, notes, count),
              CustomBuzzerResolve::UseDefault);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Messages, notes, count),
              CustomBuzzerResolve::UseDefault);
    // Valid sibling profile still loads cleanly.
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Calls, notes, count),
              CustomBuzzerResolve::PlayCustom);
    ASSERT_EQ(count, 1u);
    EXPECT_EQ(notes[0].frequency, 4500u);

    // Malformed profiles must not flip local sound flags.
    bool soundButtons  = true;
    bool soundMsgCalls = false;
    bool soundAlerts   = true;
    EXPECT_TRUE(syncCustomBuzzerToLocalSound(store, soundButtons, soundMsgCalls, soundAlerts));
    EXPECT_TRUE(soundButtons);
    EXPECT_TRUE(soundAlerts);
    EXPECT_TRUE(soundMsgCalls);

    // Enabled profile with only silent notes falls back to UseDefault (never silently mutes).
    static constexpr const char kAllSilent[] =
        "{\"alerts\":{\"en\":true,\"notes\":[{\"t\":100,\"l\":0,\"f\":0}]}}";
    ASSERT_TRUE(parseCustomBuzzerJson(kAllSilent, std::strlen(kAllSilent), store));
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Alerts, notes, count),
              CustomBuzzerResolve::UseDefault);

    // Non-object top-level JSON rejected.
    EXPECT_FALSE(parseCustomBuzzerJson("[]", 2, store));
    EXPECT_FALSE(parseCustomBuzzerJson("\"hello\"", 7, store));
}

TEST(CustomBuzzerConfigTest, MatchesCanonicalAndNonCanonicalSharedPaths)
{
    EXPECT_TRUE(isCustomBuzzerSharedPath("../SharedData/chimelab.json"));
    EXPECT_TRUE(isCustomBuzzerSharedPath("../SharedData/CHIMELAB.JSON"));
    EXPECT_TRUE(isCustomBuzzerSharedPath("../SharedData//chimelab.json"));
    EXPECT_TRUE(isCustomBuzzerSharedPath("../SharedData/./chimelab.json"));
    EXPECT_TRUE(isCustomBuzzerSharedPath("./../SharedData/chimelab.json"));
    EXPECT_TRUE(isCustomBuzzerSharedPath("../shareddata/chimelab.bak"));
    EXPECT_TRUE(isCustomBuzzerSharedPath("../SharedData/CHIMELAB.BAK"));

    EXPECT_FALSE(isCustomBuzzerSharedPath(nullptr));
    EXPECT_FALSE(isCustomBuzzerSharedPath(""));
    EXPECT_FALSE(isCustomBuzzerSharedPath("chimelab.json"));
    EXPECT_FALSE(isCustomBuzzerSharedPath("../SharedData/chimelab.tmp"));
    EXPECT_FALSE(isCustomBuzzerSharedPath("../SharedData/sub/chimelab.json"));
    EXPECT_FALSE(isCustomBuzzerSharedPath("../../SharedData/chimelab.json"));
}

TEST(CustomBuzzerConfigTest, NativeSoundToggleEditsOverrideStaleMutedProfiles)
{
    // Unloaded store remains unloaded (stock kernel behavior).
    CustomBuzzerStore unloaded{};
    applyLocalSoundEditToCustomBuzzer(unloaded,
                                      kCustomBuzzerSoundButtons | kCustomBuzzerSoundAlerts,
                                      true, true, false);
    EXPECT_FALSE(unloaded.loaded);

    static constexpr const char kJson[] =
        "{\"version\":1,"
        "\"buttons\":{\"en\":false,\"notes\":[{\"t\":45,\"l\":2,\"f\":4200}]},"
        "\"alerts\":{\"en\":true,\"notes\":[{\"t\":80,\"l\":3,\"f\":5000}]},"
        "\"messages\":{\"en\":false,\"notes\":[{\"t\":70,\"l\":3,\"f\":4000}]},"
        "\"calls\":{\"en\":true,\"notes\":[{\"t\":120,\"l\":3,\"f\":5500}]}}";

    CustomBuzzerStore store{};
    ASSERT_TRUE(parseCustomBuzzerJson(kJson, std::strlen(kJson), store));

    Interface::IBuzzer::Note notes[Interface::IBuzzer::skMaxNotes] {};
    uint8_t count = 0;

    // User toggles Buttons ON and Alerts OFF in Settings > Sounds without
    // touching Msg & Calls: Buttons unmutes, Alerts mutes, and the split
    // Messages=Muted / Calls=PlayCustom configuration stays intact.
    applyLocalSoundEditToCustomBuzzer(store,
                                      kCustomBuzzerSoundButtons | kCustomBuzzerSoundAlerts,
                                      true, true, false);

    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Buttons, notes, count),
              CustomBuzzerResolve::PlayCustom);
    EXPECT_EQ(count, 1u);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Alerts, notes, count),
              CustomBuzzerResolve::Muted);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Messages, notes, count),
              CustomBuzzerResolve::Muted);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Calls, notes, count),
              CustomBuzzerResolve::PlayCustom);

    // User explicitly toggles Msg & Calls OFF, then back ON: both unmute.
    applyLocalSoundEditToCustomBuzzer(store, kCustomBuzzerSoundMsgCalls,
                                      true, false, false);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Calls, notes, count),
              CustomBuzzerResolve::Muted);

    applyLocalSoundEditToCustomBuzzer(store, kCustomBuzzerSoundMsgCalls,
                                      true, true, false);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Messages, notes, count),
              CustomBuzzerResolve::PlayCustom);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Calls, notes, count),
              CustomBuzzerResolve::PlayCustom);
}

TEST(CustomBuzzerConfigTest, BootReconcilePreservesSplitMsgCallsAndHonorsUserToggles)
{
    static constexpr const char kSplitJson[] =
        "{\"version\":1,"
        "\"buttons\":{\"en\":false,\"notes\":[{\"t\":45,\"l\":2,\"f\":4200}]},"
        "\"alerts\":{\"notes\":[{\"t\":80,\"l\":3,\"f\":5000}]},"
        "\"messages\":{\"en\":false,\"notes\":[{\"t\":70,\"l\":3,\"f\":4000}]},"
        "\"calls\":{\"en\":true,\"notes\":[{\"t\":120,\"l\":3,\"f\":5500}]}}";

    CustomBuzzerStore store{};
    ASSERT_TRUE(parseCustomBuzzerJson(kSplitJson, std::strlen(kSplitJson), store));

    // Persisted local_settings.json has Buttons=true (user turned Buttons ON in
    // Settings > Sounds), MsgCalls=true, Alerts=false (factory default, while
    // alerts omitted "en" in JSON).
    reconcileCustomBuzzerWithLocalSound(store, true, true, false);

    Interface::IBuzzer::Note notes[Interface::IBuzzer::skMaxNotes] {};
    uint8_t count = 0;

    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Buttons, notes, count),
              CustomBuzzerResolve::PlayCustom);
    // Alerts had no "en" field in JSON, so default sound.alerts=false does not mute it.
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Alerts, notes, count),
              CustomBuzzerResolve::PlayCustom);
    // Split Messages=false / Calls=true is preserved across reboot.
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Messages, notes, count),
              CustomBuzzerResolve::Muted);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Calls, notes, count),
              CustomBuzzerResolve::PlayCustom);

    // When both Messages and Calls were disabled in JSON, but local_settings.json
    // has sound.msgCalls=true (user turned Msg & Calls ON), both unmute on boot.
    static constexpr const char kBothMsgCallsOff[] =
        "{\"messages\":{\"en\":false,\"notes\":[{\"t\":70,\"l\":3,\"f\":4000}]},"
        "\"calls\":{\"en\":false,\"notes\":[{\"t\":120,\"l\":3,\"f\":5500}]}}";
    ASSERT_TRUE(parseCustomBuzzerJson(kBothMsgCallsOff, std::strlen(kBothMsgCallsOff), store));
    reconcileCustomBuzzerWithLocalSound(store, false, true, false);

    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Messages, notes, count),
              CustomBuzzerResolve::PlayCustom);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Calls, notes, count),
              CustomBuzzerResolve::PlayCustom);
}

TEST(CustomBuzzerConfigTest, EnablingSilentDisabledProfileFallsBackToDefault)
{
    static constexpr const char kSilentDisabled[] =
        "{\"buttons\":{\"en\":false,\"notes\":[{\"t\":100,\"l\":0,\"f\":0}]},"
        "\"alerts\":{\"en\":false,\"notes\":[{\"t\":120,\"l\":0,\"f\":0}]}}";

    CustomBuzzerStore store{};
    ASSERT_TRUE(parseCustomBuzzerJson(kSilentDisabled, std::strlen(kSilentDisabled), store));

    Interface::IBuzzer::Note notes[Interface::IBuzzer::skMaxNotes] {};
    uint8_t count = 9;

    // While disabled, profiles remain Muted.
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Buttons, notes, count),
              CustomBuzzerResolve::Muted);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Alerts, notes, count),
              CustomBuzzerResolve::Muted);

    // Enabling via live toggle edit or boot/MSD reconcile falls back to UseDefault
    // rather than playing an all-silent note array.
    applyLocalSoundEditToCustomBuzzer(store, kCustomBuzzerSoundButtons, true, false, false);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Buttons, notes, count),
              CustomBuzzerResolve::UseDefault);
    EXPECT_EQ(count, 0u);

    reconcileCustomBuzzerWithLocalSound(store, true, false, true, kCustomBuzzerSoundAlerts);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Alerts, notes, count),
              CustomBuzzerResolve::UseDefault);
    EXPECT_EQ(count, 0u);
}

TEST(CustomBuzzerConfigTest, SoundOverrideMaskPreservesExplicitMsgCallsEditAcrossReload)
{
    static constexpr const char kSplitJson[] =
        "{\"messages\":{\"en\":false,\"notes\":[{\"t\":70,\"l\":3,\"f\":4000}]},"
        "\"calls\":{\"en\":true,\"notes\":[{\"t\":120,\"l\":3,\"f\":5500}]}}";

    CustomBuzzerStore store{};
    ASSERT_TRUE(parseCustomBuzzerJson(kSplitJson, std::strlen(kSplitJson), store));

    Interface::IBuzzer::Note notes[Interface::IBuzzer::skMaxNotes] {};
    uint8_t count = 0;

    // Without override mask, original Messages=Muted / Calls=PlayCustom split holds.
    reconcileCustomBuzzerWithLocalSound(store, false, true, false, 0);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Messages, notes, count),
              CustomBuzzerResolve::Muted);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Calls, notes, count),
              CustomBuzzerResolve::PlayCustom);

    // With explicit Msg & Calls override mask set (after OFF -> ON in Settings > Sounds),
    // both Messages and Calls stay enabled across reload.
    ASSERT_TRUE(parseCustomBuzzerJson(kSplitJson, std::strlen(kSplitJson), store));
    reconcileCustomBuzzerWithLocalSound(store, false, true, false, kCustomBuzzerSoundMsgCalls);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Messages, notes, count),
              CustomBuzzerResolve::PlayCustom);
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Calls, notes, count),
              CustomBuzzerResolve::PlayCustom);
}
