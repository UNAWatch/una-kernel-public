/**
 ******************************************************************************
 * @file    AppNameRequests_test.cpp
 * @brief   When the watch asks an Android phone for an app's name.
 ******************************************************************************
 */

#include <gtest/gtest.h>

#include "AppNameRequests.hpp"

#include <string>

TEST(AppNameRequests, AsksAboutAnyAppAtFirst)
{
    AppNameRequests requests;
    EXPECT_TRUE(requests.mayAsk("com.whatsapp"));
    EXPECT_TRUE(requests.mayAsk("com.slack"));
}

TEST(AppNameRequests, DoesNotAskAgainAboutAnAppThatGotAName)
{
    AppNameRequests requests;
    requests.onAnswered("com.whatsapp");
    EXPECT_FALSE(requests.mayAsk("com.whatsapp"));
    EXPECT_TRUE(requests.mayAsk("com.slack"));
}

TEST(AppNameRequests, AnAppTheListCannotKeepIsAskedAboutOnce)
{
    // The settings list is full of switched-off apps, so it cannot keep a new
    // app and keeps wanting its name. The phone is still asked only once.
    AppNameRequests requests;
    int sent = 0;
    for (int notification = 0; notification < 5; ++notification) {
        if (requests.mayAsk("com.newapp")) {
            ++sent;
            requests.onAnswered("com.newapp");
        }
    }
    EXPECT_EQ(sent, 1);
}

TEST(AppNameRequests, AsksAgainAboutAnAnsweredAppAfterAReconnect)
{
    AppNameRequests requests;
    requests.onAnswered("com.whatsapp");
    requests.onConnect();
    EXPECT_TRUE(requests.mayAsk("com.whatsapp"));
}

TEST(AppNameRequests, StopsAskingAfterAFailedRequest)
{
    AppNameRequests requests;
    requests.onFailed();
    EXPECT_FALSE(requests.mayAsk("com.whatsapp"));
    EXPECT_FALSE(requests.mayAsk("com.slack"));
}

TEST(AppNameRequests, AsksAgainAfterAFailedRequestAndAReconnect)
{
    // The phone does not answer, then reconnects: the next notification from
    // the same app asks again.
    AppNameRequests requests;
    ASSERT_TRUE(requests.mayAsk("com.whatsapp"));
    requests.onFailed();
    ASSERT_FALSE(requests.mayAsk("com.whatsapp"));

    requests.onConnect();
    EXPECT_TRUE(requests.mayAsk("com.whatsapp"));
    EXPECT_TRUE(requests.mayAsk("com.slack"));
}

TEST(AppNameRequests, AFailedRequestIsNotRememberedAsAnswered)
{
    // A failure stops all requests until reconnect and then leaves no trace.
    AppNameRequests requests;
    requests.onFailed();
    requests.onAnswered("com.whatsapp");    // ignored while failed
    requests.onConnect();
    EXPECT_TRUE(requests.mayAsk("com.whatsapp"));
}

TEST(AppNameRequests, StopsAskingOnceTheMostAppsWereAskedAbout)
{
    AppNameRequests requests;
    for (size_t i = 0; i < AppNameRequests::kMaxAskedApps; ++i) {
        const std::string id = "com.app" + std::to_string(i);
        ASSERT_TRUE(requests.mayAsk(id)) << i;
        requests.onAnswered(id);
    }
    // Full: no new app is asked about, and none asked about is forgotten.
    EXPECT_FALSE(requests.mayAsk("com.another"));
    EXPECT_FALSE(requests.mayAsk("com.app0"));

    requests.onConnect();
    EXPECT_TRUE(requests.mayAsk("com.another"));
    EXPECT_TRUE(requests.mayAsk("com.app0"));
}

TEST(AppNameRequests, AppsInRotationAreAskedAboutOnceEvenPastTheLimit)
{
    // More apps than the limit keep wanting a name (answered with none, or
    // the list cannot keep them) and notify in turn, twice round: only the
    // first round sends requests, and only up to the limit.
    AppNameRequests requests;
    const size_t apps = AppNameRequests::kMaxAskedApps + 1;
    size_t sent[2] = {0, 0};
    for (int round = 0; round < 2; ++round) {
        for (size_t i = 0; i < apps; ++i) {
            const std::string id = "com.app" + std::to_string(i);
            if (requests.mayAsk(id)) {
                ++sent[round];
                requests.onAnswered(id);
            }
        }
    }
    EXPECT_EQ(sent[0], AppNameRequests::kMaxAskedApps);
    EXPECT_EQ(sent[1], 0u);
}

TEST(AppNameRequests, ComparesAppIdsAsTheListStoresThem)
{
    AppNameRequests requests;
    requests.onAnswered("com.\"whatsapp\"");
    EXPECT_FALSE(requests.mayAsk("com.whatsapp"));
}

TEST(AppNameRequests, NeverAsksAboutAnEmptyAppId)
{
    // The list does not keep an app with no ID, so it would never get a name.
    AppNameRequests requests;
    EXPECT_FALSE(requests.mayAsk(""));
    EXPECT_FALSE(requests.mayAsk("\"\""));
}

TEST(AppNameRequests, AReconnectDuringARequestAppliesFromTheNextRequest)
{
    // The phone reconnects while a request is under way and then fails it:
    // the failure belongs to the old link, so the next request still goes out.
    AppNameRequests requests;
    ASSERT_TRUE(requests.mayAsk("com.whatsapp"));
    requests.onConnect();
    requests.onFailed();
    EXPECT_TRUE(requests.mayAsk("com.whatsapp"));
}

TEST(AppNameRequests, SeveralReconnectsActLikeOne)
{
    AppNameRequests requests;
    requests.onAnswered("com.whatsapp");
    requests.onConnect();
    requests.onConnect();
    requests.onConnect();
    EXPECT_TRUE(requests.mayAsk("com.whatsapp"));
    requests.onAnswered("com.whatsapp");
    EXPECT_FALSE(requests.mayAsk("com.whatsapp"));
}
