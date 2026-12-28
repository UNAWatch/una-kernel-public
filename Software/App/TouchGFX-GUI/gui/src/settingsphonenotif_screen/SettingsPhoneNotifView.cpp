#include <gui/settingsphonenotif_screen/SettingsPhoneNotifView.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <gui/containers/MenuItemSelected.hpp>
#include <touchgfx/TypedText.hpp>

namespace
{
namespace Ids = Gui::Config::Menu::Top::Settings::Phone::Notifications;

constexpr uint16_t kLabelLen = 32;   // the menu items' text buffer size

/// Does every word of the text fit on one line this wide in this font?
bool wordsFit(const touchgfx::Unicode::UnicodeChar* text, const touchgfx::Font* font, uint16_t width)
{
    uint16_t word = 0;
    for (; *text != 0; ++text) {
        if (*text == ' ') {
            word = 0;
            continue;
        }
        word += font->getCharWidth(*text);
        if (word > width) {
            return false;
        }
    }
    return true;
}
}

SettingsPhoneNotifView::SettingsPhoneNotifView()
{

}

void SettingsPhoneNotifView::setupScreen()
{
    SettingsPhoneNotifViewBase::setupScreen();

    menu.setTitle(T_TEXT_NOTIF_DOT_UC);
    menu.setInfoMsgColor(Gui::Config::Color::MENU_NOT_SELECTED_TIP_ON);
    menu.setRowSource(this);

    updateRowCount();
    // Nothing to show until the backend's copy of the list comes (setApps):
    // the switches would only be a guess.
    menu.showListContent(mLoaded);
    menu.invalidate();
}

void SettingsPhoneNotifView::tearDownScreen()
{
    menu.setRowSource(nullptr);
    SettingsPhoneNotifViewBase::tearDownScreen();
}

void SettingsPhoneNotifView::setApps(const NotificationAppList& apps)
{
    // A new copy can come while the screen is up (a switch saved, a new app
    // seen): keep the cursor on the app it was on, wherever that app now is.
    const int16_t oldItem = static_cast<int16_t>(menu.getSelectedItem());
    std::string selectedId;
    if (mLoaded && oldItem >= Ids::ID_FIRST_APP &&
            oldItem < Ids::ID_FIRST_APP + static_cast<int16_t>(mApps.apps.size())) {
        selectedId = mApps.apps[oldItem - Ids::ID_FIRST_APP].id;
    }

    mApps = apps;
    // A to Z; every remembered app, as rows are filled as they are shown.
    mApps.apps = apps.sortedForDisplay(Menu::skMaxSourcedItems - 1);
    // A UTF-8 byte is never more than one character, so names that fit in
    // kLabelLen - 1 bytes keep their bracketed part in the row's buffer.
    mLabels = NotificationAppList::displayNames(mApps.apps, kLabelLen - 1);

    updateRowCount();

    if (!mLoaded) {
        mLoaded = true;
        menu.showListContent(true);
    } else if (!selectedId.empty() && !mApps.allApps) {
        // (With All apps on there are no app rows: updateRowCount() has put
        // the cursor on All apps.)
        for (size_t i = 0; i < mApps.apps.size(); ++i) {
            if (mApps.apps[i].id == selectedId) {
                // Against the cursor as it is now, not oldItem: updateRowCount()
                // may have moved it (a scroll still under way is resolved
                // against the new row count) while the app kept its row.
                const int16_t item = Ids::ID_FIRST_APP + static_cast<int16_t>(i);
                if (item != static_cast<int16_t>(menu.getSelectedItem())) {
                    menu.snapToItem(item);
                }
                break;
            }
        }
    }
    menu.invalidate();
}

void SettingsPhoneNotifView::fillRow(int16_t index, MenuItemSelected& sel, MenuItemNotSelected& notSel)
{
    if (index == Ids::ID_ALL_APPS) {
        fillAllApps(sel, notSel);
    } else if (index >= Ids::ID_FIRST_APP &&
               index < Ids::ID_FIRST_APP + static_cast<int16_t>(mApps.apps.size())) {
        fillApp(static_cast<uint16_t>(index - Ids::ID_FIRST_APP), sel, notSel);
    }
}

void SettingsPhoneNotifView::fillAllApps(MenuItemSelected& sel, MenuItemNotSelected& notSel)
{
    MenuItemSelected* pS = &sel;
    MenuItemNotSelected* pN = &notSel;

    pS->configToggle(T_TEXT_ALL_APPS);
    pS->setMsgTypedTextId(T_TMP_SEMIBOLD_25);
    pS->setToggle(mApps.allApps);

    pN->configTip(T_TEXT_ALL_APPS, mApps.allApps ? T_TEXT_ON_UC : T_TEXT_OFF_UC);
    pN->setTipColor(mApps.allApps ? Gui::Config::Color::MENU_NOT_SELECTED_TIP_ON
                                  : Gui::Config::Color::MENU_NOT_SELECTED_TIP_OFF);

    // Set "All apps" apart from the app list while the list is shown. Lines
    // on both sides: the list wraps round, so the last app sits above it.
    const bool dividers = !mApps.allApps;
    pS->setDividers(dividers, dividers);
    pN->setDividers(dividers, dividers);
}

