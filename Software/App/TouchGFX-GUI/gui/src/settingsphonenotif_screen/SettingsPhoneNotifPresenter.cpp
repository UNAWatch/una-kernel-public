#include <gui/settingsphonenotif_screen/SettingsPhoneNotifView.hpp>
#include <gui/settingsphonenotif_screen/SettingsPhoneNotifPresenter.hpp>

SettingsPhoneNotifPresenter::SettingsPhoneNotifPresenter(SettingsPhoneNotifView& v)
    : view(v)
{

}

void SettingsPhoneNotifPresenter::activate()
{
    model->resetIdleTimer();

    // The last copy at once, if there is one, then a fresh one: the backend
    // answers with onNotificationApps(). The screen never reads the settings
    // itself, so it cannot wait on a settings file being written.
    if (const auto& apps = model->notificationApps()) {
        view.setApps(*apps);
    }
    if (!model->requestNotificationApps()) {
        // Asked again by the view until it goes through.
        view.setRequestDue();
    }
}

void SettingsPhoneNotifPresenter::onNotificationApps()
{
    if (const auto& apps = model->notificationApps()) {
        view.setApps(*apps);
    }
}

bool SettingsPhoneNotifPresenter::requestApps()
{
    return model->requestNotificationApps();
}

void SettingsPhoneNotifPresenter::deactivate()
{

}

void SettingsPhoneNotifPresenter::saveAllApps(bool on)
{
    model->resetIdleTimer();
    if (!model->notificationAllApps(on)) {
        showSaved();
    }
}

void SettingsPhoneNotifPresenter::saveApp(const std::string& appId, bool on)
{
    model->resetIdleTimer();
    if (!model->notificationAppSet(appId, on)) {
        showSaved();
    }
}

void SettingsPhoneNotifPresenter::showSaved()
{
    // The request was not queued, so no answer will put the switch back:
    // show the last list the backend sent.
    if (const auto& apps = model->notificationApps()) {
        view.setApps(*apps);
    }
}
