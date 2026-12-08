#ifndef MENUITEMSELECTED_HPP
#define MENUITEMSELECTED_HPP

#include <gui_generated/containers/MenuItemSelectedBase.hpp>
#include <touchgfx/Unicode.hpp>
#include <touchgfx/widgets/Box.hpp>

class MenuItemSelected : public MenuItemSelectedBase
{
public:
    MenuItemSelected();
    virtual ~MenuItemSelected();

    virtual void initialize();

    void config(TypedTextId msgId);
    void config(touchgfx::Unicode::UnicodeChar *msg);

    void configToggle(TypedTextId msgId);
    void configToggle(touchgfx::Unicode::UnicodeChar *msg);

    void configTip(TypedTextId msgIdLeft, TypedTextId msgIdRight);
    void configTip(TypedTextId msgId, touchgfx::Unicode::UnicodeChar *msgTip);

    void configIcon(BitmapId iconId, TypedTextId msgId);
    void configIcon(BitmapId iconId, touchgfx::Unicode::UnicodeChar *msg);

    void configIcon(const uint8_t *pExtIcon, touchgfx::Unicode::UnicodeChar *msg);

    void setMsgTypedTextId(TypedTextId msgIdType);
    void setTipTypedTextId(TypedTextId msgIdType);

    /// How text too wide for the row is handled (default: not wrapped).
    /// With wrapping, the text is centred vertically and never taller than
    /// the row; WIDE_TEXT_WORDWRAP_ELLIPSIS ends cut-off text with "…" in fonts
    /// that have it.
    void setMsgWideTextAction(touchgfx::WideTextAction action);

    /// Width of the text beside the switch when it wraps: it stops short of
    /// the switch so cut-off text does not run into it.
    static constexpr int16_t kToggleWrapTextWidth = 122;

    void setToggle(bool state);
    bool getToggle();

    /// Thin lines along the row's top and/or bottom edge, to set it apart
    /// from the rows around it. Off by default; config*() turns them off,
    /// so call this after configuring the row.
    void setDividers(bool above, bool below);

    MenuItemSelected &operator=(const MenuItemSelected &other);

protected:
    enum ActiveStyle
    {
        STYLE_SIMPLE = 0,   // Center
        STYLE_TOGGLE,       // Text + toggle
        STYLE_TIP,          // Msg + tip
        STYLE_ICON,         // Icon + msg
        STYLE_ICON_EXT,     // External Icon + msg
    };

    ActiveStyle mStyle { };

    TypedTextId mMsgId = {TYPED_TEXT_INVALID};
    TypedTextId mMsgIdType = {TYPED_TEXT_INVALID};

    TypedTextId mMsgIdTip = {TYPED_TEXT_INVALID};
    TypedTextId mMsgIdTipType = {TYPED_TEXT_INVALID};

    touchgfx::WideTextAction mWideText = touchgfx::WIDE_TEXT_NONE;

    BitmapId mIconId = {BITMAP_INVALID};
    const uint8_t *mpExtIcon {};
    BitmapId mDynamicIconId = {BITMAP_INVALID};

    bool mDividerAbove = false;
    bool mDividerBelow = false;
    touchgfx::Box lineAbove;
    touchgfx::Box lineBelow;

    void reset();
    void alignTextY(TextArea &t) const;
    void updStyle();

};

#endif // MENUITEMSELECTED_HPP
