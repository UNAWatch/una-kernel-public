#include <gui/settingsclockformat_screen/SettingsClockFormatView.hpp>
#include <gui/settingsclockformat_screen/SettingsClockFormatPresenter.hpp>

SettingsClockFormatPresenter::SettingsClockFormatPresenter(SettingsClockFormatView& v)
    : view(v)
{

}

void SettingsClockFormatPresenter::activate()
{
    const WatchSettingsLocal::Clock& clock = model->getLocalSettings().clock;

    // The shared picker edits the time format, the date order, the time zone
    // or the language.
    switch (model->getClockPicker()) {
        case Model::ClockPicker::TIME_ZONE:
            view.configureTimeZone(clock.timeZone);
            break;
        case Model::ClockPicker::DATE_ORDER:
            view.configure(true);
            view.setSelection(static_cast<int16_t>(clock.dateOrder));
            break;
        case Model::ClockPicker::TIME_FORMAT:
            view.configure(false);
            view.setSelection(static_cast<int16_t>(clock.format));
            break;
        case Model::ClockPicker::LANGUAGE:
            view.configureLanguage();
            view.setSelection(static_cast<int16_t>(model->getLocalSettings().language));
            break;
    }

    // Reset idle timer
    model->resetIdleTimer();
}

void SettingsClockFormatPresenter::deactivate()
{

}

void SettingsClockFormatPresenter::saveFormat(WatchSettingsLocal::Clock::Format format)
{
    WatchSettingsLocal sett = model->getLocalSettings();
    sett.clock.format = format;
    model->saveLocalSettings(sett);
}

void SettingsClockFormatPresenter::saveDateOrder(WatchSettingsLocal::Clock::DateOrder order)
{
    WatchSettingsLocal sett = model->getLocalSettings();
    sett.clock.dateOrder = order;
    model->saveLocalSettings(sett);
}

void SettingsClockFormatPresenter::saveTimeZone(int16_t zone)
{
    WatchSettingsLocal sett = model->getLocalSettings();
    sett.clock.timeZone = zone;
    model->saveLocalSettings(sett);
}

void SettingsClockFormatPresenter::saveLanguage(WatchSettingsLocal::Language language)
{
    WatchSettingsLocal sett = model->getLocalSettings();
    sett.language = language;
    model->saveLocalSettings(sett);
}
