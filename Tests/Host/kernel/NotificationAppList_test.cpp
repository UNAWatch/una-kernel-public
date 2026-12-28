/**
 ******************************************************************************
 * @file    NotificationAppList_test.cpp
 * @brief   Per-app notification switches (una-sdk issue #346).
 ******************************************************************************
 */

#include <gtest/gtest.h>

#include <cctype>

#include "NotificationAppList.hpp"

#include <string>

namespace
{

constexpr uint32_t kT0  = 1'800'000'000;   // an arbitrary UTC time
constexpr uint32_t kRes = NotificationAppList::kSeenResolutionSec;

std::string idFor(size_t i)
{
    return "com.example.app" + std::to_string(i);
}

} // namespace

// --- Defaults and allApps ---------------------------------------------------

TEST(NotificationAppList, DefaultShowsEverything)
{
    NotificationAppList list;
    EXPECT_TRUE(list.allApps);
    EXPECT_TRUE(list.apps.empty());
    EXPECT_TRUE(list.isAllowed("com.whatsapp"));
    EXPECT_TRUE(list.isAllowed(""));
}

TEST(NotificationAppList, AllAppsOverridesSwitchedOffApps)
{
    NotificationAppList list;
    list.recordSeen("com.whatsapp", "WhatsApp", kT0);
    list.setAllowed("com.whatsapp", false);
    EXPECT_TRUE(list.isAllowed("com.whatsapp"));
}

TEST(NotificationAppList, AllAppsOffHidesOnlySwitchedOffApps)
{
    NotificationAppList list;
    list.recordSeen("com.whatsapp", "WhatsApp", kT0);
    list.recordSeen("com.instagram.android", "Instagram", kT0);
    list.setAllowed("com.instagram.android", false);
    list.allApps = false;

    EXPECT_TRUE(list.isAllowed("com.whatsapp"));
    EXPECT_FALSE(list.isAllowed("com.instagram.android"));
}

TEST(NotificationAppList, AllAppsOffShowsUnknownApps)
{
    NotificationAppList list;
    list.allApps = false;
    EXPECT_TRUE(list.isAllowed("com.never.seen"));
    EXPECT_TRUE(list.isAllowed(""));
}

// --- recordSeen -----------------------------------------------------------------

TEST(NotificationAppList, NewAppIsRecordedSwitchedOn)
{
    NotificationAppList list;
    EXPECT_TRUE(list.recordSeen("com.whatsapp", "WhatsApp", kT0));

    const auto* app = list.find("com.whatsapp");
    ASSERT_NE(app, nullptr);
    EXPECT_EQ(app->name, "WhatsApp");
    EXPECT_EQ(app->lastSeen, kT0);
    EXPECT_TRUE(app->allowed);
}

TEST(NotificationAppList, NewAppIsShownWhileAllAppsIsOff)
{
    NotificationAppList list;
    list.allApps = false;
    EXPECT_TRUE(list.recordSeen("com.slack", "Slack", kT0));
    EXPECT_TRUE(list.isAllowed("com.slack"));
}

TEST(NotificationAppList, EmptyIdIsIgnored)
{
    NotificationAppList list;
    EXPECT_FALSE(list.recordSeen("", "Nameless", kT0));
    EXPECT_TRUE(list.apps.empty());
}

TEST(NotificationAppList, MissingNameIsAllowedAndFilledInLater)
{
    NotificationAppList list;
    EXPECT_TRUE(list.recordSeen("com.burbn.instagram", "", kT0));
    EXPECT_EQ(list.find("com.burbn.instagram")->name, "");

    EXPECT_TRUE(list.recordSeen("com.burbn.instagram", "Instagram", kT0 + 1));
    EXPECT_EQ(list.find("com.burbn.instagram")->name, "Instagram");
}

TEST(NotificationAppList, EmptyNameDoesNotEraseKnownName)
{
    NotificationAppList list;
    list.recordSeen("com.whatsapp", "WhatsApp", kT0);
    list.recordSeen("com.whatsapp", "", kT0 + kRes);
    EXPECT_EQ(list.find("com.whatsapp")->name, "WhatsApp");
}

