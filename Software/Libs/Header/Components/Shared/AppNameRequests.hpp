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
 * IDs and names are compared as the settings list stores them
 * (NotificationAppList::normalize). An app whose ID is empty that way is
 * never asked about: the list does not keep it, so it would never get a name.
 *
 * Whether a name is wanted at all (the settings list has none for the app)
 * is decided elsewhere (NotificationService::AppNameQuery).
 *
 * Threads: onConnect() may be called from any thread. Everything else must
 * be called from one thread (the notification thread).
 ******************************************************************************
 */

#ifndef __APP_NAME_REQUESTS_HPP
#define __APP_NAME_REQUESTS_HPP

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "NotificationAppList.hpp"

class AppNameRequests {
public:
    /// Most apps remembered as answered with no name; the oldest is dropped.
    static constexpr size_t kMaxNoNameApps = 32;

    /// May the phone be asked for this app's name now?
    bool mayAsk(std::string_view appId)
    {
        // Start over if the phone connected since the last request.
        const uint32_t connects = mConnects.load(std::memory_order_acquire);
        if (connects != mSeenConnects) {
            mSeenConnects = connects;
            mFailed = false;
            mNoName.clear();
        }
        return allowed(normalizeId(appId));
    }

    /// The phone answered the request; name may be empty.
    void onAnswered(std::string_view appId, std::string_view name)
    {
        const std::string id = normalizeId(appId);
        // A name the settings list would store as empty counts as no name.
        if (!NotificationAppList::normalize(name, NotificationAppList::kMaxNameLen).empty() ||
                !allowed(id)) {
            return;
        }
        if (mNoName.size() >= kMaxNoNameApps) {
            mNoName.erase(mNoName.begin());
        }
        mNoName.push_back(id);
    }

    /// The phone did not answer the request.
    void onFailed() { mFailed = true; }

    /// The phone connected (again): forget everything before the next
    /// request. Safe to call from any thread, and never lost.
    void onConnect() { mConnects.fetch_add(1, std::memory_order_release); }

private:
    static std::string normalizeId(std::string_view appId)
    {
        return NotificationAppList::normalize(appId, NotificationAppList::kMaxIdLen);
    }

    bool allowed(const std::string &id) const
    {
        return !mFailed && !id.empty() &&
               std::find(mNoName.begin(), mNoName.end(), id) == mNoName.end();
    }

    std::atomic<uint32_t> mConnects {0};  ///< Connections so far (any thread)
    uint32_t mSeenConnects = 0;           ///< mConnects at the last request
    bool mFailed = false;
    std::vector<std::string> mNoName;     ///< Answered with no name, oldest first
};

#endif /* __APP_NAME_REQUESTS_HPP */
