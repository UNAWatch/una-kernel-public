/**
 ******************************************************************************
 * @file    NotificationService.hpp
 * @brief   Custom Notification Service (CNS).
 ******************************************************************************
 *
 ******************************************************************************
 */

#ifndef __COMPONENT_BLE_SERVICE_CNS_HPP
#define __COMPONENT_BLE_SERVICE_CNS_HPP

#include <memory>
#include <array>

#include "IBle.hpp"
#include "ClientANCS.hpp"
#include "ParserANCS.hpp"
#include "ParserCANS.hpp"
#include "PhoneNotification.hpp"
#include "AppNameRequests.hpp"
#include "Observer.hpp"
#include "OS.hpp"

namespace Ble
{

/**
 * @brief   Custom Notification Service (CNS).
 */
class NotificationService : virtual public Interface::IBle::StatusCallback,
        virtual public Interface::IBle::CharacteristicCallback,
        public ClientANCS::Callback {
public:

    class Callback {
    public:
        virtual void onNotificationAdd(std::shared_ptr<PhoneNotification> &notification, bool isNew){}
        virtual void onNotificationRemove(uint32_t uid){}
        virtual void onNotificationRemoveAll(){}
        /// An Android app's display name, fetched after its notification was
        /// passed on (see AppNameQuery). Called on the notification thread.
        virtual void onAppName(const std::string &appId, const std::string &name){}
    protected:
        virtual ~Callback() = default;
    };

    /**
     * @brief   Decides whether to ask the phone for an app's display name.
     * @note    Called on the notification thread. The name is asked for after
     *          the notification has been passed on, but the round trip still
     *          holds up the next notification, so answer yes only for apps
     *          whose name is not known yet.
     */
    class AppNameQuery {
    public:
        virtual bool wantsAppName(const std::string &appId) = 0;
    protected:
        virtual ~AppNameQuery() = default;
    };

    /**
     * @brief   Constructor.
     * @param   ble: BLE instance.
     */
    NotificationService(Interface::IBle &ble);

    /**
     * @brief   Destructor.
     */
    virtual ~NotificationService();

    void enablePhoneNotification(bool en);

    void attachCallback(Callback *pCallback);

    void detachCallback(Callback *pCallback);

    /// Set who decides when to fetch Android app names; nullptr for never.
    void setAppNameQuery(AppNameQuery *pQuery) { mAppNameQuery = pQuery; }

    bool positiveAction(const std::shared_ptr<PhoneNotification> &notification);

    bool negativeAction(const std::shared_ptr<PhoneNotification> &notification);

private:

    Interface::IBle &mBle;

    ServiceHandle mSrvAndr { };
    CharacteristicHandle mChrAndrNotify  { };
    CharacteristicHandle mChrAndrComRsp { };

    bool mNotificationEnabled = false;

    bool mPhoneNotificationEnabled = false;

    uint32_t mChrAndrNotifyRxCRC = 0;

    AppNameQuery *mAppNameQuery = nullptr;

    /// When the phone may be asked for an app's name (see AppNameRequests).
    AppNameRequests mAppNameRequests;

    /// Observer for callbacks.
    Observer::Holder<NotificationService::Callback, 5> mObserver;


    struct NotifInfo {
        PhoneNotification::Platform platform;
        uint8_t action;
        uint8_t category;
        uint32_t uid;
    };

    enum EventID {
      EVT_ID_NOTIF = 0,
      EVT_ID_CONNECT,
      EVT_ID_DISCONNECT,
    };

    struct QueueEvent {
        EventID evtID;
        uint32_t repeatCnt;
        union {
            NotifInfo notification;
        };
    };

    OS::Queue<QueueEvent, 50> mInNotifQueue;

    OS::Thread<NotificationService, 5*1024> mThread;

    struct Flag {
        static constexpr uint32_t AttrFetchSuccess   = (1 << 0);
        static constexpr uint32_t AttrFetchFail   = (1 << 1);
        static constexpr uint32_t AncsReady   = (1 << 2);
        static constexpr uint32_t LinkDown   = (1 << 3);
    };
    OS::EventFlags mFlags;
    static constexpr uint16_t skTimeout = 1*1000;  // TODO: Set small timeout after testing
    ///< Bound on how long a fetch waits for ANCS to become usable before it is
    ///< dropped (best-effort: a stale notification is skipped as old anyway).
    static constexpr uint32_t skAncsReadyWaitMs = 10*1000;

    ANCS::AttributeParser mParserIOS;
    CANS::AttributeParser mParserANDROID;

    static constexpr uint16_t skBufferSize = 2048;
    uint8_t mBuffer[skBufferSize] {};
    uint16_t mBufferLen = 0;

    /// Action requests (answer, decline, clear) are built here, not in
    /// mBuffer: they come from the GUI's handler on the Backend thread, and
    /// mBuffer may be holding an attribute request or the phone's answer to
    /// one on the notification thread. ANCS needs 6 bytes, CANS 5.
    uint8_t mActionBuffer[16] {};

    /**
   * @copydoc Interface::IBle::StatusCallback::onConnect()
     */
    virtual void onConnect(const Ble::Address &addr) override;

    /**
     * @copydoc Interface::IBle::StatusCallback::onDisconnect()
     */
    virtual void onDisconnect(uint8_t reason) override;

    /**
     * @copydoc Interface::IBle::CharacteristicCallback::onNotifyIndicate()
     */
    virtual void onNotifyIndicate(Ble::CharacteristicHandle chrHandle,
            bool notify, bool indicate) override;

    /**
     * @copydoc Interface::IBle::CharacteristicCallback::onWrite()
     */
    virtual void onWrite(Ble::CharacteristicHandle chrHandle,
            const uint8_t *pData, uint16_t len) override;

    /**
     * @copydoc Ble::ClientANCS::Callback::onNotifSource()
     */
    virtual void onNotifSource(const uint8_t *pData, uint16_t len) override;

    /**
     * @copydoc Ble::ClientANCS::Callback::onDataSource()
     */
    virtual void onDataSource(const uint8_t *pData, uint16_t len) override;

    /**
     * @copydoc Ble::ClientANCS::Callback::onReady()
     */
    virtual void onReady() override;


    void thread();

    bool notifHandler(const NotifInfo &notif);

    bool iosFetchAttr(ANCS::AttrInfo *attrs, uint16_t attrCount,
            std::shared_ptr<PhoneNotification> notification);
    PhoneNotification::Category iosGetCategory(ANCS::CategoryID id);

    /// @param  pNoAnswer: if given, set true when the request was sent and the
    ///         phone did not answer or rejected it, false otherwise (also when
    ///         the request could not be sent: the link was busy or it did not
    ///         fit, which may pass).
    bool androidFetchAttr(CANS::AttrInfo *attrs, uint16_t attrCount,
            std::shared_ptr<PhoneNotification> notification, bool *pNoAnswer = nullptr);
    PhoneNotification::Category androidGetCategory(CANS::CategoryID id);

    /// Ask the phone for an Android app's display name, after its
    /// notification has been passed on, and report it through onAppName().
    void fetchAppName(uint32_t uid, const std::string &appId);


};

}  /* namespace Ble */

#endif /* __COMPONENT_BLE_SERVICE_CNS_HPP */
