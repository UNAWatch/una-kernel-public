#ifndef SETTINGSPHONENOTIFPRESENTER_HPP
#define SETTINGSPHONENOTIFPRESENTER_HPP

#include <gui/model/ModelListener.hpp>
#include <mvp/Presenter.hpp>

#include <string>

using namespace touchgfx;

class SettingsPhoneNotifView;

/**
 * Settings > Phone > Notifications: which phone apps may show notifications.
 */
class SettingsPhoneNotifPresenter : public touchgfx::Presenter, public ModelListener
{
public:
    SettingsPhoneNotifPresenter(SettingsPhoneNotifView& v);

    virtual void activate();
    virtual void deactivate();

    virtual ~SettingsPhoneNotifPresenter() {}

    virtual void onIdleTimeout() override { model->application().gotoHomeScreenNoTransition(); }
    virtual void onNotificationApps() override;

    void saveAllApps(bool on);
    void saveApp(const std::string& appId, bool on);
    /// Ask the backend for the list again. False if the request could not
    /// be queued.
    bool requestApps();

private:
    /// Show the last list the backend sent (a switch that could not be sent
    /// goes back).
    void showSaved();

public:

private:
    SettingsPhoneNotifPresenter();

    SettingsPhoneNotifView& view;
};

#endif // SETTINGSPHONENOTIFPRESENTER_HPP
