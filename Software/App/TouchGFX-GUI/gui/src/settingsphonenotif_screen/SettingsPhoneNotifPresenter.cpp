#include <gui/settingsphonenotif_screen/SettingsPhoneNotifView.hpp>
#include <gui/settingsphonenotif_screen/SettingsPhoneNotifPresenter.hpp>

SettingsPhoneNotifPresenter::SettingsPhoneNotifPresenter(SettingsPhoneNotifView& v)
    : view(v)
{

}

void SettingsPhoneNotifPresenter::activate()
{
    model->resetIdleTimer();

    NotificationAppList apps;
    model->getNotificationApps(apps);
    view.setApps(apps);
}

void SettingsPhoneNotifPresenter::deactivate()
{

}

void SettingsPhoneNotifPresenter::saveAllApps(bool on)
{
    model->resetIdleTimer();
    model->notificationAllApps(on);
}

void SettingsPhoneNotifPresenter::saveApp(const std::string& appId, bool on)
{
    model->resetIdleTimer();
    model->notificationAppSet(appId, on);
}