TEST(NotificationAppList, RepeatNotificationsDoNotChangeTheListEveryTime)
{
    // A chatty app must not cause a settings write per notification.
    NotificationAppList list;
    list.recordSeen("com.whatsapp", "WhatsApp", kT0);

    EXPECT_FALSE(list.recordSeen("com.whatsapp", "WhatsApp", kT0 + 1));
    EXPECT_FALSE(list.recordSeen("com.whatsapp", "WhatsApp", kT0 + kRes - 1));
    EXPECT_EQ(list.find("com.whatsapp")->lastSeen, kT0);

    EXPECT_TRUE(list.recordSeen("com.whatsapp", "WhatsApp", kT0 + kRes));
    EXPECT_EQ(list.find("com.whatsapp")->lastSeen, kT0 + kRes);
}

TEST(NotificationAppList, ClockSetBackRefreshesTheTime)
{
    NotificationAppList list;
    list.recordSeen("com.whatsapp", "WhatsApp", kT0);
    EXPECT_TRUE(list.recordSeen("com.whatsapp", "WhatsApp", kT0 - 10));
    EXPECT_EQ(list.find("com.whatsapp")->lastSeen, kT0 - 10);
}

TEST(NotificationAppList, RecordingKeepsTheUsersChoice)
{
    NotificationAppList list;
    list.recordSeen("com.whatsapp", "WhatsApp", kT0);
    list.setAllowed("com.whatsapp", false);
    list.recordSeen("com.whatsapp", "WhatsApp", kT0 + kRes);
    EXPECT_FALSE(list.find("com.whatsapp")->allowed);
}

TEST(NotificationAppList, NoDuplicates)
{
    NotificationAppList list;
    list.recordSeen("com.whatsapp", "WhatsApp", kT0);
    list.recordSeen("com.whatsapp", "WhatsApp", kT0 + kRes);
    list.recordSeen("com.whatsapp", "WhatsApp", kT0 + 2 * kRes);
    EXPECT_EQ(list.apps.size(), 1u);
}

// --- Long IDs, names and odd characters ------------------------------------------

TEST(NotificationAppList, LongIdIsClippedConsistently)
{
    NotificationAppList list;
    const std::string longId(NotificationAppList::kMaxIdLen + 20, 'a');
    list.recordSeen(longId, "Long", kT0);
    ASSERT_EQ(list.apps.size(), 1u);
    EXPECT_EQ(list.apps[0].id.size(), NotificationAppList::kMaxIdLen);

    // The same long ID finds the same entry everywhere.
    EXPECT_TRUE(list.setAllowed(longId, false));
    list.allApps = false;
    EXPECT_FALSE(list.isAllowed(longId));
    EXPECT_FALSE(list.recordSeen(longId, "Long", kT0 + 1));
    EXPECT_EQ(list.apps.size(), 1u);
    EXPECT_TRUE(list.forget(longId));
    EXPECT_TRUE(list.apps.empty());
}

TEST(NotificationAppList, LongNameIsClippedWithoutSplittingACharacter)
{
    NotificationAppList list;
    // 31 ASCII bytes then "é" (2 bytes): the cut at 32 falls inside "é".
    std::string name(NotificationAppList::kMaxNameLen - 1, 'x');
    name += "\xC3\xA9";
    list.recordSeen("com.example", name, kT0);
    EXPECT_EQ(list.find("com.example")->name,
              std::string(NotificationAppList::kMaxNameLen - 1, 'x'));
}

TEST(NotificationAppList, NamesAndIdsAreSafeForTheJsonFile)
{
    NotificationAppList list;
    list.recordSeen("com.\"odd\\id\n", "Say \"hi\"\\\n\tnow", kT0);
    ASSERT_EQ(list.apps.size(), 1u);
    EXPECT_EQ(list.apps[0].id, "com.oddid");
    EXPECT_EQ(list.apps[0].name, "Say hinow");
    // The raw ID still finds the cleaned entry.
    EXPECT_TRUE(list.setAllowed("com.\"odd\\id\n", false));
    list.allApps = false;
    EXPECT_FALSE(list.isAllowed("com.\"odd\\id\n"));
}

TEST(NotificationAppList, IdOfOnlyControlCharactersIsIgnored)
{
    NotificationAppList list;
    EXPECT_FALSE(list.recordSeen("\n\t", "x", kT0));
    EXPECT_TRUE(list.apps.empty());
}

TEST(NotificationAppList, NonAsciiNamesAreKept)
{
    NotificationAppList list;
    const std::string name = "LINE \xE3\x83\xA9\xE3\x82\xA4\xE3\x83\xB3";
    list.recordSeen("jp.naver.line.android", name, kT0);
    EXPECT_EQ(list.find("jp.naver.line.android")->name, name);
}

// --- setAllowed and forget ----------------------------------------------------

