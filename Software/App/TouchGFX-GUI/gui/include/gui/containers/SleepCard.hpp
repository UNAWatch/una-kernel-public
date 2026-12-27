#ifndef SLEEPCARD_HPP
#define SLEEPCARD_HPP

#include <touchgfx/containers/Container.hpp>
#include <touchgfx/widgets/Box.hpp>
#include <touchgfx/widgets/TextArea.hpp>
#include <touchgfx/widgets/TextAreaWithWildcard.hpp>
#include <gui/model/Model.hpp>

/**
 * @brief   Last night, shown over the watch face in the morning.
 */
class SleepCard : public touchgfx::Container
{
public:
    SleepCard();

    void setNight(const SleepNight &night, bool twelveHour);

private:
    static constexpr uint16_t kTextSize = 32;

    touchgfx::Box      mBackground;
    touchgfx::TextArea mTitle;
    touchgfx::TextArea mEstimated;
    touchgfx::TextAreaWithOneWildcard mAsleep;
    touchgfx::TextAreaWithOneWildcard mWindow;
    touchgfx::TextAreaWithOneWildcard mInterruptions;
    touchgfx::Unicode::UnicodeChar mAsleepText[kTextSize] {};
    touchgfx::Unicode::UnicodeChar mWindowText[kTextSize] {};
    touchgfx::Unicode::UnicodeChar mInterruptionsText[kTextSize] {};
};

#endif // SLEEPCARD_HPP
