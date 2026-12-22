/**
 ******************************************************************************
 * @file    AppNameRequests.hpp
 * @brief   When to ask an Android phone for an app's display name.
 ******************************************************************************
 * NotificationService asks the phone for an app's name (CANS
 * ATTRIBUTE_ID_APP_NAME) in a request of its own. These are the rules for
 * when it may, kept apart from the BLE code so they can be tested on a host:
 *
 *  - Each app is asked about at most once per connection, whatever the
 *    answer. A name the phone sends is normally kept by the settings list,
 *    which then stops wanting one; but the phone may send no name, and the
 *    list may not be able to keep the app (it is full of switched-off
 *    apps). Without this rule either would cost a round trip on every
 *    notification from that app.
 *  - A request is sent after the app's notification has been passed on, but
 *    one the phone does not answer still holds up the next notification for
 *    the request timeout. So after the phone fails to answer, or rejects a
 *    request, no more are sent until it reconnects. A request that could not
 *    be sent at all (the link was busy) is not a failure: the app is asked
 *    about again on its next notification.
 *  - At most kMaxAskedApps apps are asked about per connection. Past that,
 *    no more requests are sent until the phone reconnects: forgetting an
 *    app asked about earlier would let it be asked about again.
 *  - A reconnect starts over: the phone app may have been updated.
 *
 * App IDs are compared as the settings list stores them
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

#ifndef APP_NAME_REQUESTS_HPP
#define APP_NAME_REQUESTS_HPP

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
    /// Most apps asked about per connection; then no more until reconnect.
    static constexpr size_t kMaxAskedApps = 32;

    /// May the phone be asked for this app's name now?
    bool mayAsk(std::string_view appId)
    {
        // Start over if the phone connected since the last request.
        startOverIfNew(connection());
        return allowed(normalizeId(appId));
    }

    /// The connection a request goes out on. Read just before sending it and
    /// passed back with its result, so the result counts against the link it
    /// came from: a reconnect after mayAsk() and before the request would
    /// otherwise wipe a failure on the new link at the next mayAsk().
    uint32_t connection() const { return mConnects.load(std::memory_order_acquire); }

    /// The phone answered the request sent on `sentOn`, with or without a name.
    void onAnswered(std::string_view appId, uint32_t sentOn)
    {
        startOverIfNew(sentOn);
        const std::string id = normalizeId(appId);
        if (!allowed(id)) {
            return;
        }
        mAsked.push_back(id);
    }

    /// The phone did not answer the request sent on `sentOn`, or rejected it.
    void onFailed(uint32_t sentOn)
    {
        startOverIfNew(sentOn);
        mFailed = true;
    }

    /// The phone connected (again): forget everything before the next
    /// request. Safe to call from any thread, and never lost.
    void onConnect() { mConnects.fetch_add(1, std::memory_order_release); }

private:
    static std::string normalizeId(std::string_view appId)
    {
        return NotificationAppList::normalize(appId, NotificationAppList::kMaxIdLen);
    }

    /// Forget the last connection's answers and failure once one newer than
    /// it is seen. A result from the connection already seen changes nothing
    /// here: one from an older link stays cleared by the reset.
    void startOverIfNew(uint32_t connects)
    {
        if (connects != mSeenConnects) {
            mSeenConnects = connects;
            mFailed = false;
            mAsked.clear();
        }
    }

    bool allowed(const std::string &id) const
    {
        return !mFailed && !id.empty() && mAsked.size() < kMaxAskedApps &&
               std::find(mAsked.begin(), mAsked.end(), id) == mAsked.end();
    }

    std::atomic<uint32_t> mConnects {0};  ///< Connections so far (any thread)
    uint32_t mSeenConnects = 0;           ///< Connection the state below is for
    bool mFailed = false;
    std::vector<std::string> mAsked;      ///< Answered on this connection
};

#endif // APP_NAME_REQUESTS_HPP
