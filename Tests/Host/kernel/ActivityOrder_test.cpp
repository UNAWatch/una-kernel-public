#include <gtest/gtest.h>
#include "App/AppSorterFreqUse.hpp"
#include <cstring>

namespace {
App::Item activity(uint64_t id, const char* name)
{
    App::Item item {};
    item.appId = id;
    std::strncpy(item.name, name, sizeof(item.name) - 1);
    return item;
}

TEST(ActivityOrder, UsageByDefaultAndAfterReturningFromCustom)
{
    WatchSettingsAppSorting settings;
    EXPECT_FALSE(settings.customActivityOrder);
    std::vector<App::Item> apps {activity(1, "Run"), activity(2, "Bike"), activity(3, "Hike")};
    App::SorterFreqUse sorter(settings.activities);
    sorter.sort(apps);
    ASSERT_TRUE(sorter.call("Hike"));
    sorter.sort(apps);
    EXPECT_EQ(3u, apps.front().appId);

    ASSERT_TRUE(App::SorterFreqUse::changeActivityOrder(settings, apps, {2, 3, 1}));
    EXPECT_TRUE(settings.customActivityOrder);
    EXPECT_TRUE(settings.hasSavedActivityOrder);
    ASSERT_TRUE(sorter.call("Run"));
    auto restored = settings;
    App::SorterFreqUse afterRestart(restored.activities);
    afterRestart.sort(apps, restored.customActivityOrder);
    EXPECT_EQ(2u, apps[0].appId);
    EXPECT_EQ(3u, apps[1].appId);
    EXPECT_EQ(1u, apps[2].appId);
    ASSERT_TRUE(App::SorterFreqUse::changeActivityOrder(restored, apps, {}));
    EXPECT_NE(settings, restored);
    afterRestart.sort(apps, restored.customActivityOrder);
    EXPECT_EQ(1u, apps.front().appId);

    // Several launches in usage mode must not overwrite the saved permutation.
    afterRestart.call("Hike");
    afterRestart.call("Hike");
    afterRestart.sort(apps, restored.customActivityOrder);
    EXPECT_EQ(3u, apps.front().appId);
    ASSERT_TRUE(App::SorterFreqUse::changeActivityOrder(restored, apps, {}));
    afterRestart.sort(apps, restored.customActivityOrder);
    EXPECT_EQ(2u, apps[0].appId);
    EXPECT_EQ(3u, apps[1].appId);
    EXPECT_EQ(1u, apps[2].appId);
}

TEST(ActivityOrder, FirstToggleFreezesUsageRankingWithoutMovingAnything)
{
    WatchSettingsAppSorting settings;
    std::vector<App::Item> apps {activity(1, "Run"), activity(2, "Bike")};
    App::SorterFreqUse sorter(settings.activities);
    sorter.sort(apps);
    sorter.call("Bike");
    sorter.sort(apps);
    ASSERT_EQ(2u, apps.front().appId);
    ASSERT_TRUE(App::SorterFreqUse::changeActivityOrder(settings, apps, {}));
    EXPECT_TRUE(settings.customActivityOrder);
    EXPECT_TRUE(settings.hasSavedActivityOrder);
    sorter.call("Run");
    sorter.sort(apps, settings.customActivityOrder);
    EXPECT_EQ(2u, apps.front().appId);
    ASSERT_TRUE(App::SorterFreqUse::changeActivityOrder(settings, apps, {}));
    sorter.sort(apps, settings.customActivityOrder);
    EXPECT_EQ(1u, apps.front().appId);
    ASSERT_TRUE(App::SorterFreqUse::changeActivityOrder(settings, apps, {}));
    sorter.sort(apps, settings.customActivityOrder);
    EXPECT_EQ(2u, apps.front().appId);
}

TEST(ActivityOrder, FailedEditDoesNotChangeModeOrLoseSavedOrder)
{
    WatchSettingsAppSorting settings;
    std::vector<App::Item> apps {activity(1, "Run"), activity(2, "Bike")};
    App::SorterFreqUse sorter(settings.activities);
    sorter.sort(apps);
    ASSERT_TRUE(App::SorterFreqUse::changeActivityOrder(settings, apps, {2, 1}));
    ASSERT_TRUE(App::SorterFreqUse::changeActivityOrder(settings, apps, {}));
    const auto saved = settings;
    EXPECT_FALSE(App::SorterFreqUse::changeActivityOrder(settings, apps, {1, 1}));
    EXPECT_EQ(saved, settings);
    ASSERT_TRUE(App::SorterFreqUse::changeActivityOrder(settings, apps, {1, 2}));
    EXPECT_TRUE(settings.customActivityOrder);
    EXPECT_EQ("Run", settings.activities.front().name);
}

TEST(ActivityOrder, RejectsStaleOrDuplicateIdsWithoutPartialChanges)
{
    std::vector<FreqUseApp> entries {{"Run", 2}, {"Bike", 5}};
    const auto original = entries;
    std::vector<App::Item> apps {activity(1, "Run"), activity(2, "Bike")};
    App::SorterFreqUse sorter(entries);
    EXPECT_FALSE(sorter.setOrder(apps, {}));
    EXPECT_FALSE(sorter.setOrder(apps, {2, 2}));
    EXPECT_FALSE(sorter.setOrder(apps, {2, 4}));
    EXPECT_FALSE(sorter.setOrder(apps, {2}));
    EXPECT_EQ(original, entries);
}

TEST(ActivityOrder, NewActivitiesAppendAndRemovedActivitiesDisappear)
{
    std::vector<FreqUseApp> entries {{"Run", 0}, {"Bike", 5}, {"Hike", 2}};
    std::vector<App::Item> apps {activity(4, "Walk"), activity(3, "Hike"), activity(1, "Run")};
    App::SorterFreqUse sorter(entries);
    sorter.sort(apps, true);
    EXPECT_EQ(1u, apps[0].appId);
    EXPECT_EQ(3u, apps[1].appId);
    EXPECT_EQ(4u, apps[2].appId);
    EXPECT_EQ("Walk", entries.back().name);
    EXPECT_EQ(3u, entries.size());
}
} // namespace

