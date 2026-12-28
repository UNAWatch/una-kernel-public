#include <gtest/gtest.h>

#include <cstring>
#include <vector>

#include "Components/Settings/CustomBuzzerConfig.hpp"
#include "SDK/JSON/JsonStreamWriter.hpp"
#include "SDK/Messages/CommandMessages.hpp"

using namespace Settings;

static_assert(Interface::IBuzzer::skMaxNotes == 10,
              "Upstream IBuzzer::skMaxNotes ABI must stay at 10");
static_assert(Settings::kMaxCustomNotes == 32,
              "Custom buzzer limit must be 32 notes");
static_assert(Settings::kMaxCustomJsonBytes == 4096,
              "Custom buzzer JSON read buffer must be 4096 bytes");

TEST(CustomBuzzerConfigTest, UnloadedStoreFallsBackToDefault)
{
    CustomBuzzerStore store{};
    Interface::IBuzzer::Note notes[Settings::kMaxCustomNotes] {};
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

    Interface::IBuzzer::Note notes[Settings::kMaxCustomNotes] {};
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

    Interface::IBuzzer::Note notes[Settings::kMaxCustomNotes] {};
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

    Interface::IBuzzer::Note notes[Settings::kMaxCustomNotes] {};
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

    Interface::IBuzzer::Note notes[Settings::kMaxCustomNotes] {};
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

    Interface::IBuzzer::Note notes[Settings::kMaxCustomNotes] {};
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

    Interface::IBuzzer::Note notes[Settings::kMaxCustomNotes] {};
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

TEST(CustomBuzzerConfigTest, SerializesAndParses32NoteProfilesWithinJsonBuffer)
{
    // Serialize a full 4-profile ChimeLab config where all 4 profiles carry
    // 32 notes with realistic wide values and confirm it fits inside the
    // 4096-byte kernel read buffer and round-trips cleanly.
    char jsonBuf[Settings::kMaxCustomJsonBytes] {};
    SDK::JsonStreamWriter w(jsonBuf, sizeof(jsonBuf));
    w.startMap();
    w.add("version", static_cast<uint32_t>(1));
    w.add("preset", "R2-D2");

    static constexpr const char* kKeys[4] = { "buttons", "alerts", "messages", "calls" };
    for (uint8_t p = 0; p < 4; ++p) {
        w.startMap(kKeys[p]);
        w.add("en", true);
        w.add("rec", true);
        w.add("vol", static_cast<uint8_t>(3));
        w.add("hz", static_cast<uint16_t>(1000));
        w.add("cnt", static_cast<uint8_t>(1));
        w.add("dur", static_cast<uint16_t>(100));
        w.add("gap", static_cast<uint16_t>(60));
        w.startArray("notes");
        for (uint8_t n = 0; n < Settings::kMaxCustomNotes; ++n) {
            w.startMap();
            w.add("t", static_cast<uint16_t>(40 + n * 10));
            const uint8_t lvl = (n == 15) ? 0u : static_cast<uint8_t>((n % 3) + 1);
            w.add("l", lvl);
            w.add("f", lvl > 0 ? static_cast<uint16_t>(860 + n * 10) : static_cast<uint16_t>(0));
            w.endMap();
        }
        w.endArray();
        w.endMap();
    }
    w.endMap();

    ASSERT_FALSE(w.isError());
    const size_t jsonLen = std::strlen(jsonBuf);
    ASSERT_GT(jsonLen, 0u);
    ASSERT_LT(jsonLen, Settings::kMaxCustomJsonBytes);

    CustomBuzzerStore store{};
    ASSERT_TRUE(parseCustomBuzzerJson(jsonBuf, jsonLen, store));
    EXPECT_TRUE(store.loaded);

    for (uint8_t p = 0; p < 4; ++p) {
        Interface::IBuzzer::Note resolved[Settings::kMaxCustomNotes] {};
        uint8_t count = 0;
        EXPECT_EQ(resolveCustomBuzzerPattern(
                      store, static_cast<CustomBuzzerProfile>(p), resolved, count),
                  CustomBuzzerResolve::PlayCustom);
        ASSERT_EQ(count, Settings::kMaxCustomNotes);
        for (uint8_t n = 0; n < Settings::kMaxCustomNotes; ++n) {
            const uint8_t expectedLvl = (n == 15) ? 0u : static_cast<uint8_t>((n % 3) + 1);
            EXPECT_EQ(resolved[n].time, static_cast<uint32_t>(40 + n * 10));
            EXPECT_EQ(resolved[n].level, expectedLvl);
            EXPECT_EQ(resolved[n].frequency,
                      expectedLvl > 0 ? static_cast<uint16_t>(860 + n * 10) : 0u);
        }
    }
}

TEST(CustomBuzzerConfigTest, Rejects33NoteProfileWhileKeepingValidSiblings)
{
    char jsonBuf[Settings::kMaxCustomJsonBytes] {};
    SDK::JsonStreamWriter w(jsonBuf, sizeof(jsonBuf));
    w.startMap();
    w.startMap("alerts");
    w.add("en", true);
    w.startArray("notes");
    for (uint8_t n = 0; n < Settings::kMaxCustomNotes + 1; ++n) {
        w.startMap();
        w.add("t", static_cast<uint16_t>(50));
        w.add("l", static_cast<uint8_t>(3));
        w.add("f", static_cast<uint16_t>(1000 + n * 10));
        w.endMap();
    }
    w.endArray();
    w.endMap();
    w.startMap("buttons");
    w.add("en", true);
    w.startArray("notes");
    w.startMap();
    w.add("t", static_cast<uint16_t>(40));
    w.add("l", static_cast<uint8_t>(2));
    w.add("f", static_cast<uint16_t>(3200));
    w.endMap();
    w.endArray();
    w.endMap();
    w.endMap();
    ASSERT_FALSE(w.isError());

    CustomBuzzerStore store{};
    ASSERT_TRUE(parseCustomBuzzerJson(jsonBuf, std::strlen(jsonBuf), store));

    Interface::IBuzzer::Note notes[Settings::kMaxCustomNotes] {};
    uint8_t count = 0;
    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Alerts, notes, count),
              CustomBuzzerResolve::UseDefault);
    EXPECT_EQ(count, 0u);

    EXPECT_EQ(resolveCustomBuzzerPattern(store, CustomBuzzerProfile::Buttons, notes, count),
              CustomBuzzerResolve::PlayCustom);
    ASSERT_EQ(count, 1u);
    EXPECT_EQ(notes[0].frequency, 3200u);
}

