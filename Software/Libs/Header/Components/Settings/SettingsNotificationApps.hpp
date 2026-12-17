/**
 ******************************************************************************
 * @file    SettingsNotificationApps.hpp
 * @brief   Saved list of phone apps allowed to show notifications.
 ******************************************************************************
 */

#ifndef __SETTINGS_NOTIFICATION_APPS_HPP
#define __SETTINGS_NOTIFICATION_APPS_HPP

#include "SettingsManagerBase.hpp"
#include "NotificationAppList.hpp"

namespace Settings
{

/// Big enough for NotificationAppList::kMaxApps apps with the longest IDs and
/// names (about 140 bytes each as JSON).
constexpr size_t kNotificationAppsFileSize = 10 * 1024;

class NotificationApps
    : public Settings::ManagerBase<NotificationAppList, kNotificationAppsFileSize> {
public:
    /// File format version.
    static constexpr uint8_t kVersion = 1;

    static NotificationApps& GetInstance()
    {
        static NotificationApps sInstance;
        return sInstance;
    }

protected:
    bool parse(const char*          buff,
               size_t               length,
               NotificationAppList& settings) override;

    size_t create(const NotificationAppList& settings,
                  char*                      buff,
                  size_t                     length) override;

private:
    NotificationApps();
};

} /* namespace Settings */

#endif /* __SETTINGS_NOTIFICATION_APPS_HPP */