TEST(NotificationAppList, SetAllowedReportsChanges)
{
    NotificationAppList list;
    list.recordSeen("com.whatsapp", "WhatsApp", kT0);
    EXPECT_FALSE(list.setAllowed("com.whatsapp", true));
    EXPECT_TRUE(list.setAllowed("com.whatsapp", false));
    EXPECT_FALSE(list.setAllowed("com.whatsapp", false));
    EXPECT_TRUE(list.setAllowed("com.whatsapp", true));
    EXPECT_FALSE(list.setAllowed("com.unknown", true));     // unknown apps are allowed already
}

TEST(NotificationAppList, SwitchingOffAMissingAppAddsItSwitchedOff)
{
    // The app was dropped to make room while the settings screen still
    // showed it; the user's choice must still count.
    NotificationAppList list;
    list.allApps = false;
    EXPECT_TRUE(list.setAllowed("com.dropped", false, kT0));
    ASSERT_NE(list.find("com.dropped"), nullptr);
    EXPECT_EQ(list.find("com.dropped")->lastSeen, kT0);
    EXPECT_FALSE(list.isAllowed("com.dropped"));
}

TEST(NotificationAppList, SwitchingOffAMissingAppInAFullListMakesRoom)
{
    NotificationAppList list;
    for (size_t i = 0; i < NotificationAppList::kMaxApps; ++i) {
        list.recordSeen(idFor(i), "", kT0 + static_cast<uint32_t>(i));
    }
    EXPECT_TRUE(list.setAllowed("com.dropped", false, kT0 + 1000));
    EXPECT_EQ(list.apps.size(), NotificationAppList::kMaxApps);
    EXPECT_EQ(list.find(idFor(0)), nullptr);    // oldest switched-on app
    ASSERT_NE(list.find("com.dropped"), nullptr);
    EXPECT_FALSE(list.find("com.dropped")->allowed);
}

TEST(NotificationAppList, ForgottenAppComesBackSwitchedOn)
{
    NotificationAppList list;
    list.recordSeen("com.whatsapp", "WhatsApp", kT0);
    list.setAllowed("com.whatsapp", false);
    EXPECT_TRUE(list.forget("com.whatsapp"));
    EXPECT_FALSE(list.forget("com.whatsapp"));
    EXPECT_EQ(list.find("com.whatsapp"), nullptr);

    list.recordSeen("com.whatsapp", "WhatsApp", kT0 + 1);
    EXPECT_TRUE(list.find("com.whatsapp")->allowed);
}

// --- Full list --------------------------------------------------------------------

TEST(NotificationAppList, FullListDropsTheOldestSwitchedOnApp)
{
    NotificationAppList list;
    for (size_t i = 0; i < NotificationAppList::kMaxApps; ++i) {
        list.recordSeen(idFor(i), "", kT0 + static_cast<uint32_t>(i));
    }
    // app0 is the oldest, but switched off; app1 is the oldest switched on.
    list.setAllowed(idFor(0), false);

    EXPECT_TRUE(list.recordSeen("com.new", "New", kT0 + 1000));
    EXPECT_EQ(list.apps.size(), NotificationAppList::kMaxApps);
    EXPECT_NE(list.find(idFor(0)), nullptr);
    EXPECT_EQ(list.find(idFor(1)), nullptr);
    EXPECT_NE(list.find("com.new"), nullptr);

    // The dropped app comes back switched on, as it was.
    list.allApps = false;
    EXPECT_TRUE(list.isAllowed(idFor(1)));
    EXPECT_FALSE(list.isAllowed(idFor(0)));
}

TEST(NotificationAppList, FullListOfSwitchedOffAppsDropsTheOldest)
{
    // Every app switched off: a new app still gets a row, in place of the
    // switched-off app seen longest ago.
    NotificationAppList list;
    for (size_t i = 0; i < NotificationAppList::kMaxApps; ++i) {
        list.recordSeen(idFor(i), "", kT0 + static_cast<uint32_t>(i));
        list.setAllowed(idFor(i), false);
    }
    EXPECT_TRUE(list.recordSeen("com.new", "New", kT0 + 1000));
    EXPECT_EQ(list.apps.size(), NotificationAppList::kMaxApps);
    EXPECT_EQ(list.find(idFor(0)), nullptr);
    for (size_t i = 1; i < NotificationAppList::kMaxApps; ++i) {
        ASSERT_NE(list.find(idFor(i)), nullptr) << i;
        EXPECT_FALSE(list.find(idFor(i))->allowed) << i;
    }
    ASSERT_NE(list.find("com.new"), nullptr);
    EXPECT_TRUE(list.find("com.new")->allowed);
}

