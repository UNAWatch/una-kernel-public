/**
 ******************************************************************************
 * @file    SettingsNotificationApps.cpp
 * @brief   Saved list of phone apps allowed to show notifications.
 ******************************************************************************
 *
 * @code{.json}
 * {
 *   "version": 1,
 *   "allApps": false,
 *   "apps": [
 *     { "id": "com.whatsapp", "name": "WhatsApp", "seen": 1796650000, "on": true },
 *     { "id": "com.instagram.android", "name": "Instagram", "seen": 1796640000, "on": false }
 *   ]
 * }
 * @endcode
 */

#include "SettingsNotificationApps.hpp"

#define LOG_MODULE_PRX      "Settings.NotifApps"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "Logger.h"

#include "main.h"
#include "SDK/JSON/JsonStreamReader.hpp"
#include "SDK/JSON/JsonStreamWriter.hpp"
#include "JsonText.hpp"

#include <cstdio>
#include <cstring>
#include <string_view>

namespace Settings
{

NotificationApps::NotificationApps()
    : Settings::ManagerBase<NotificationAppList, kNotificationAppsFileSize>(
            SETTINGS_NOTIFICATION_APPS_FILE_FULL_PATH)
{
}

bool NotificationApps::parse(const char*          buff,
                             size_t               length,
                             NotificationAppList& settings)
{
    SDK::JsonStreamReader r {buff, length};
    if (!r.validate()) {
        LOG_ERROR("JSON is invalid\n");
        return false;
    }

    uint8_t fileVersion = 0;
    if (r.get("version", fileVersion) && fileVersion > kVersion) {
        LOG_WARNING("notification apps v%u newer than supported v%u; best-effort parse\n",
                fileVersion, kVersion);
    }

    // Build into a fresh list so a bad file never leaves a half-read one.
    NotificationAppList list;
    r.get("allApps", list.allApps);

    size_t count = 0;
    if (r.getArrayLength("apps", count)) {
        for (size_t i = 0; i < count && list.apps.size() < NotificationAppList::kMaxApps; ++i) {
            char query[24];
            std::string_view id;
            snprintf(query, sizeof(query), "apps[%u].id", static_cast<unsigned>(i));
            if (!r.get(query, id)) {
                continue;
            }

            NotificationAppList::App app;
            // The reader hands back the text as written: decode its escapes
            // first, or an ID written as "com\u002ewhatsapp" by hand would
            // never match the app (JsonText.hpp).
            app.id = NotificationAppList::normalize(JsonText::unescape(id),
                    NotificationAppList::kMaxIdLen);
            if (app.id.empty() || list.find(app.id) != nullptr) {
                continue;
            }

            std::string_view name;
            snprintf(query, sizeof(query), "apps[%u].name", static_cast<unsigned>(i));
            if (r.get(query, name)) {
                app.name = NotificationAppList::normalize(JsonText::unescape(name),
                        NotificationAppList::kMaxNameLen);
            }
            snprintf(query, sizeof(query), "apps[%u].seen", static_cast<unsigned>(i));
            r.get(query, app.lastSeen);
            snprintf(query, sizeof(query), "apps[%u].on", static_cast<unsigned>(i));
            r.get(query, app.allowed);

            list.apps.push_back(std::move(app));
        }
    }

    settings = std::move(list);
    return true;
}

size_t NotificationApps::create(const NotificationAppList& settings,
                                char*                      buff,
                                size_t                     length)
{
    SDK::JsonStreamWriter w {buff, length};
    w.startMap();

    w.add("version", kVersion);
    w.add("allApps", settings.allApps);

    w.startArray("apps", settings.apps.size());
    for (const auto& app : settings.apps) {
        SDK::JsonStreamWriter::MapScope m{w};
        w.add("id", std::string_view(app.id));
        w.add("name", std::string_view(app.name));
        w.add("seen", app.lastSeen);
        w.add("on", app.allowed);
    }
    w.endArray();

    w.endMap();

    if (w.isError()) {
        LOG_ERROR("Failed to create JSON\n");
        return 0;
    }

    return strlen(buff);
}

} /* namespace Settings */
