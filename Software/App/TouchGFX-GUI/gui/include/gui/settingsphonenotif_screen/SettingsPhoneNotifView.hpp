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
 *
 * The rows are filled as the menu shows them (Menu::RowSource), so every
 * remembered app is listed, more than the menu's fixed rows.
 */
class SettingsPhoneNotifView : public SettingsPhoneNotifViewBase, private Menu::RowSource
{
public:
    SettingsPhoneNotifView();
    virtual ~SettingsPhoneNotifView() {}
    virtual void setupScreen();
    virtual void tearDownScreen();

    void setApps(const NotificationAppList& apps);
    /// The request for a fresh list could not be queued: ask again.
    void setRequestDue() { mRequestDue = true; }

protected:
    virtual void handleKeyEvent(uint8_t key) override;
    virtual void handleTickEvent() override;

private:
    NotificationAppList mApps;
    std::vector<std::string> mLabels;   ///< Name shown for each of mApps.apps
    bool mLoaded = false;               ///< setApps() has been called
    bool mRequestDue = false;           ///< A request for the list is still to be sent
    uint16_t mRetryTicks = 0;           ///< Ticks since the list was last asked for

    void fillRow(int16_t index, MenuItemSelected& sel, MenuItemNotSelected& notSel) override;
    void fillAllApps(MenuItemSelected& sel, MenuItemNotSelected& notSel);
    void fillApp(uint16_t row, MenuItemSelected& sel, MenuItemNotSelected& notSel);
    void updateRowCount();

    /// A name from NotificationAppList::displayNames(), as UTF-16.
    static void appLabel(const std::string& text,
                         touchgfx::Unicode::UnicodeChar* out, uint16_t outLen);
};

#endif // SETTINGSPHONENOTIFVIEW_HPP
