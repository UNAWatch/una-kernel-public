#include <gui/containers/WatchFace2.hpp>
#include <gui/model/Model.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <touchgfx/Color.hpp>

namespace
{

// "--" for a value that is not known.
void print(touchgfx::Unicode::UnicodeChar *buffer, uint16_t size, int value)
{
    if (value == FaceData::kNone) {
        touchgfx::Unicode::snprintf(buffer, size, "--");
    } else {
        touchgfx::Unicode::snprintf(buffer, size, "%d", value);
    }
}

void printTime(touchgfx::Unicode::UnicodeChar *buffer, uint16_t size, int minutes)
{
    if (minutes == FaceData::kNone) {
        touchgfx::Unicode::snprintf(buffer, size, "--");
    } else {
        touchgfx::Unicode::snprintf(buffer, size, "%d:%02d", minutes / 60, minutes % 60);
    }
}

} // namespace

WatchFace2::WatchFace2()
{
    // Grey label above a white value, 9 px apart, like KM over its value; the
    // value sits exactly where the sunset time does, the label where its icon
    // is.
    bikeLabel.setPosition(87, 199, 64, 15);
    bikeLabel.setColor(touchgfx::Color::getColorFromRGB(145, 145, 145));
    bikeLabel.setLinespacing(0);
    bikeLabel.setTypedText(touchgfx::TypedText(T_TEXT_WF_BIKE));
    bikeLabel.setVisible(false);
    add(bikeLabel);

    bikeText.setPosition(79, 208, 80, 28);
    bikeText.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    bikeText.setLinespacing(0);
    Unicode::snprintf(bikeTextBuffer, BIKETEXT_SIZE, "--");
    bikeText.setWildcard(bikeTextBuffer);
    bikeText.setTypedText(touchgfx::TypedText(T_TMP_MSPACE_24));
    bikeText.setVisible(false);
    add(bikeText);
}

void WatchFace2::initialize()
{
    WatchFace2Base::initialize();
}

void WatchFace2::showEbike(bool show)
{
    if (bikeText.isVisible() == show) {
        return;
    }
    setIcon.setVisible(!show);
    setText.setVisible(!show);
    bikeLabel.setVisible(show);
    bikeText.setVisible(show);
    // A hidden widget does not invalidate itself, so redraw the whole slot
    // the two pairs share: the sunset icon and the label sit at its top.
    touchgfx::Rect slot(79, 199, 80, 37);
    invalidateRect(slot);
}

// HomeView calls the next four on every face. This one has no activity bars,
// widget ring or alert icon, so there is nothing to draw.
void WatchFace2::setTopBarProgress(uint32_t, uint32_t)
{
}

void WatchFace2::setBotBarProgress(uint32_t, uint32_t)
{
}

void WatchFace2::setHomeWidget(const HomeWidgetData &)
{
}

void WatchFace2::setMuteAlerts(bool)
{
}

void WatchFace2::setTime(uint8_t h, uint8_t m, uint8_t s)
{
    clock.setTime(h, m, s);
}

void WatchFace2::setClockFormat(WatchSettingsLocal::Clock::Format format)
{
    clock.setFormat(format);
}

void WatchFace2::setClockSeconds(bool state)
{
    clock.setSeconds(state);
}

void WatchFace2::setClockDateOrder(WatchSettingsLocal::Clock::DateOrder order)
{
    clock.setDateOrder(order);
}

void WatchFace2::setDate(uint8_t m, uint8_t d, uint8_t wd)
{
    clock.setDate(m, d, wd);
}

void WatchFace2::setBatteryLevel(uint8_t level)
{
    Unicode::snprintf(batteryTextBuffer, BATTERYTEXT_SIZE, "%u", level);
    batteryText.invalidate();
}

void WatchFace2::setHeartRate(uint32_t bpm)
{
    if (bpm == 0) {
        Unicode::snprintf(pulseTextBuffer, PULSETEXT_SIZE, "--");
    } else {
        Unicode::snprintf(pulseTextBuffer, PULSETEXT_SIZE, "%u", static_cast<unsigned>(bpm));
    }
    pulseText.invalidate();
}

void WatchFace2::setFaceData(const FaceData &data)
{
    printTime(riseTextBuffer, RISETEXT_SIZE, data.sunriseMin);
    printTime(setTextBuffer, SETTEXT_SIZE, data.sunsetMin);
    print(restTextBuffer, RESTTEXT_SIZE, data.restingHr);
    print(hpaTextBuffer, HPATEXT_SIZE, data.hPa);
    print(altTextBuffer, ALTTEXT_SIZE, data.altitudeM);
    print(tempTextBuffer, TEMPTEXT_SIZE, data.degC);
    print(kcalTextBuffer, KCALTEXT_SIZE, data.kcal);
    if (data.walkedM == FaceData::kNone) {
        print(kmTextBuffer, KMTEXT_SIZE, data.walkedM);
    } else {
        Unicode::snprintf(kmTextBuffer, KMTEXT_SIZE, "%d,%d", data.walkedM / 1000, data.walkedM % 1000 / 100);
    }

    if (data.hasEbike()) {
        if (data.ebikePct == FaceData::kEbikeNoReading) {
            Unicode::snprintf(bikeTextBuffer, BIKETEXT_SIZE, "--");
        } else {
            Unicode::snprintf(bikeTextBuffer, BIKETEXT_SIZE, "%d", data.ebikePct);
        }
    }
    showEbike(data.hasEbike());

    riseText.invalidate();
    setText.invalidate();
    bikeText.invalidate();
    restText.invalidate();
    hpaText.invalidate();
    altText.invalidate();
    tempText.invalidate();
    kcalText.invalidate();
    kmText.invalidate();
}