TEST(CustomBuzzerConfigTest, ChunkedPlaybackSplits32NotesIntoMax10NoteChunks)
{
    Interface::IBuzzer::Note melody[Settings::kMaxCustomNotes] {};
    for (uint8_t i = 0; i < Settings::kMaxCustomNotes; ++i) {
        melody[i].time      = 50u + i;
        melody[i].level     = 3u;
        melody[i].frequency = static_cast<uint16_t>(860u + i * 10u);
    }

    // 32 notes -> 10 + 10 + 10 + 2
    std::vector<uint8_t> chunkSizes;
    std::vector<Interface::IBuzzer::Note> played;
    ASSERT_TRUE(playCustomBuzzerInChunks(
        melody, Settings::kMaxCustomNotes,
        [&](const Interface::IBuzzer::Note* chunk, uint8_t len) -> bool {
            EXPECT_LE(len, static_cast<uint8_t>(Interface::IBuzzer::skMaxNotes));
            chunkSizes.push_back(len);
            for (uint8_t i = 0; i < len; ++i) {
                played.push_back(chunk[i]);
            }
            return true;
        }));
    ASSERT_EQ(chunkSizes.size(), 4u);
    EXPECT_EQ(chunkSizes[0], 10u);
    EXPECT_EQ(chunkSizes[1], 10u);
    EXPECT_EQ(chunkSizes[2], 10u);
    EXPECT_EQ(chunkSizes[3], 2u);
    ASSERT_EQ(played.size(), Settings::kMaxCustomNotes);
    for (uint8_t i = 0; i < Settings::kMaxCustomNotes; ++i) {
        EXPECT_EQ(played[i].time, melody[i].time);
        EXPECT_EQ(played[i].level, melody[i].level);
        EXPECT_EQ(played[i].frequency, melody[i].frequency);
    }

    // Exact multiple of skMaxNotes (20 -> 10 + 10)
    chunkSizes.clear();
    ASSERT_TRUE(playCustomBuzzerInChunks(
        melody, 20,
        [&](const Interface::IBuzzer::Note*, uint8_t len) -> bool {
            chunkSizes.push_back(len);
            return true;
        }));
    ASSERT_EQ(chunkSizes.size(), 2u);
    EXPECT_EQ(chunkSizes[0], 10u);
    EXPECT_EQ(chunkSizes[1], 10u);

    // Stops immediately on chunk failure
    chunkSizes.clear();
    EXPECT_FALSE(playCustomBuzzerInChunks(
        melody, Settings::kMaxCustomNotes,
        [&](const Interface::IBuzzer::Note*, uint8_t len) -> bool {
            chunkSizes.push_back(len);
            return chunkSizes.size() < 2u;
        }));
    EXPECT_EQ(chunkSizes.size(), 2u);

    // Rejects empty / null input
    EXPECT_FALSE(playCustomBuzzerInChunks(
        melody, 0,
        [](const Interface::IBuzzer::Note*, uint8_t) -> bool { return true; }));
    EXPECT_FALSE(playCustomBuzzerInChunks(
        nullptr, 5,
        [](const Interface::IBuzzer::Note*, uint8_t) -> bool { return true; }));
}