TEST(NotificationAppList, FullListKeepsSwitchedOffAppsWhileAnyIsSwitchedOn)
{
    // The one switched-on app goes, even though it was seen most recently.
    NotificationAppList list;
    for (size_t i = 0; i < NotificationAppList::kMaxApps; ++i) {
        list.recordSeen(idFor(i), "", kT0 + static_cast<uint32_t>(i));
        if (i + 1 < NotificationAppList::kMaxApps) {
            list.setAllowed(idFor(i), false);
        }
    }
    EXPECT_TRUE(list.recordSeen("com.new", "New", kT0 + 1000));
    EXPECT_EQ(list.find(idFor(NotificationAppList::kMaxApps - 1)), nullptr);
    EXPECT_NE(list.find(idFor(0)), nullptr);
}

TEST(NotificationAppList, FullListStillUpdatesKnownApps)
{
    NotificationAppList list;
    for (size_t i = 0; i < NotificationAppList::kMaxApps; ++i) {
        list.recordSeen(idFor(i), "", kT0);
    }
    EXPECT_TRUE(list.recordSeen(idFor(5), "Five", kT0 + kRes));
    EXPECT_EQ(list.apps.size(), NotificationAppList::kMaxApps);
    EXPECT_EQ(list.find(idFor(5))->name, "Five");
}

// --- Display order ------------------------------------------------------------------

TEST(NotificationAppList, SortedMostRecentFirstThenById)
{
    NotificationAppList list;
    list.recordSeen("b.app", "", kT0);
    list.recordSeen("c.app", "", kT0 + 10);
    list.recordSeen("a.app", "", kT0);

    const auto sorted = list.sortedByLastSeen();
    ASSERT_EQ(sorted.size(), 3u);
    EXPECT_EQ(sorted[0].id, "c.app");
    EXPECT_EQ(sorted[1].id, "a.app");
    EXPECT_EQ(sorted[2].id, "b.app");
    // Sorting returns a copy and leaves the list alone.
    EXPECT_EQ(list.apps[0].id, "b.app");
}

namespace {
NotificationAppList::App appWith(const std::string& id, const std::string& name = "")
{
    NotificationAppList::App a;
    a.id = id;
    a.name = name;
    return a;
}
} // namespace

TEST(NotificationAppList, DisplayNamePrefersThePhonesName)
{
    EXPECT_EQ(NotificationAppList::displayName(appWith("com.google.android.apps.messaging", "My SMS")),
              "My SMS");
}

TEST(NotificationAppList, DisplayNameUsesBuiltInNamesForCommonApps)
{
    EXPECT_EQ(NotificationAppList::displayName(appWith("com.google.android.apps.messaging")), "Messages");
    EXPECT_EQ(NotificationAppList::displayName(appWith("com.google.android.googlequicksearchbox")), "Google");
    EXPECT_EQ(NotificationAppList::displayName(appWith("android")), "Android System");
    EXPECT_EQ(NotificationAppList::displayName(appWith("com.whatsapp")), "WhatsApp");
    EXPECT_EQ(NotificationAppList::displayName(appWith("com.apple.MobileSMS")), "Messages");
}

TEST(NotificationAppList, DisplayNameIgnoresANameThatIsTheId)
{
    // Seen on a real phone: the name request answered with the ID, cut to 32.
    EXPECT_EQ(NotificationAppList::displayName(appWith("com.facebook.orca", "com.facebook.orca")),
              "Messenger");
    EXPECT_EQ(NotificationAppList::displayName(
                  appWith("com.example.parent.portalhybrid", "com.example.parent.port")),
              "Example");
    EXPECT_EQ(NotificationAppList::displayName(appWith("com.Slack", "com.Slack")), "Slack");
}

TEST(NotificationAppList, DisplayNameGuessesTheBrandFromTheId)
{
    EXPECT_EQ(NotificationAppList::displayName(appWith("com.example.android")), "Example");
    EXPECT_EQ(NotificationAppList::displayName(appWith("com.acme.weather.mobile.app")), "Acme");
    EXPECT_EQ(NotificationAppList::displayName(appWith("com.android.foo")), "Foo");      // generic maker skipped
    EXPECT_EQ(NotificationAppList::displayName(appWith("uk.co.example.news")), "Example"); // country + "co"
    EXPECT_EQ(NotificationAppList::displayName(appWith("tracker")), "Tracker");
}

