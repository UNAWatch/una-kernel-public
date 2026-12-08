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

TEST(AppNameRequests, KeepsAskingAboutAppsThatGotAName)
{
    // A named app is not asked about again, but by the settings list (it has
    // a name now), not by these rules.
    AppNameRequests requests;
    requests.onAnswered("com.whatsapp", "WhatsApp");
    EXPECT_TRUE(requests.mayAsk("com.whatsapp"));
}

TEST(AppNameRequests, DoesNotAskAgainAboutAnAppAnsweredWithNoName)
{
    AppNameRequests requests;
    requests.onAnswered("com.whatsapp", "");
    EXPECT_FALSE(requests.mayAsk("com.whatsapp"));
    EXPECT_TRUE(requests.mayAsk("com.slack"));
}

TEST(AppNameRequests, AsksAgainAboutAnAppAnsweredWithNoNameAfterAReconnect)
{
    AppNameRequests requests;
    requests.onAnswered("com.whatsapp", "");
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

TEST(AppNameRequests, AFailedRequestIsNotRememberedAsNoName)
{
    // Only an answer with no name marks the app; a failure stops all
    // requests until reconnect and then leaves no trace.
    AppNameRequests requests;
    requests.onFailed();
    requests.onAnswered("com.whatsapp", "");    // ignored while failed
    requests.onConnect();
    EXPECT_TRUE(requests.mayAsk("com.whatsapp"));
}

TEST(AppNameRequests, RemembersAtMostTheNewestAppsWithNoName)
{
    AppNameRequests requests;
    for (size_t i = 0; i <= AppNameRequests::kMaxNoNameApps; ++i) {
        requests.onAnswered("com.app" + std::to_string(i), "");
    }
    // The oldest was dropped, so it may be asked about once more.
    EXPECT_TRUE(requests.mayAsk("com.app0"));
    for (size_t i = 1; i <= AppNameRequests::kMaxNoNameApps; ++i) {
        EXPECT_FALSE(requests.mayAsk("com.app" + std::to_string(i))) << i;
    }
}
