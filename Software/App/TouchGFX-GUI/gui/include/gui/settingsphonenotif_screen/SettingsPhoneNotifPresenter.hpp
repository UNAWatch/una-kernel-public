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

private:
    SettingsPhoneNotifPresenter();

    SettingsPhoneNotifView& view;
};

#endif // SETTINGSPHONENOTIFPRESENTER_HPP