TEST(NotificationAppList, DisplayNameHandlesOddIds)
{
    EXPECT_EQ(NotificationAppList::displayName(appWith("com.android")), "Android");  // all generic: last part
    EXPECT_EQ(NotificationAppList::displayName(appWith("com.example.")), "Example"); // trailing dot
    EXPECT_EQ(NotificationAppList::displayName(appWith("tracker", "tracker")), "tracker"); // no dot: a name
    EXPECT_EQ(NotificationAppList::displayName(appWith("")), "");
    EXPECT_EQ(NotificationAppList::displayName(appWith("...")), "");
}

TEST(NotificationAppList, KnownNameIsExactMatchOnly)
{
    EXPECT_STREQ(NotificationAppList::knownName("com.whatsapp"), "WhatsApp");
    EXPECT_EQ(NotificationAppList::knownName("com.whatsapp.extra"), nullptr);
    EXPECT_EQ(NotificationAppList::knownName("COM.WHATSAPP"), nullptr);
}

namespace {
NotificationAppList::App seenApp(const std::string& id, const std::string& name, uint32_t seen)
{
    NotificationAppList::App a = appWith(id, name);
    a.lastSeen = seen;
    return a;
}

std::vector<std::string> idsOf(const std::vector<NotificationAppList::App>& apps)
{
    std::vector<std::string> ids;
    for (const auto& a : apps) {
        ids.push_back(a.id);
    }
    return ids;
}
} // namespace

TEST(NotificationAppList, DisplayOrderIsAToZByShownName)
{
    NotificationAppList list;
    list.apps = {
        seenApp("com.Slack", "", 500),                  // "Slack" (built-in)
        seenApp("com.acme.android.tracker", "", 100),   // "Acme" (from the ID)
        seenApp("org.example.notes", "zebra notes", 300),
        seenApp("com.facebook.orca", "", 200),          // "Messenger" (built-in)
    };

    EXPECT_EQ(idsOf(list.sortedForDisplay(10)),
              (std::vector<std::string>{"com.acme.android.tracker", "com.facebook.orca", "com.Slack",
                                        "org.example.notes"}));
}

TEST(NotificationAppList, DisplayOrderIgnoresCaseAndBreaksTiesById)
{
    NotificationAppList list;
    list.apps = {
        seenApp("b.app", "beta", 1),
        seenApp("a2.app", "Alpha", 2),
        seenApp("a1.app", "alpha", 3),
    };

    EXPECT_EQ(idsOf(list.sortedForDisplay(10)),
              (std::vector<std::string>{"a1.app", "a2.app", "b.app"}));
}

TEST(NotificationAppList, DisplayKeepsTheMostRecentWhenTheListIsTooLong)
{
    NotificationAppList list;
    list.apps = {
        seenApp("a.app", "Aardvark", 10),   // oldest: left out
        seenApp("z.app", "Zulu", 40),
        seenApp("m.app", "Mike", 30),
        seenApp("b.app", "Bravo", 20),
    };

    EXPECT_EQ(idsOf(list.sortedForDisplay(3)),
              (std::vector<std::string>{"b.app", "m.app", "z.app"}));
    // The list itself is left alone.
    EXPECT_EQ(list.apps.size(), 4u);
    EXPECT_EQ(list.apps[0].id, "a.app");
}

TEST(NotificationAppList, DisplayNamesLeaveDifferentNamesAlone)
{
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme.tracker", "", 1),
        seenApp("com.whatsapp", "WhatsApp", 2),
    };

    EXPECT_EQ(NotificationAppList::displayNames(apps),
              (std::vector<std::string>{"Acme", "WhatsApp"}));
}

TEST(NotificationAppList, DisplayNamesTellApartAppsFromOneMaker)
{
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme.tracker", "", 1),
        seenApp("com.acme.android.notes", "", 2),
        seenApp("com.other.app", "", 3),
    };

    EXPECT_EQ(NotificationAppList::displayNames(apps),
              (std::vector<std::string>{"Acme (Tracker)", "Acme (Notes)", "Other"}));
}

TEST(NotificationAppList, DisplayNamesTellApartSameNamedAppsByMaker)
{
    // Two phones' messaging apps can both call themselves "Messages".
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.google.android.apps.messaging", "Messages", 1),
        seenApp("com.samsung.android.messaging", "messages", 2),
    };

    EXPECT_EQ(NotificationAppList::displayNames(apps),
              (std::vector<std::string>{"Messages (Google)", "messages (Samsung)"}));
}