TEST(CustomBuzzerConfigTest, SyncRespectsPreservedOverrideMaskOnRetry)
{
    static constexpr const char kJson[] =
        "{\"version\":1,"
        "\"buttons\":{\"en\":true,\"notes\":[{\"t\":40,\"l\":2,\"f\":4000}]},"
        "\"alerts\":{\"en\":true,\"notes\":[{\"t\":80,\"l\":3,\"f\":5000}]},"
        "\"messages\":{\"en\":true,\"notes\":[{\"t\":70,\"l\":3,\"f\":4000}]},"
        "\"calls\":{\"en\":true,\"notes\":[{\"t\":100,\"l\":3,\"f\":4500}]}}";

    CustomBuzzerStore store{};
    ASSERT_TRUE(parseCustomBuzzerJson(kJson, std::strlen(kJson), store));

    // Retry of the same unchanged file after user explicitly disabled Buttons:
    // Buttons stays false while non-overridden categories still sync to true.
    bool soundButtons  = false;
    bool soundMsgCalls = false;
    bool soundAlerts   = false;
    EXPECT_TRUE(syncCustomBuzzerToLocalSound(store, soundButtons, soundMsgCalls, soundAlerts,
                                             kCustomBuzzerSoundButtons));
    EXPECT_FALSE(soundButtons);
    EXPECT_TRUE(soundMsgCalls);
    EXPECT_TRUE(soundAlerts);

    // Without preserveOverrideMask (genuinely new file edit), Buttons syncs to true.
    EXPECT_TRUE(syncCustomBuzzerToLocalSound(store, soundButtons, soundMsgCalls, soundAlerts, 0));
    EXPECT_TRUE(soundButtons);
}

TEST(CustomBuzzerConfigTest, MatchesCustomBuzzerFullPathCaseInsensitively)
{
    EXPECT_TRUE(isCustomBuzzerFullPath("2:/Apps/SharedData/chimelab.json"));
    EXPECT_TRUE(isCustomBuzzerFullPath("2:/Apps/SharedData/CHIMELAB.JSON"));
    EXPECT_TRUE(isCustomBuzzerFullPath("2:/apps/shareddata/ChimeLab.BAK"));
    EXPECT_TRUE(isCustomBuzzerFullPath("2:/Apps/SharedData/chimelab.bak"));

    EXPECT_FALSE(isCustomBuzzerFullPath(nullptr));
    EXPECT_FALSE(isCustomBuzzerFullPath(""));
    EXPECT_FALSE(isCustomBuzzerFullPath("2:/Apps/SharedData/other.json"));
    EXPECT_FALSE(isCustomBuzzerFullPath("2:/Apps/SharedData/sub/chimelab.json"));
    EXPECT_FALSE(isCustomBuzzerFullPath("2:/settings.json"));
}
