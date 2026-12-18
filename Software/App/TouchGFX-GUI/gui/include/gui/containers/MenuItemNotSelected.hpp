#ifndef MENUITEMNOTSELECTED_HPP
#define MENUITEMNOTSELECTED_HPP

#include <gui_generated/containers/MenuItemNotSelectedBase.hpp>
#include <touchgfx/Unicode.hpp>
#include <touchgfx/widgets/Box.hpp>

class MenuItemNotSelected : public MenuItemNotSelectedBase
{
public:
    MenuItemNotSelected();
    virtual ~MenuItemNotSelected() {}

    virtual void initialize();

    void config(TypedTextId msgId);
    void config(touchgfx::Unicode::UnicodeChar *msg);

    void configTip(TypedTextId msgId, TypedTextId msgIdTip);
    void configTip(TypedTextId msgId, touchgfx::Unicode::UnicodeChar *msgTip);
    void configTip(touchgfx::Unicode::UnicodeChar *msg, TypedTextId msgIdTip);

    void configIcon(BitmapId iconId, TypedTextId msgId);
    void configIcon(BitmapId iconId, touchgfx::Unicode::UnicodeChar *msg);

    void setMsgTypedTextId(TypedTextId msgIdType);
    void setTipTypedTextId(TypedTextId msgIdType);
    void setTipColor(touchgfx::colortype color);

    /// How text too wide for the row is handled (default: not wrapped). With
    /// an ellipsis action, the text of a row with a tip is kept to one line,
    /// clear of the round screen edge, and ends with "…" if cut off (use a
    /// font that has it, such as T_TMP_SEMIBOLD_18). Call after config*().
    void setMsgWideTextAction(touchgfx::WideTextAction action);

    /// Thin lines along the row's top and/or bottom edge, to set it apart
    /// from the rows around it. Off by default; config*() turns them off,
    /// so call this after configuring the row.
    void setDividers(bool above, bool below);

    MenuItemNotSelected &operator=(const MenuItemNotSelected &other);

protected:

    enum ActiveStyle
    {
        STYLE_SIMPLE = 0,   // Center
        STYLE_TIP,          // Msg + tip
        STYLE_ICON,         // Icon + msg
    };

    ActiveStyle mStyle { };

    TypedTextId mMsgId = {TYPED_TEXT_INVALID};
    TypedTextId mMsgIdType = {TYPED_TEXT_INVALID};

    TypedTextId mMsgIdTip = {TYPED_TEXT_INVALID};
    TypedTextId mMsgIdTipType = {TYPED_TEXT_INVALID};
    touchgfx::colortype mTipColor {};

    BitmapId mIconId = {BITMAP_INVALID};

    touchgfx::WideTextAction mWideText = touchgfx::WIDE_TEXT_NONE;
    int16_t mTextHeight = 0;    ///< The text's height as laid out in the designer

    bool mDividerAbove = false;
    bool mDividerBelow = false;
    touchgfx::Box lineAbove;
    touchgfx::Box lineBelow;

    void reset();
    void updStyle();
};

#endif // MENUITEMNOTSELECTED_HPP
