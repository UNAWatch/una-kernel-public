#include <gui/containers/MenuItemSelected.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <gui/common/GuiConfig.hpp>

namespace
{
constexpr int16_t kDividerInset     = 30;  // keeps the line clear of the round edge
constexpr int16_t kDividerThickness = 2;
}

MenuItemSelected::MenuItemSelected()
{

}

MenuItemSelected::~MenuItemSelected()
{
    // Delete bitmap
    if (mDynamicIconId != BITMAP_INVALID) {
        Bitmap::dynamicBitmapDelete(mDynamicIconId);
    }
}

void MenuItemSelected::initialize()
{
    MenuItemSelectedBase::initialize();

    reset();
    mMsgIdType = text.getTypedText().getId();
    mMsgIdTipType = textTip.getTypedText().getId();

    const int16_t lineWidth = getWidth() - 2 * kDividerInset;
    lineAbove.setPosition(kDividerInset, 0, lineWidth, kDividerThickness);
    lineBelow.setPosition(kDividerInset, getHeight() - kDividerThickness, lineWidth, kDividerThickness);
    lineAbove.setColor(Gui::Config::Color::GRAY);
    lineBelow.setColor(Gui::Config::Color::GRAY);
    lineAbove.setVisible(false);
    lineBelow.setVisible(false);
    add(lineAbove);
    add(lineBelow);
}

void MenuItemSelected::setDividers(bool above, bool below)
{
    mDividerAbove = above;
    mDividerBelow = below;
}

void MenuItemSelected::config(TypedTextId msgId)
{
    reset();

    mMsgId = msgId;
    mStyle = STYLE_SIMPLE;
}

void MenuItemSelected::config(touchgfx::Unicode::UnicodeChar *msg)
{
    reset();

    if (msg != nullptr) {
        Unicode::snprintf(textBuffer, TEXT_SIZE, "%s", msg);
    }
    mStyle = STYLE_SIMPLE;
}

void MenuItemSelected::configToggle(TypedTextId msgId)
{
    reset();

    mMsgId = msgId;
    mStyle = STYLE_TOGGLE;
}

void MenuItemSelected::configToggle(touchgfx::Unicode::UnicodeChar *msg)
{
    reset();

    if (msg != nullptr) {
        Unicode::snprintf(textBuffer, TEXT_SIZE, "%s", msg);
    }
    mStyle = STYLE_TOGGLE;
}

void MenuItemSelected::configTip(TypedTextId msgId, TypedTextId msgIdTip)
{
    reset();

    mMsgId = msgId;
    mMsgIdTip = msgIdTip;
    mStyle = STYLE_TIP;
}

void MenuItemSelected::configTip(TypedTextId msgId, touchgfx::Unicode::UnicodeChar *msgTip)
{
    reset();

    mMsgId = msgId;
    if (msgTip != nullptr) {
        Unicode::snprintf(textTipBuffer, TEXTTIP_SIZE, "%s", msgTip);
    }
    mStyle = STYLE_TIP;
}

void MenuItemSelected::configIcon(BitmapId iconId, TypedTextId msgId)
{
    reset();

    mIconId = iconId;
    mMsgId = msgId;
    mStyle = STYLE_ICON;
}

void MenuItemSelected::configIcon(BitmapId iconId, touchgfx::Unicode::UnicodeChar *msg)
{
    reset();

    mIconId = iconId;
    if (msg != nullptr) {
        Unicode::snprintf(textBuffer, TEXT_SIZE, "%s", msg);
    }
    mStyle = STYLE_ICON;
}

void MenuItemSelected::configIcon(const uint8_t *pExtIcon, touchgfx::Unicode::UnicodeChar *msg)
{
    reset();

    mpExtIcon = pExtIcon;

    if (msg != nullptr) {
        Unicode::snprintf(textBuffer, TEXT_SIZE, "%s", msg);
    }
    mStyle = STYLE_ICON_EXT;
}

void MenuItemSelected::setMsgTypedTextId(TypedTextId msgIdType)
{
    if (msgIdType != TYPED_TEXT_INVALID) {
        mMsgIdType = msgIdType;
    } else {
        mMsgIdType = T_TMP_SEMIBOLD_30;
    }
}

void MenuItemSelected::setTipTypedTextId(TypedTextId msgIdType)
{
    if (msgIdType != TYPED_TEXT_INVALID) {
        mMsgIdTipType = msgIdType;
    } else {
        mMsgIdTipType = T_TMP_ITALIC_18;
    }
}

void MenuItemSelected::setToggle(bool state)
{
    toggleSwitch.setState(state);
}

bool MenuItemSelected::getToggle()
{
    return toggleSwitch.getState();
}

void MenuItemSelected::reset()
{
    mStyle = STYLE_SIMPLE;

    mMsgId = TYPED_TEXT_INVALID;
    mMsgIdType = T_TMP_SEMIBOLD_30;
    textBuffer[0] = 0;

    mMsgIdTip = TYPED_TEXT_INVALID;
    mMsgIdTipType = T_TMP_ITALIC_18;
    textTipBuffer[0] = 0;

    mWideText = touchgfx::WIDE_TEXT_NONE;

    mDividerAbove = false;
    mDividerBelow = false;

    mIconId = BITMAP_INVALID;
    mpExtIcon = nullptr;
}