TEST(NotificationAppList, DisplayNamesAddNothingThatRepeatsTheName)
{
    // "com.acme" has no part left to tell it from "com.acme.pro"; the
    // other gets its extra part.
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme", "", 1),
        seenApp("com.acme.pro", "", 2),
    };

    EXPECT_EQ(NotificationAppList::displayNames(apps),
              (std::vector<std::string>{"Acme", "Acme (Pro)"}));
}

TEST(NotificationAppList, DisplayNamesTellApartEveryAppOfOneName)
{
    // The two trackers differ from "notes" at "tracker", but from each other
    // only later: each label must still be its own.
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme.tracker.free", "", 1),
        seenApp("com.acme.tracker.pro", "", 2),
        seenApp("com.acme.notes", "", 3),
    };

    EXPECT_EQ(NotificationAppList::displayNames(apps),
              (std::vector<std::string>{"Acme (Free)", "Acme (Pro)", "Acme (Notes)"}));
}

TEST(NotificationAppList, DisplayNamesFallBackToTheFullId)
{
    // Different IDs whose telling parts read the same, case ignored.
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme.Tracker", "", 1),
        seenApp("com.acme.android.tracker", "", 2),
    };

    EXPECT_EQ(NotificationAppList::displayNames(apps),
              (std::vector<std::string>{"Acme (com.acme.Tracker)", "Acme (com.acme.android.tracker)"}));
}

TEST(NotificationAppList, DisplayNamesShortenTheNameNotTheBrackets)
{
    const std::string maker = "abcdefghijklmnopqrstuvwxyzabcde";   // 31 characters
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com." + maker + ".alpha", "", 1),
        seenApp("com." + maker + ".beta", "", 2),
        seenApp("com.short", "", 3),
    };

    const std::vector<std::string> names = NotificationAppList::displayNames(apps, 31);
    ASSERT_EQ(names.size(), 3u);
    EXPECT_EQ(names[0], "Abcdefghijklmnopqrst\xE2\x80\xA6 (Alpha)");
    EXPECT_EQ(names[1], "Abcdefghijklmnopqrstu\xE2\x80\xA6 (Beta)");
    EXPECT_EQ(names[2], "Short");
    for (const std::string& name : names) {
        EXPECT_LE(name.size(), 31u);   // the two long ones are exactly 31
    }
}

namespace
{
/// The names of two apps whose IDs differ only at the end, with the row's limit.
void expectLongIdsStayApart(const std::string& idA, const std::string& idB,
                            const std::string& endA, const std::string& endB)
{
    const std::vector<NotificationAppList::App> apps = {
        seenApp(idA, "", 1),
        seenApp(idB, "", 2),
    };
    const std::vector<std::string> names = NotificationAppList::displayNames(apps, 31);
    ASSERT_EQ(names.size(), 2u);
    EXPECT_NE(names[0], names[1]);
    for (const std::string& name : names) {
        EXPECT_LE(name.size(), 31u) << name;
    }
    EXPECT_EQ(names[0].substr(names[0].size() - endA.size()), endA) << names[0];
    EXPECT_EQ(names[1].substr(names[1].size() - endB.size()), endB) << names[1];
}
} // namespace

TEST(NotificationAppList, DisplayNamesKeepTheEndOfALongBracketedPart)
{
    expectLongIdsStayApart("com.acme.abcdefghijklmnopqrstuvwxyzabx1",
                           "com.acme.abcdefghijklmnopqrstuvwxyzabx2", "x1)", "x2)");
    expectLongIdsStayApart("com.acme.abcdefghijklmnopqrstuvwxyzabcdefg1",
                           "com.acme.abcdefghijklmnopqrstuvwxyzabcdefg2", "g1)", "g2)");
}

TEST(NotificationAppList, DisplayNamesKeepTheEndOfALongFullId)
{
    // The bracketed parts would both be "Tracker", so the full IDs are used,
    // and they only differ near the end.
    expectLongIdsStayApart("com.acme.abcdefghijklmnopqrstuv.tracker",
                           "com.acme.abcdefghijklmnopqrstuv.android.tracker",
                           "uv.tracker)", "android.tracker)");
}

TEST(NotificationAppList, DisplayNamesShowAShortLongBracketedPartWhole)
{
    // Room for the start of the name and the whole bracketed part.
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.averylongmakername.alpha", "", 1),
        seenApp("com.averylongmakername.beta", "", 2),
    };
    EXPECT_EQ(NotificationAppList::displayNames(apps, 20),
              (std::vector<std::string>{"Averylong\xE2\x80\xA6 (Alpha)", "Averylongm\xE2\x80\xA6 (Beta)"}));
}

