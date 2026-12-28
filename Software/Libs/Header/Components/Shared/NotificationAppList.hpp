/**
 ******************************************************************************
 * @file    NotificationAppList.hpp
 * @brief   Which phone apps may show notifications on the watch.
 ******************************************************************************
 * The watch cannot ask the phone which apps are installed (ANCS has no such
 * query), so the list is built from the notifications themselves: every app
 * that sends one is recorded. The user then picks from apps that have
 * actually notified them.
 *
 * With allApps on (the default) every notification is shown, exactly as
 * before this list existed. With it off, each app's own switch decides. A
 * new app starts switched on, so nothing is hidden until the user turns an
 * app off; only the apps the user switched off are blocked.
 *
 * This class holds no files, locks or clocks: the caller passes the time in
 * and saves the list when a call reports a change (see
 * Settings::NotificationApps).
 ******************************************************************************
 */

#ifndef NOTIFICATION_APP_LIST_HPP
#define NOTIFICATION_APP_LIST_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

class NotificationAppList {
public:
    /// Most apps remembered. When full, the switched-on app seen longest ago
    /// makes room for a new one; if every app is switched off, the one seen
    /// longest ago does, so a new app always gets a row.
    static constexpr size_t kMaxApps = 64;

    /// Longest app ID and name kept, in bytes. iOS sends at most 32 bytes of
    /// the app ID already (NotificationService asks for no more).
    static constexpr size_t kMaxIdLen   = 64;
    static constexpr size_t kMaxNameLen = 32;

    /// A seen app's time is only refreshed once it is this old, so a chatty
    /// app does not rewrite the settings file on every notification.
    static constexpr uint32_t kSeenResolutionSec = 60 * 60;

    struct App {
        std::string id;          ///< Bundle ID (iOS) or package name (Android)
        std::string name;        ///< Display name; empty when the phone sent none
        uint32_t    lastSeen = 0;///< UTC seconds of its latest notification
        bool        allowed  = true;  ///< Switched on (new apps start on)

        bool operator==(const App& o) const
        {
            return id == o.id && name == o.name &&
                   lastSeen == o.lastSeen && allowed == o.allowed;
        }
    };

    /// Show every app's notifications (the list is then ignored).
    bool allApps = true;

    /// Apps seen, in no particular order. Use sortedForDisplay() to display.
    std::vector<App> apps;

    /**
     * @brief   May this app's notification be shown?
     * @note    An app not in the list is allowed, like a newly seen one.
     */
    bool isAllowed(std::string_view appId) const;

    /**
     * @brief   Record a notification from an app.
     * @param   appId   App ID from the notification. Empty IDs are ignored.
     * @param   name    Display name, or empty if unknown. A non-empty name
     *                  replaces the stored one.
     * @param   now     Current UTC time in seconds.
     * @return  true if the list changed and should be saved.
     */
    bool recordSeen(std::string_view appId, std::string_view name, uint32_t now);

    /**
     * @brief   Switch an app on or off.
     * @note    Switching off an app that is not in the list adds it, switched
     *          off: it may have been dropped to make room while the settings
     *          screen still showed it.
     * @param   now     Current UTC time in seconds, recorded if the app is added.
     * @return  true if that changed anything.
     */
    bool setAllowed(std::string_view appId, bool allowed, uint32_t now = 0);

    /// Remove an app from the list. Returns true if it was there.
    bool forget(std::string_view appId);

    /// Find an app, or nullptr.
    const App* find(std::string_view appId) const;

    /// The apps, most recently seen first (ties by ID), for the settings list.
    std::vector<App> sortedByLastSeen() const;

    /**
     * @brief   The apps for the settings list: A to Z by displayName(), case
     *          ignored (ties by ID).
     * @param   maxCount    Most apps the list can show. If there are more, the
     *                      ones seen most recently are kept.
     */
    std::vector<App> sortedForDisplay(size_t maxCount) const;

    bool operator==(const NotificationAppList& o) const
    {
        return allApps == o.allApps && apps == o.apps;
    }
    bool operator!=(const NotificationAppList& o) const { return !(*this == o); }

private:
    App* findMutable(std::string_view appId);

public:
    /**
     * @brief   The form an ID or name is stored and matched in: control
     *          characters, quotes and backslashes removed (the settings file
     *          is JSON, and its writer does not escape control characters),
     *          then cut to maxLen bytes without splitting a UTF-8 character.
     */
    static std::string normalize(std::string_view s, size_t maxLen);

    /**
     * @brief   The name to show the user for an app.
     * @note    In order: the name the phone sent, unless it is just the app
     *          ID again (some phones do that); a built-in name for common
     *          app IDs ("com.google.android.apps.messaging" -> "Messages");
     *          otherwise the maker or brand from the ID, capitalised
     *          ("com.acme.android.tracker" -> "Acme").
     */
    static std::string displayName(const App& app);

    /**
     * @brief   The names to show for a list of apps, in the same order:
     *          displayName() for each, except that apps whose names would be
     *          the same (case ignored) get the part of their ID that tells
     *          them apart added in brackets: "com.acme.tracker" and
     *          "com.acme.notes" give "Acme (Tracker)" and "Acme (Notes)".
     *          If that still leaves two labels the same (counting names
     *          that needed no brackets), each gets its full ID instead.
     * @param   maxLen  Longest name with a part in brackets, in bytes. The name
     *          is shortened before the brackets ("Averylongna… (Beta)") so the
     *          part that tells it apart is kept; if that part alone is too long,
     *          its end is kept ("A… (…qrstuvwxyzabx1)").
     */
    static std::vector<std::string> displayNames(const std::vector<App>& apps,
                                                 size_t maxLen = SIZE_MAX);

    /// The built-in name for a common app ID, or nullptr.
    static const char* knownName(std::string_view appId);
};

#endif // NOTIFICATION_APP_LIST_HPP