void MenuItemSelected::alignTextY(TextArea &t) const
{
    t.resizeHeightToCurrentText();
    // Wrapped text: at most two lines (more crowd the row), and never taller
    // than the row. Text cut off this way ends in "..." (the *_ELLIPSIS
    // wide-text actions). Rows that do not wrap are left as they were, so
    // taller text there stays centred rather than cut at the bottom.
    if (mWideText != touchgfx::WIDE_TEXT_NONE) {
        const int16_t lineHeight = t.getTypedText().getFont()->getHeight();
        const int16_t twoLines = 2 * lineHeight + t.getLinespacing();
        const int16_t maxHeight = twoLines < getHeight() ? twoLines : getHeight();
        if (t.getHeight() > maxHeight) {
            t.setHeight(maxHeight);
        }
    }
    int16_t h = t.getHeight();
    t.setY((getHeight() - h) / 2);
}

void MenuItemSelected::updStyle()
{
    if (mMsgId != TYPED_TEXT_INVALID) {
        Unicode::snprintf(textBuffer, TEXT_SIZE, "%s", touchgfx::TypedText(mMsgId).getText());
    }

    if (mMsgIdTip != TYPED_TEXT_INVALID) {
        Unicode::snprintf(textTipBuffer, TEXTTIP_SIZE, "%s", touchgfx::TypedText(mMsgIdTip).getText());
    }

    if (mMsgIdType != TYPED_TEXT_INVALID) {
        text.setTypedText(touchgfx::TypedText(mMsgIdType));
    }

    if (mMsgIdTipType != TYPED_TEXT_INVALID) {
        textTip.setTypedText(touchgfx::TypedText(mMsgIdTipType));
    }

    text.setWideTextAction(mWideText);

    if (mIconId != BITMAP_INVALID) {
        icon.setBitmap(touchgfx::Bitmap(mIconId));
    } else if (mpExtIcon != nullptr ) {
        // Delete previous bitmap
        if (mDynamicIconId != BITMAP_INVALID) { 
            Bitmap::dynamicBitmapDelete(mDynamicIconId);
        }
        // Create (16bit) dynamic bitmap
        mDynamicIconId = Bitmap::dynamicBitmapCreateExternal(App::kIconWH, App::kIconWH, mpExtIcon, Bitmap::ABGR2222);
        icon.setBitmap(Bitmap(mDynamicIconId));
    }

    switch (mStyle) {
        case STYLE_SIMPLE:
            text.setVisible(true);
            text.setWidth(getWidth());
            text.setX(0);
            alignTextY(text);

            toggleSwitch.setVisible(false);
            textTip.setVisible(false);
            icon.setVisible(false);
            break;

        case STYLE_TOGGLE:
            // Text that may be cut short with "..." stops a little before
            // the switch, so the two do not run together.
            text.setWidth(mWideText == touchgfx::WIDE_TEXT_NONE ? 130 : kToggleWrapTextWidth);
            text.setX(21);
            alignTextY(text);

            toggleSwitch.setVisible(true);
            textTip.setVisible(false);
            icon.setVisible(false);
            break;

        case STYLE_TIP:
            text.setVisible(true);
            text.setWidth(getWidth());
            text.setX(0);
            text.setY(2);

            toggleSwitch.setVisible(false);
            textTip.setVisible(true);
            icon.setVisible(false);
            break;

        case STYLE_ICON:
        case STYLE_ICON_EXT:
            text.setVisible(true);
            text.setWidth(153);
            text.setX(87);
            alignTextY(text);

            toggleSwitch.setVisible(false);
            textTip.setVisible(false);
            icon.setVisible(true);
            break;

        default:  
            break;
    }

    lineAbove.setVisible(mDividerAbove);
    lineBelow.setVisible(mDividerBelow);

    text.invalidate();
    textTip.invalidate();
    toggleSwitch.invalidate();
    icon.invalidate();
    lineAbove.invalidate();
    lineBelow.invalidate();
}

MenuItemSelected &MenuItemSelected::operator=(const MenuItemSelected &other)
{
    if (this != &other) {
        mStyle = other.mStyle;

        mMsgId = other.mMsgId;
        mMsgIdType = other.mMsgIdType;
        mWideText = other.mWideText;
        mDividerAbove = other.mDividerAbove;
        mDividerBelow = other.mDividerBelow;
        Unicode::strncpy(textBuffer, other.textBuffer, TEXT_SIZE);

        mMsgIdTip = other.mMsgIdTip;
        mMsgIdTipType = other.mMsgIdTipType;
        Unicode::strncpy(textTipBuffer, other.textTipBuffer, TEXTTIP_SIZE);

        mIconId = other.mIconId;
        mpExtIcon = other.mpExtIcon;

        toggleSwitch.setState(other.toggleSwitch.getState());

        updStyle();
    }
    return *this;
}

void MenuItemSelected::setMsgWideTextAction(touchgfx::WideTextAction action)
{
    mWideText = action;
}
