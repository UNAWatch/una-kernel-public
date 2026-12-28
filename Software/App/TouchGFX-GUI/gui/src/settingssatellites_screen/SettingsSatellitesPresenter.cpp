#include <gui/settingssatellites_screen/SettingsSatellitesView.hpp>
#include <gui/settingssatellites_screen/SettingsSatellitesPresenter.hpp>

SettingsSatellitesPresenter::SettingsSatellitesPresenter(SettingsSatellitesView& v)
    : view(v)
{

}

void SettingsSatellitesPresenter::activate()
{
    // Set current menu position
    mLastGpsPowerMode = model->getLocalSettings().gpsPowerMode;
    view.setGpsPowerMode(mLastGpsPowerMode);

    // Reset idle timer
    model->resetIdleTimer();
}

void SettingsSatellitesPresenter::deactivate()
{

}

void SettingsSatellitesPresenter::saveGpsPowerMode(WatchSettingsLocal::GpsPowerMode mode)
{
    WatchSettingsLocal sett = model->getLocalSettings();
    sett.gpsPowerMode = mode;
    model->saveLocalSettings(sett);
    mLastGpsPowerMode = model->getLocalSettings().gpsPowerMode;
}

void SettingsSatellitesPresenter::onLocalSettings(const WatchSettingsLocal &sett)
{
    if (sett.gpsPowerMode != mLastGpsPowerMode) {
        mLastGpsPowerMode = sett.gpsPowerMode;
        view.setGpsPowerMode(mLastGpsPowerMode);
    }
}

void SettingsSatellitesPresenter::onLocalSettingsRejected(const WatchSettingsLocal &sett)
{
    mLastGpsPowerMode = sett.gpsPowerMode;
    view.setGpsPowerMode(mLastGpsPowerMode);
}