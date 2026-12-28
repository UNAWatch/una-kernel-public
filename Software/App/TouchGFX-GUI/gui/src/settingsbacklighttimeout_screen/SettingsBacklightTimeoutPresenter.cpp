#include <gui/settingsbacklighttimeout_screen/SettingsBacklightTimeoutView.hpp>
#include <gui/settingsbacklighttimeout_screen/SettingsBacklightTimeoutPresenter.hpp>

SettingsBacklightTimeoutPresenter::SettingsBacklightTimeoutPresenter(SettingsBacklightTimeoutView& v)
    : view(v)
{

}

void SettingsBacklightTimeoutPresenter::activate()
{
    mLastTimeoutS = model->getLocalSettings().backlight.timeoutS;
    view.setTimeout(mLastTimeoutS);

    // Reset idle timer
    model->resetIdleTimer();
}

void SettingsBacklightTimeoutPresenter::deactivate()
{

}

void SettingsBacklightTimeoutPresenter::saveTimeout(uint8_t seconds)
{
    WatchSettingsLocal sett = model->getLocalSettings();
    sett.backlight.timeoutS = seconds;
    model->saveLocalSettings(sett);
    mLastTimeoutS = model->getLocalSettings().backlight.timeoutS;
}

void SettingsBacklightTimeoutPresenter::onLocalSettings(const WatchSettingsLocal &sett)
{
    if (sett.backlight.timeoutS != mLastTimeoutS) {
        mLastTimeoutS = sett.backlight.timeoutS;
        view.setTimeout(mLastTimeoutS);
    }
}

void SettingsBacklightTimeoutPresenter::onLocalSettingsRejected(const WatchSettingsLocal &sett)
{
    mLastTimeoutS = sett.backlight.timeoutS;
    view.setTimeout(mLastTimeoutS);
}
