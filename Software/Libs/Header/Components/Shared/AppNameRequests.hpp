/**
 ******************************************************************************
 * @file    AppNameRequests.hpp
 * @brief   When to ask an Android phone for an app's display name.
 ******************************************************************************
 * NotificationService asks the phone for an app's name (CANS
 * ATTRIBUTE_ID_APP_NAME) in a request of its own. These are the rules for
 * when it may, kept apart from the BLE code so they can be tested on a host:
 *
 *  - A request the phone does not answer stalls the notification for the
 *    request timeout, so after one failure no more are sent until the phone
 *    reconnects.
 *  - A phone may answer with no name. Such an app is not asked about again
 *    until the phone reconnects, or every notification from it would cost a
 *    round trip.
 *  - A reconnect starts over: the phone app may have been updated.
 *
 * Whether a name is wanted at all (the settings list has none for the app)
 * is decided elsewhere (NotificationService::AppNameQuery).
 ******************************************************************************
 */

#ifndef __APP_NAME_REQUESTS_HPP
#define __APP_NAME_REQUESTS_HPP

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

class AppNameRequests {
public:
    /// Most apps remembered as answered with no name; the oldest is dropped.
    static constexpr size_t kMaxNoNameApps = 32;

    /// May the phone be asked for this app's name now?
    bool mayAsk(std::string_view appId) const
    {
        return !mFailed &&
               std::find(mNoName.begin(), mNoName.end(), appId) == mNoName.end();
    }

    /// The phone answered the request; name may be empty.
    void onAnswered(std::string_view appId, std::string_view name)
    {
        if (!name.empty() || appId.empty() || !mayAsk(appId)) {
            return;
        }
        if (mNoName.size() >= kMaxNoNameApps) {
            mNoName.erase(mNoName.begin());
        }
        mNoName.emplace_back(appId);
    }

    /// The phone did not answer the request.
    void onFailed() { mFailed = true; }

    /// The phone connected (again): forget everything.
    void onConnect()
    {
        mFailed = false;
        mNoName.clear();
    }

private:
    bool mFailed = false;
    std::vector<std::string> mNoName;   ///< Answered with no name, oldest first
};

#endif /* __APP_NAME_REQUESTS_HPP */
