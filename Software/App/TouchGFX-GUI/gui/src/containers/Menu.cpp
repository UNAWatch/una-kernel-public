#include <gui/containers/Menu.hpp>


Menu::Menu() : 
    mAnimationEndCb(this, &Menu::scrollWheelAnimationEndCb)
{
    
}

void Menu::initialize()
{
    MenuBase::initialize();

    // Default buttons state
    buttons.setL1(Buttons::NONE);
    buttons.setL2(Buttons::NONE);
    buttons.setR1(Buttons::AMBER);
    buttons.setR2(Buttons::WHITE);

    for (int i = 0; i < skMaxNumberOfItems; i++) {
        mSelItems[i].initialize();
        mNotSelItems[i].initialize();
    }

    wheel.setAnimationEndedCallback(mAnimationEndCb);
}

void Menu::invalidate()
{
    for (int i = 0; i < wheel.getNumberOfItems(); i++) {
        wheel.itemChanged(i);
    }
    wheel.invalidate();
}

void Menu::setRowSource(RowSource* source)
{
    mRowSource = source;
}

void Menu::setNumberOfItems(int16_t numberOfItems)
{
    const int16_t maxItems = (mRowSource != nullptr) ? skMaxSourcedItems : skMaxNumberOfItems;
    if (numberOfItems <= maxItems) {
        // A circular wheel repeats items to fill the slots above/below the
        // centre; with a single item that renders as duplicate entries. Only
        // wrap when there is more than one item.
        wheel.setCircular(numberOfItems > 1);
        wheel.setNumberOfItems(numberOfItems);
        sideBar.setCount(numberOfItems);
    }
}

int16_t Menu::getNumberOfItems()
{
    return wheel.getNumberOfItems();
}

void Menu::setTitle(TypedTextId msgId)
{
    title.set(msgId);
}

void Menu::showTitle(bool state)
{
    title.setVisible(state);
    title.invalidate();
}

void Menu::setBackground(BitmapId iconId)
{
    backgroung.setBitmap(touchgfx::Bitmap(iconId));
    backgroung.invalidate();
}

void Menu::showBackground(bool state)
{
    backgroung.setVisible(state);
    backgroung.invalidate();
}

void Menu::showListContent(bool state)
{
    wheel.setVisible(state);
    sideBar.setVisible(state);
    backgroung.setVisible(state);
    wheel.invalidate();
    sideBar.invalidate();
    backgroung.invalidate();
}

void Menu::setInfoMsg(TypedTextId msgId)
{
    if (msgId != TYPED_TEXT_INVALID) {
        Unicode::snprintf(infoBuffer, INFO_SIZE, "%s", touchgfx::TypedText(msgId).getText());
        info.setVisible(true);
    } else { 
        info.setVisible(false);
    }
    info.invalidate();
}

void Menu::setInfoMsg(uint16_t count, TypedTextId msgId)
{
    Unicode::snprintf(infoBuffer, INFO_SIZE, "%u %s", count, touchgfx::TypedText(msgId).getText());
    info.setVisible(true);
    info.invalidate();
}

void Menu::setInfoMsgColor(touchgfx::colortype color)
{
    info.setColor(color);
    info.invalidate();
}

Buttons &Menu::getButtons()
{
    return buttons;
}

void Menu::selectNext()
{
    if (wheel.getNumberOfItems() <= 1) {
        return;
    }

    int16_t p = wheel.getSelectedItem() + 1;
    wheel.animateToItem(p, Gui::Config::kMenuAnimationSteps);
    sideBar.animateToId(p, Gui::Config::kMenuAnimationSteps);
}

void Menu::selectPrev()
{
    if (wheel.getNumberOfItems() <= 1) {
        return;
    }

    int16_t p = wheel.getSelectedItem() - 1;
    wheel.animateToItem(p, Gui::Config::kMenuAnimationSteps);
    sideBar.animateToId(p, Gui::Config::kMenuAnimationSteps);
}

void Menu::selectItem(int16_t itemIndex)
{
    if (wheel.getNumberOfItems() <= 1) {
        return;
    }

    wheel.animateToItem(itemIndex, 0);
    sideBar.setActiveId(wheel.getSelectedItem());
}

void Menu::snapToItem(int16_t itemIndex)
{
    wheel.animateToItem(itemIndex, 0);   // 0 steps = instant, no scroll-in
    sideBar.setActiveId(wheel.getSelectedItem());
}

uint16_t Menu::getSelectedItem()
{
    return wheel.getSelectedItem();
}

ScrollWheelWithSelectionStyle &Menu::getWheel()
{
    return wheel;
}

MenuItemSelected *Menu::getSelectedItem(int16_t itemIndex)
{
    if (itemIndex < skMaxNumberOfItems) {
        return &mSelItems[itemIndex];
    }

    return nullptr;
}

MenuItemNotSelected *Menu::getNotSelectedItem(int16_t itemIndex)
{
    if (itemIndex < skMaxNumberOfItems) {
        return &mNotSelItems[itemIndex];
    }

    return nullptr;
}

int16_t Menu::slotFor(int16_t itemIndex)
{
    if (mRowSource == nullptr) {
        return itemIndex;
    }
    const int16_t slot = itemIndex % skMaxNumberOfItems;
    mRowSource->fillRow(itemIndex, mSelItems[slot], mNotSelItems[slot]);
    return slot;
}

void Menu::wheelUpdateItem(MenuItemNotSelected &item, int16_t itemIndex)
{
    item = mNotSelItems[slotFor(itemIndex)];
}

void Menu::wheelUpdateCenterItem(MenuItemSelected &item, int16_t itemIndex)
{
    item = mSelItems[slotFor(itemIndex)];
}

void Menu::scrollWheelAnimationEndCb()
{

}
