#ifndef PHONENOTIFICATIONVIEW_HPP
#define PHONENOTIFICATIONVIEW_HPP

#include <gui_generated/phonenotification_screen/PhoneNotificationViewBase.hpp>
#include <gui/phonenotification_screen/PhoneNotificationPresenter.hpp>

class PhoneNotificationView : public PhoneNotificationViewBase
{
public:
    PhoneNotificationView();
    virtual ~PhoneNotificationView() {}
    virtual void setupScreen();
    virtual void tearDownScreen();

    /// How long a notification stays up, with the screen lit:
    /// WatchSettingsLocal::notifTimeS. Call it before setNotification():
    /// it applies from the next notification shown.
    void setTimeout(uint8_t seconds);
    void setNotification(std::shared_ptr<PhoneNotification> notification);

    void removed(uint32_t uid, bool all);
    uint32_t getUid();
    bool isCall();

protected:
    uint8_t mTimeoutS = WatchSettingsLocal::kNotifTimesS[0];
    uint16_t mCounter = GUI_CONFIG_MS_2_TICKS(mTimeoutS * 1000);
    std::shared_ptr<PhoneNotification> mNotification;

    static const uint16_t skIncominCallPeriod = GUI_CONFIG_MS_2_TICKS(2 * 1000);
    uint16_t mIncominCallCounter = skIncominCallPeriod;
    /// A call is not timed out: each ring lights the screen this long.
    static constexpr uint32_t skCallLightMs = 1000;

    virtual void handleTickEvent() override;
    virtual void handleKeyEvent(uint8_t key) override;

    void setCategoryStyle(PhoneNotification::Category category);
    void fillActiveCallTime();
    bool isHigherPriority(PhoneNotification::Category n, PhoneNotification::Category o);

    
};

#endif // PHONENOTIFICATIONVIEW_HPP
