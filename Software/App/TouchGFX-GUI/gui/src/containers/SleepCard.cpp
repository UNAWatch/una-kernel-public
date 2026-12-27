#include <gui/containers/SleepCard.hpp>

#include <texts/TextKeysAndLanguages.hpp>
#include <gui/common/BacklightLabels.hpp>
#include <gui/common/GuiConfig.hpp>

SleepCard::SleepCard()
{
    setPosition(0, 0, 240, 240);
    setVisible(false);

    mBackground.setPosition(0, 0, 240, 240);
    mBackground.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    add(mBackground);

    auto place = [this](touchgfx::TextArea &area, touchgfx::TypedTextId id, int16_t y, int16_t h, touchgfx::colortype color) {
        area.setTypedText(touchgfx::TypedText(id));
        area.setPosition(0, y, 240, h);
        area.setColor(color);
        add(area);
    };
    place(mTitle,         T_TEXT_GOOD_MORNING,         36, 30, Gui::Config::Color::GRAY);
    place(mAsleep,        T_TMP_SEMIBOLD_35,           74, 50, Gui::Config::Color::WHITE);
    place(mEstimated,     T_TEXT_ESTIMATED,           118, 26, Gui::Config::Color::GRAY);
    place(mWindow,        T_TMP_SEMIBOLD_20,          150, 30, Gui::Config::Color::WHITE);
    place(mInterruptions, T_TMP_MEDIUM_18,            182, 28, Gui::Config::Color::GRAY);

    mAsleep.setWildcard(mAsleepText);
    mWindow.setWildcard(mWindowText);
    mInterruptions.setWildcard(mInterruptionsText);
}

void SleepCard::setNight(const SleepNight &night, bool twelveHour)
{
    const SleepNight shown = night.rounded();
    touchgfx::Unicode::snprintf(mAsleepText, kTextSize, "%d h %02d min", shown.asleepMin / 60, shown.asleepMin % 60);
    Gui::Labels::formatWindow(mWindowText, kTextSize, shown.startMin, shown.endMin, twelveHour);

    touchgfx::Unicode::snprintf(mInterruptionsText, kTextSize,
            touchgfx::TypedText(T_TEXT_INTERRUPTIONS).getText(), static_cast<unsigned>(shown.interruptions));
}