#include "App/ActivityOrderExchange.hpp"

namespace {
using Exchange = App::ActivityOrderExchange;
struct PhoneOrder : testing::Test {
    WatchSettingsAppSorting settings;
    Exchange peer;
    std::vector<App::Item> apps {activity(1, "Walk"), activity(2, "Run")};
    int writes = 0;
    bool editing = false;
    bool failSave = false;

    void SetUp() override
    {
        App::SorterFreqUse(settings.activities).sort(apps);
    }

    Exchange::Bytes send(uint8_t op, uint8_t nonce, uint8_t base = 0,
                         std::vector<uint64_t> ids = {})
    {
        Exchange::Bytes request {'A','O','1',op};
        request.resize(12, nonce);
        if (op) {
            request.resize(20, base);
        }
        for (auto id : ids) {
            for (unsigned j = 0; j < 8; ++j) {
                request.push_back(static_cast<uint8_t>(id >> (8*j)));
            }
        }
        return peer.handle(request, settings, apps, editing, [&](const auto&) {
            ++writes;
            return !failSave;
        });
    }
};

TEST_F(PhoneOrder, CustomModeWithNoInstalledActivities)
{
    apps.clear();
    settings.activities.clear();
    ASSERT_EQ(Exchange::Ok, send(0, 1)[3]);
    ASSERT_EQ(Exchange::Ok, send(2, 2, 1)[3]);
    EXPECT_TRUE(settings.customActivityOrder);
    EXPECT_TRUE(settings.hasSavedActivityOrder);
    EXPECT_TRUE(settings.activities.empty());
    apps.push_back(activity(1, "Walk"));
    App::SorterFreqUse(settings.activities).sort(apps, true);
    ASSERT_EQ(1u, settings.activities.size());
    EXPECT_EQ("Walk", settings.activities.front().name);
}

TEST_F(PhoneOrder, FullWidthIdsAndRestoringCustomOrder)
{
    apps[1].appId = 0xF0123456789ABCDEULL;
    const auto run = apps[1].appId;
    const auto read = send(0, 1);
    ASSERT_EQ(62u, read.size());
    EXPECT_EQ(0xDE, read[38]);
    EXPECT_EQ(0xF0, read[45]);
    ASSERT_EQ(Exchange::Ok, send(2, 2, 1, {run,1})[3]);
    EXPECT_EQ(run, apps.front().appId);
    EXPECT_TRUE(settings.customActivityOrder);
    EXPECT_EQ(Exchange::Stale, send(2, 2, 1, {run,1})[3]);
    EXPECT_EQ(1, writes);
    EXPECT_EQ(Exchange::Ok, send(1, 3, 2)[3]);
    EXPECT_FALSE(settings.customActivityOrder);
    EXPECT_EQ(Exchange::Ok, send(1, 4, 3)[3]);
    EXPECT_EQ(2, writes);
    EXPECT_EQ(Exchange::Ok, send(2, 5, 4)[3]);
    EXPECT_EQ(run, apps.front().appId);
}

TEST_F(PhoneOrder, RejectsConflictsInvalidListsAndConcurrentEdits)
{
    send(0, 1);
    EXPECT_EQ(Exchange::Invalid, send(2, 2, 1, {1,1})[3]);
    EXPECT_EQ(Exchange::Invalid, send(2, 2, 1, {1,3})[3]);
    EXPECT_EQ(Exchange::Invalid, send(2, 2, 1, {2})[3]);
    EXPECT_EQ(Exchange::Invalid, send(1, 2, 1, {1,2})[3]);
    editing = true;
    EXPECT_EQ(Exchange::Busy, send(2, 2, 1)[3]);
    editing = false;
    std::swap(apps.front(), apps.back());
    EXPECT_EQ(Exchange::Stale, send(2, 2, 1)[3]);
    send(0, 3);
    settings.customActivityOrder = true;
    EXPECT_EQ(Exchange::Stale, send(1, 4, 3)[3]);
    EXPECT_EQ(0, writes);
}

TEST_F(PhoneOrder, FailedSaveDoesNotPublishCandidate)
{
    auto before = settings;
    EXPECT_EQ(Exchange::Stale, send(2, 1, 0)[3]);
    send(0, 2);
    failSave = true;
    EXPECT_EQ(Exchange::SaveFailed, send(2, 3, 2, {2,1})[3]);
    EXPECT_EQ(before, settings);
    EXPECT_EQ(1u, apps.front().appId);
    EXPECT_TRUE(peer.handle({1,2},settings,apps,false,[](const auto&){return true;}).empty());
}

TEST_F(PhoneOrder, DuplicateNamesDoNotLoseActivities)
{
    apps.push_back(activity(3, "Run"));
    EXPECT_EQ(Exchange::Invalid, send(0, 1)[3]);
    EXPECT_EQ(0, writes);
}
} // namespace