TEST(NotificationAppList, DisplayNamesKeepWhereLongIdsDifferWhenTheirEndsMatch)
{
    // Both bracketed parts would be "Foo", so the full IDs are used; they end
    // alike, so keeping their ends would give the same label twice.
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme.foo.tracker.abcdefghijklmnopqrstuvwxyz", "", 1),
        seenApp("com.acme.android.foo.tracker.abcdefghijklmnopqrstuvwxyz", "", 2),
    };
    const std::vector<std::string> names = NotificationAppList::displayNames(apps, 31);
    ASSERT_EQ(names.size(), 2u);
    EXPECT_NE(names[0], names[1]);
    EXPECT_EQ(names[0], "A\xE2\x80\xA6 (\xE2\x80\xA6" "acme.foo.tracker.a\xE2\x80\xA6)");
    EXPECT_EQ(names[1], "A\xE2\x80\xA6 (\xE2\x80\xA6" "acme.android.foo.t\xE2\x80\xA6)");
    for (const std::string& name : names) {
        EXPECT_LE(name.size(), 31u) << name;
    }
}

TEST(NotificationAppList, DisplayNamesTellApartNamesThatDifferOnlyPastTheCut)
{
    // Both names fit in storage (32 bytes) but not in a 31-byte row: cut, they
    // would read the same, so each gets the part of its ID that differs.
    const std::string x31(31, 'x');
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme.one", x31 + "1", 1),
        seenApp("com.beta.two", x31 + "2", 2),
    };

    const std::vector<std::string> names = NotificationAppList::displayNames(apps, 31);
    ASSERT_EQ(names.size(), 2u);
    EXPECT_EQ(names[0], std::string(21, 'x') + "\xE2\x80\xA6 (Acme)");
    EXPECT_EQ(names[1], std::string(21, 'x') + "\xE2\x80\xA6 (Beta)");
    for (const std::string& name : names) {
        EXPECT_LE(name.size(), 31u) << name;
    }
}

TEST(NotificationAppList, DisplayNamesCutALongNameToTheRow)
{
    // Long names that still differ once cut are only cut, with no brackets.
    const std::string tail(30, 'x');
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme.one", "Alpha" + tail, 1),
        seenApp("com.acme.two", "Beta" + tail, 2),
    };

    const std::vector<std::string> names = NotificationAppList::displayNames(apps, 31);
    ASSERT_EQ(names.size(), 2u);
    EXPECT_EQ(names[0], "Alpha" + std::string(23, 'x') + "\xE2\x80\xA6");
    EXPECT_EQ(names[1], "Beta" + std::string(24, 'x') + "\xE2\x80\xA6");
    EXPECT_EQ(names[0].size(), 31u);
    EXPECT_EQ(names[1].size(), 31u);

    // Without a limit, names are shown whole.
    const std::vector<std::string> whole = NotificationAppList::displayNames(apps);
    EXPECT_EQ(whole[0], "Alpha" + tail);
}

TEST(NotificationAppList, DisplayNamesUseTheFullIdWhenCutNamesAndPartsMatch)
{
    // Four names alike once cut: "alpha.end" and "beta.end" both get "End",
    // so those two show their full IDs instead.
    const std::string x31(31, 'x');
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme.alpha.end",   x31 + "1", 1),
        seenApp("com.acme.alpha.other", x31 + "2", 2),
        seenApp("com.acme.beta.end",    x31 + "3", 3),
        seenApp("com.acme.beta.other",  x31 + "4", 4),
    };

    const std::vector<std::string> names = NotificationAppList::displayNames(apps, 31);
    ASSERT_EQ(names.size(), 4u);
    EXPECT_EQ(names[0], std::string(7, 'x') + "\xE2\x80\xA6 (com.acme.alpha.end)");
    EXPECT_EQ(names[2], std::string(8, 'x') + "\xE2\x80\xA6 (com.acme.beta.end)");
    for (size_t i = 0; i < names.size(); ++i) {
        EXPECT_LE(names[i].size(), 31u) << names[i];
        for (size_t j = i + 1; j < names.size(); ++j) {
            EXPECT_NE(names[i], names[j]) << i << " " << j;
        }
    }
}

TEST(NotificationAppList, DisplayNamesTellApartALabelThatReadsLikeAnothersName)
{
    // The phone names a third app "Acme (One)", which is what the first app
    // shows to tell it from the second.
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme.one", "Acme", 1),
        seenApp("com.acme.two", "Acme", 2),
        seenApp("com.other.unique", "Acme (One)", 3),
    };

    EXPECT_EQ(NotificationAppList::displayNames(apps, 31),
              (std::vector<std::string>{"Acme (com.acme.one)", "Acme (Two)",
                                        "Acme (One) (com.other.unique)"}));
}

