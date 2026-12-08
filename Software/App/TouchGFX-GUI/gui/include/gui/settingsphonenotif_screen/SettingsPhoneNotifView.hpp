#ifndef SETTINGSPHONENOTIFVIEW_HPP
#define SETTINGSPHONENOTIFVIEW_HPP

#include <gui_generated/settingsphonenotif_screen/SettingsPhoneNotifViewBase.hpp>
#include <gui/settingsphonenotif_screen/SettingsPhoneNotifPresenter.hpp>

/**
 * Settings > Phone > Notifications.
 *
 * Row 0 is "All apps". While it is ON every app's notifications are shown and
 * the app rows are hidden. Turning it OFF lists the apps that have sent
 * notifications, A to Z by name, each with its own ON/OFF switch. Apps
 * start ON, so turning "All apps" off hides nothing until an app is switched
 * off. Every change is saved at once.
 */
class SettingsPhoneNotifView : public SettingsPhoneNotifViewBase
{
public:
    SettingsPhoneNotifView();
    virtual ~SettingsPhoneNotifView() {}
    virtual void setupScreen();
    virtual void tearDownScreen();

    void setApps(const NotificationAppList& apps);

protected:
    virtual void handleKeyEvent(uint8_t key) override;

private:
    /// App rows the menu can hold after the "All apps" row.
    static constexpr uint16_t kMaxAppRows = Menu::skMaxNumberOfItems - 1;

    NotificationAppList mApps;
    std::vector<std::string> mLabels;   ///< Name shown for each of mApps.apps

    void showAllApps();
    void showApp(uint16_t row);
    void updateRowCount();

    /// A name from NotificationAppList::displayNames(), as UTF-16.
    static void appLabel(const std::string& text,
                         touchgfx::Unicode::UnicodeChar* out, uint16_t outLen);
};

#endif // SETTINGSPHONENOTIFVIEW_HPP