void SettingsPhoneNotifView::fillApp(uint16_t row, MenuItemSelected& sel, MenuItemNotSelected& notSel)
{
    const NotificationAppList::App& app = mApps.apps[row];

    touchgfx::Unicode::UnicodeChar label[kLabelLen];
    appLabel(mLabels[row], label, kLabelLen);

    MenuItemSelected* pS = &sel;
    MenuItemNotSelected* pN = &notSel;

    // Long names go on two lines, broken between words. A word too long for
    // a line is broken anywhere instead, or it would be cut off at both ends.
    const touchgfx::Font* font = touchgfx::TypedText(T_TMP_SEMIBOLD_18).getFont();
    const bool fits = wordsFit(label, font, MenuItemSelected::kToggleWrapTextWidth);

    pS->configToggle(label);
    pS->setMsgTypedTextId(T_TMP_SEMIBOLD_18);
    pS->setMsgWideTextAction(fits ? touchgfx::WIDE_TEXT_WORDWRAP_ELLIPSIS
                                  : touchgfx::WIDE_TEXT_CHARWRAP_ELLIPSIS);
    pS->setToggle(app.allowed);

    // One line, ending in "..." if cut off (this font has the character).
    pN->configTip(label, app.allowed ? T_TEXT_ON_UC : T_TEXT_OFF_UC);
    pN->setMsgTypedTextId(T_TMP_SEMIBOLD_18);
    pN->setMsgWideTextAction(touchgfx::WIDE_TEXT_WORDWRAP_ELLIPSIS);
    pN->setTipColor(app.allowed ? Gui::Config::Color::MENU_NOT_SELECTED_TIP_ON
                                : Gui::Config::Color::MENU_NOT_SELECTED_TIP_OFF);
}

void SettingsPhoneNotifView::handleTickEvent()
{
    SettingsPhoneNotifViewBase::handleTickEvent();

    // Until a list has come, ask for it again now and then: an answer with no
    // list (the backend could not read the settings) leaves nothing to show,
    // and no other answer comes while the rows are hidden. With the last copy
    // shown, ask again only while the request could not be queued: the
    // backend resends a list it could not read or send itself.
    static constexpr uint16_t kRetryTicks = GUI_CONFIG_MS_2_TICKS(1000);
    if (mLoaded && !mRequestDue) {
        return;
    }
    if (++mRetryTicks >= kRetryTicks) {
        mRetryTicks = 0;
        mRequestDue = !presenter->requestApps();
    }
}

void SettingsPhoneNotifView::updateRowCount()
{
    if (mApps.allApps) {
        // Every app is shown, so the per-app switches would do nothing.
        menu.setNumberOfItems(1);
        menu.setInfoMsg(TYPED_TEXT_INVALID);
    } else {
        menu.setNumberOfItems(1 + static_cast<int16_t>(mApps.apps.size()));
        menu.setInfoMsg(mApps.apps.empty() ? T_TEXT_NO_APPS : TYPED_TEXT_INVALID);
    }

    // setNumberOfItems() puts the side bar back at the top and keeps the
    // cursor where it was, which may now be past the last row: keep the
    // cursor on a row, and the side bar on the cursor.
    const int16_t rows = menu.getNumberOfItems();
    int16_t item = static_cast<int16_t>(menu.getSelectedItem());
    if (item >= rows) {
        item = rows - 1;
    }
    menu.snapToItem(item);
}

void SettingsPhoneNotifView::appLabel(const std::string& text,
                                      touchgfx::Unicode::UnicodeChar* out, uint16_t outLen)
{
    const uint16_t n = touchgfx::Unicode::fromUTF8(
            reinterpret_cast<const uint8_t*>(text.c_str()), out, outLen - 1);
    out[n] = 0;
}

void SettingsPhoneNotifView::handleKeyEvent(uint8_t key)
{
    if (key == Gui::Config::Button::L1) {
        menu.selectPrev();
    }

    if (key == Gui::Config::Button::L2) {
        menu.selectNext();
    }

    // A switch is flipped at once so the press is felt, and saved by the
    // backend, which answers with the list as saved (setApps): a switch it
    // could not save goes back.
    if (key == Gui::Config::Button::R1 && mLoaded) {
        const int16_t item = static_cast<int16_t>(menu.getSelectedItem());

        if (item == Ids::ID_ALL_APPS) {
            mApps.allApps = !mApps.allApps;
            updateRowCount();
            presenter->saveAllApps(mApps.allApps);
        } else if (item >= Ids::ID_FIRST_APP &&
                   item < Ids::ID_FIRST_APP + static_cast<int16_t>(mApps.apps.size())) {
            NotificationAppList::App& app = mApps.apps[item - Ids::ID_FIRST_APP];
            app.allowed = !app.allowed;
            presenter->saveApp(app.id, app.allowed);
        }
        menu.invalidate();   // refills the rows shown from mApps
    }

    if (key == Gui::Config::Button::R2) {
        application().gotoSettingsPhone2ScreenNoTransition();
    }
}
