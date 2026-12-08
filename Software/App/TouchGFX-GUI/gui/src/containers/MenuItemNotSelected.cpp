#include <gui/containers/MenuItemNotSelected.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <gui/common/GuiConfig.hpp>

namespace
{
constexpr int16_t kDividerInset     = 30;  // keeps the line clear of the round edge
constexpr int16_t kDividerThickness = 2;
constexpr int16_t kEdgeInset        = 36;  // keeps one-line text clear of the round edge
}

MenuItemNotSelected::MenuItemNotSelected()
{
    // The designer's text height, read here because the wheel copies rows
    // (and lays them out) before initialize() runs.
    mTextHeight = text.getHeight();
}

void MenuItemNotSelected::initialize()
{
    MenuItemNotSelectedBase::initialize();

    reset();
    mMsgIdType = text.getTypedText().getId();
    mMsgIdTipType = textTip.getTypedText().getId();
    mTipColor = textTip.getColor();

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

void MenuItemNotSelected::setMsgWideTextAction(touchgfx::WideTextAction action)
{
    mWideText = action;
}

void MenuItemNotSelected::setDividers(bool above, bool below)
{
    mDividerAbove = above;
    mDividerBelow = below;
}

void MenuItemNotSelected::config(TypedTextId msgId)
{
    reset();

    mMsgId = msgId;
    mStyle = STYLE_SIMPLE;
}

void MenuItemNotSelected::config(touchgfx::Unicode::UnicodeChar *msg)
{
    reset();

    if (msg != nullptr) {
        Unicode::snprintf(textBuffer, TEXT_SIZE, "%s", msg);
    }
    mStyle = STYLE_SIMPLE;
}

void MenuItemNotSelected::configTip(TypedTextId msgId, TypedTextId msgIdTip)
{
    reset();

    mMsgId = msgId;
    mMsgIdTip = msgIdTip;
    mStyle = STYLE_TIP;
}

void MenuItemNotSelected::configTip(TypedTextId msgId, touchgfx::Unicode::UnicodeChar *msgTip)
{
    reset();

    mMsgId = msgId;
    if (msgTip != nullptr) {
        Unicode::snprintf(textTipBuffer, TEXTTIP_SIZE, "%s", msgTip);
    }
    mStyle = STYLE_TIP;
}

void MenuItemNotSelected::configTip(touchgfx::Unicode::UnicodeChar *msg, TypedTextId msgIdTip)
{
    reset();

    if (msg != nullptr) {
        Unicode::snprintf(textBuffer, TEXT_SIZE, "%s", msg);
    }
    mMsgIdTip = msgIdTip;
    mStyle = STYLE_TIP;
}

void MenuItemNotSelected::configIcon(BitmapId iconId, TypedTextId msgId)
{
    reset();

    mIconId = iconId;
    mMsgId = msgId;
    mStyle = STYLE_ICON;
}

void MenuItemNotSelected::configIcon(BitmapId iconId, touchgfx::Unicode::UnicodeChar *msg)
{
    reset();

    mIconId = iconId;
    if (msg != nullptr) {
        Unicode::snprintf(textBuffer, TEXT_SIZE, "%s", msg);
    }
    mStyle = STYLE_ICON;
}

void MenuItemNotSelected::setMsgTypedTextId(TypedTextId msgIdType)
{
    if (msgIdType != TYPED_TEXT_INVALID) {
        mMsgIdType = msgIdType;
    } else { 
        mMsgIdType = T_TMP_MEDIUM_18;
    }
}

void MenuItemNotSelected::setTipTypedTextId(TypedTextId msgIdType)
{
    if (msgIdType != TYPED_TEXT_INVALID) {
        mMsgIdTipType = msgIdType;
    } else {
        mMsgIdTipType = T_TMP_ITALIC_18;
    }
}

void MenuItemNotSelected::reset()
{
    mStyle = STYLE_SIMPLE;

    mMsgId = TYPED_TEXT_INVALID;
    mMsgIdType = T_TMP_MEDIUM_18;
    textBuffer[0] = 0;

    mMsgIdTip = TYPED_TEXT_INVALID;
    mMsgIdTipType = T_TMP_ITALIC_18;
    textTipBuffer[0] = 0;

    mWideText = touchgfx::WIDE_TEXT_NONE;

    mDividerAbove = false;
    mDividerBelow = false;

    mIconId = BITMAP_INVALID;
}

void MenuItemNotSelected::setTipColor(touchgfx::colortype color)
{
    mTipColor = color;
}

void MenuItemNotSelected::updStyle()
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

    if (mIconId != BITMAP_INVALID) {
        icon.setBitmap(touchgfx::Bitmap(mIconId));
    }

    textTip.setColor(mTipColor);

    text.setWideTextAction(mWideText);
    text.setHeight(mTextHeight);

    switch (mStyle) {
        case STYLE_SIMPLE:
            text.setVisible(true);
            text.setWidth(getWidth());
            text.setX(0);
            textTip.setVisible(false);
            icon.setVisible(false);
            break;
        case STYLE_TIP:
            text.setVisible(true);
            if (mWideText == touchgfx::WIDE_TEXT_NONE) {
                text.setWidth(getWidth());
                text.setX(0);
            } else {
                text.setWidth(getWidth() - 2 * kEdgeInset);
                text.setX(kEdgeInset);
                text.setHeight(text.getTypedText().getFont()->getHeight());   // one line
            }
            textTip.setVisible(true);
            icon.setVisible(false);
            break;
        case STYLE_ICON:
            text.setVisible(true);
            text.setWidth(100);
            text.setX(102);
            textTip.setVisible(false);
            icon.setVisible(true);
            break;
        default:
            break;
    };

    lineAbove.setVisible(mDividerAbove);
    lineBelow.setVisible(mDividerBelow);

    text.invalidate();
    textTip.invalidate();
    icon.invalidate();
    lineAbove.invalidate();
    lineBelow.invalidate();
}



MenuItemNotSelected &MenuItemNotSelected::operator=(const MenuItemNotSelected &other)
{
    if (this != &other) {
        mStyle = other.mStyle;

        mMsgId = other.mMsgId;
        mMsgIdType = other.mMsgIdType;
        Unicode::strncpy(textBuffer, other.textBuffer, TEXT_SIZE);

        mMsgIdTip = other.mMsgIdTip;
        mMsgIdTipType = other.mMsgIdTipType;
        Unicode::strncpy(textTipBuffer, other.textTipBuffer, TEXTTIP_SIZE);
        mTipColor = other.mTipColor;
        mDividerAbove = other.mDividerAbove;
        mDividerBelow = other.mDividerBelow;
        mWideText = other.mWideText;

        mIconId = other.mIconId;

        updStyle();
    }
    return *this;
}