TEST(NotificationAppList, DisplayNamesNeverShowTwoLabelsTheSame)
{
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme.one", "Acme", 1),
        seenApp("com.acme.two", "Acme", 2),
        seenApp("com.other.unique", "acme (one)", 3),
        seenApp("com.more.app", "Acme (Two)", 4),
    };

    const std::vector<std::string> names = NotificationAppList::displayNames(apps, 31);
    for (size_t i = 0; i < names.size(); ++i) {
        EXPECT_LE(names[i].size(), 31u) << names[i];
        for (size_t j = i + 1; j < names.size(); ++j) {
            std::string a = names[i], b = names[j];
            for (char& c : a) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            for (char& c : b) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            EXPECT_NE(a, b) << names[i] << " / " << names[j];
        }
    }
}

TEST(NotificationAppList, DisplayNamesCheckTheFullIdLabelsAgain)
{
    // The first app's fallback label is what the fourth app is named.
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme.one", "Acme", 1),
        seenApp("com.acme.two", "Acme", 2),
        seenApp("com.other.unique", "Acme (One)", 3),
        seenApp("com.fourth.app", "Acme (com.acme.one)", 4),
    };

    const std::vector<std::string> names = NotificationAppList::displayNames(apps, 40);
    for (size_t i = 0; i < names.size(); ++i) {
        EXPECT_LE(names[i].size(), 40u) << names[i];
        for (size_t j = i + 1; j < names.size(); ++j) {
            std::string a = names[i], b = names[j];
            for (char& c : a) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            for (char& c : b) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            EXPECT_NE(a, b) << names[i] << " / " << names[j];
        }
    }
    EXPECT_EQ(names[0], "Acme (com.acme.one)");
    EXPECT_EQ(names[1], "Acme (Two)");
}

namespace {

// No two labels the same (case ignored), each within maxLen.
void ExpectLabelsApart(const std::vector<std::string>& names, size_t maxLen)
{
    for (size_t i = 0; i < names.size(); ++i) {
        EXPECT_LE(names[i].size(), maxLen) << names[i];
        for (size_t j = i + 1; j < names.size(); ++j) {
            std::string a = names[i], b = names[j];
            for (char& c : a) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            for (char& c : b) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            EXPECT_NE(a, b) << names[i] << " / " << names[j];
        }
    }
}

} // namespace

TEST(NotificationAppList, DisplayNamesTellApartFullIdLabelsCutAlike)
{
    // The first and third labels fall back to their full IDs, which are too
    // long for the row and end alike: cut from the end they would read the
    // same, so they keep the part of the ID where they differ.
    const std::vector<NotificationAppList::App> apps = {
        seenApp("com.first.abcdefghijklmnopqrstuvwxyz", "Acme", 1),
        seenApp("com.second.abcdefghijklmnopqrstuvwxyz", "Acme", 2),
        seenApp("com.third.abcdefghijklmnopqrstuvwxyz", "Acme (First)", 3),
    };
    const std::vector<std::string> names = NotificationAppList::displayNames(apps, 31);
    ASSERT_EQ(names.size(), 3u);
    ExpectLabelsApart(names, 31);
    EXPECT_NE(names[0].find("first"), std::string::npos) << names[0];
    EXPECT_NE(names[2].find("third"), std::string::npos) << names[2];
}

TEST(NotificationAppList, DisplayNamesTellApartLabelsMatchingCutLongIds)
{
    // Two more apps named as the labels the long IDs get: the full-ID
    // fallback cuts both of those IDs alike, from the end.
    std::vector<NotificationAppList::App> apps = {
        seenApp("com.acme.foo.tracker.abcdefghijklmnopqrstuvwxyz", "", 1),
        seenApp("com.acme.android.foo.tracker.abcdefghijklmnopqrstuvwxyz", "", 2),
    };
    const std::vector<std::string> first = NotificationAppList::displayNames(apps, 31);
    ASSERT_EQ(first.size(), 2u);
    apps.push_back(seenApp("com.other.one", first[0], 3));
    apps.push_back(seenApp("com.other.two", first[1], 4));

    const std::vector<std::string> names = NotificationAppList::displayNames(apps, 31);
    ASSERT_EQ(names.size(), 4u);
    ExpectLabelsApart(names, 31);
}
