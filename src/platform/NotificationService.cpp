#include "NotificationService.hpp"
#include <appmodel.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.UI.Notifications.h>
#include <winrt/Windows.UI.Notifications.Management.h>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <atomic>
#include <mutex>
#include <vector>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <shobjidl.h>
#include <wrl/client.h>

namespace island {
namespace {
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::UI::Notifications;
using namespace winrt::Windows::UI::Notifications::Management;
struct Event { std::uint32_t id; bool removed; };
struct NotificationSignal {
    std::mutex mutex; HWND owner=nullptr; UINT message=0; bool posted=false;
    std::deque<Event> events;
    void wakeLocked() { if(owner && !posted) posted=PostMessageW(owner,message,0,0)!=0; }
    void wake() noexcept { std::lock_guard guard(mutex); wakeLocked(); }
    void push(Event event) noexcept {
        try {
            std::lock_guard guard(mutex); if(!owner) return;
            auto old=std::find_if(events.begin(),events.end(),[&](const auto& e){return e.id==event.id;});
            if(old!=events.end()) *old=event;
            else { if(events.size()==32) events.pop_front(); events.push_back(event); }
            wakeLocked();
        } catch(...) {}
    }
    std::deque<Event> take() { std::lock_guard guard(mutex); posted=false; std::deque<Event> result; result.swap(events); return result; }
    void close() { std::lock_guard guard(mutex); owner=nullptr; posted=false; events.clear(); }
};
std::wstring text(const winrt::hstring& input,std::size_t limit) {
    std::wstring result(input.data(),std::min<std::size_t>(input.size(),limit));
    if(!result.empty() && result.back()>=0xD800 && result.back()<=0xDBFF) result.pop_back();
    for(auto& c:result) if(c<32) c=L' ';
    return result;
}
bool hasIdentity() {
    UINT32 length=0;
    return GetCurrentPackageFullName(&length,nullptr)==ERROR_INSUFFICIENT_BUFFER;
}
std::wstring failure(const wchar_t* stage,winrt::hresult code) {
    std::wostringstream out;
    out << stage << L" failed (0x" << std::hex << std::uppercase << std::setw(8)
        << std::setfill(L'0') << static_cast<std::uint32_t>(code.value)
        << L"). Check the installed package and Windows Settings > Privacy & security > Notifications.";
    return out.str();
}
}
struct NotificationService::Impl : std::enable_shared_from_this<Impl> {
    std::shared_ptr<NotificationSignal> signal=std::make_shared<NotificationSignal>();
    std::atomic<bool> alive{true};
    bool hasPackage=false,enabled=false,requesting=false;
    std::uint64_t generation=0;
    std::wstring status;
    NotificationQueue notices;
    UserNotificationListener listener{nullptr};
    IAsyncOperation<UserNotificationListenerAccessStatus> access{nullptr};
    UserNotificationListener::NotificationChanged_revoker revoker;
    void disable() noexcept {
        ++generation; enabled=false; requesting=false; revoker.revoke(); notices.clear();
        auto pending=access; access=nullptr; if(pending) { try { pending.Cancel(); } catch(...) {} }
        listener=nullptr;
    }
    void stop() noexcept { alive=false; signal->close(); disable(); }
    void check() {
        if(!enabled || !listener) return;
        try {
            if(listener.GetAccessStatus()==UserNotificationListenerAccessStatus::Allowed) return;
        } catch(...) {}
        disable(); status=L"Notification access was revoked. Enable previews again to request access.";
    }
    static winrt::fire_and_forget request(std::shared_ptr<Impl> self) {
        const auto generation=self->generation;
        const wchar_t* stage=L"Opening the Windows notification listener";
        try {
            auto listener=UserNotificationListener::Current(); self->listener=listener;
            stage=L"Requesting notification permission";
            auto operation=listener.RequestAccessAsync(); self->access=operation;
            const auto result=co_await operation;
            if(!self->alive || generation!=self->generation) co_return;
            self->requesting=false; self->access=nullptr;
            if(result!=UserNotificationListenerAccessStatus::Allowed) {
                self->status=L"Notification access was not granted. You can change it in Windows Settings.";
                self->signal->wake(); co_return;
            }
            const auto weak=std::weak_ptr<Impl>(self);
            stage=L"Subscribing to new notifications";
            self->revoker=listener.NotificationChanged(winrt::auto_revoke,[weak](const auto&,const UserNotificationChangedEventArgs& args) noexcept {
                if(auto state=weak.lock()) {
                    try { state->signal->push({args.UserNotificationId(),args.ChangeKind()==UserNotificationChangedKind::Removed}); }
                    catch(...) { state->signal->wake(); }
                }
            });
            self->enabled=true; self->status=L"Notification previews are enabled for new notifications.";
        } catch(...) {
            const auto code=winrt::to_hresult();
            if(self->alive && generation==self->generation) {
                self->disable(); self->status=failure(stage,code);
                self->signal->wake();
            }
        }
        if(self->alive && generation==self->generation) self->signal->wake();
    }
};
NotificationService::NotificationService()=default;
NotificationService::~NotificationService() { shutdown(); }
void NotificationService::initialize(HWND owner,UINT message) {
    shutdown(); impl_=std::make_shared<Impl>(); impl_->hasPackage=hasIdentity();
    impl_->signal->owner=owner; impl_->signal->message=message;
}
void NotificationService::shutdown() { if(impl_) { impl_->stop(); impl_.reset(); } }
bool NotificationService::enabled() const { return impl_ && impl_->enabled; }
bool NotificationService::requesting() const { return impl_ && impl_->requesting; }
bool NotificationService::packaged() const { return impl_ && impl_->hasPackage; }
const std::wstring& NotificationService::status() const { static const std::wstring empty; return impl_?impl_->status:empty; }
NotificationQueue& NotificationService::queue() { return impl_?impl_->notices:fallback_; }
void NotificationService::checkAccess() { if(impl_) impl_->check(); }
bool NotificationService::sendTest() {
    if(!impl_) return false;
    impl_->check();
    if(!impl_->hasPackage || !impl_->enabled) {
        impl_->status=L"Enable notification previews in the installed app before sending a test.";
        return false;
    }
    try {
        auto notifier=ToastNotificationManager::CreateToastNotifier();
        if(notifier.Setting()!=NotificationSetting::Enabled) {
            impl_->status=L"Windows notifications for WinIsland are disabled. Check Settings > System > Notifications.";
            return false;
        }
        winrt::Windows::Data::Xml::Dom::XmlDocument xml;
        xml.LoadXml(L"<toast><visual><binding template='ToastGeneric'><text>WinIsland notification test</text>"
                    L"<text>This is a real Windows notification. Its preview should appear in the island.</text>"
                    L"</binding></visual><audio silent='true'/></toast>");
        ToastNotification toast(xml);
        toast.ExpirationTime(winrt::clock::now()+std::chrono::minutes(1));
        notifier.Show(toast);
        // Only Windows' NotificationChanged event may create the island preview.
        return true;
    } catch(...) { impl_->status=failure(L"Sending the test notification",winrt::to_hresult()); return false; }
}
bool NotificationService::openSource() {
    const auto* notice=queue().current();
    if(!notice || notice->appId.empty()) return false;
    const auto appId=notice->appId; // COM activation may reenter the message loop and update the queue.
    Microsoft::WRL::ComPtr<IApplicationActivationManager> manager;
    if(FAILED(CoCreateInstance(CLSID_ApplicationActivationManager,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&manager)))) return false;
    DWORD process=0;
    // Identity comes from AppInfo, never from toast text or an arbitrary URI.
    return SUCCEEDED(manager->ActivateApplication(appId.c_str(),nullptr,AO_NONE,&process));
}
int NotificationService::writeDiagnostics(const wchar_t* path) {
    try {
        const bool identity=hasIdentity();
        bool available=false;
        const char* access="notChecked";
        const char* stage="packageIdentity";
        winrt::hresult code{0};
        if(identity) {
            try {
                stage="listenerActivation";
                auto listener=UserNotificationListener::Current(); available=true;
                stage="accessStatus";
                switch(listener.GetAccessStatus()) {
                case UserNotificationListenerAccessStatus::Allowed: access="allowed"; break;
                case UserNotificationListenerAccessStatus::Denied: access="denied"; break;
                default: access="unspecified"; break;
                }
                stage="complete";
            } catch(...) { code=winrt::to_hresult(); }
        }
        std::ofstream output(std::filesystem::path(path),std::ios::binary|std::ios::trunc);
        output << "{\n  \"hasPackageIdentity\": " << (identity?"true":"false")
               << ",\n  \"listenerAvailable\": " << (available?"true":"false")
               << ",\n  \"accessStatus\": \"" << access << "\",\n  \"stage\": \"" << stage
               << "\",\n  \"hresult\": \"0x" << std::hex << std::uppercase << std::setw(8)
               << std::setfill('0') << static_cast<std::uint32_t>(code.value) << "\"\n}\n";
        output.close();
        return output?0:3;
    } catch(...) { return 3; }
}
void NotificationService::enable(bool value) {
    if(!impl_) return;
    if(!value) { impl_->disable(); impl_->status.clear(); impl_->signal->wake(); return; }
    if(impl_->enabled || impl_->requesting) return;
    if(!impl_->hasPackage) {
        impl_->status=L"Notification previews require the installed MSIX build. The portable app can still use all other features.";
        impl_->signal->wake(); return;
    }
    ++impl_->generation; impl_->requesting=true; impl_->status=L"Waiting for notification permission...";
    Impl::request(impl_);
}
void NotificationService::process(double now) {
    if(!impl_) return;
    auto events=impl_->signal->take(); impl_->check();
    if(!impl_->enabled || !impl_->listener) return;
    for(const auto& event:events) {
        if(event.removed) { impl_->notices.remove(event.id,now); continue; }
        try {
            if(impl_->listener.GetAccessStatus()!=UserNotificationListenerAccessStatus::Allowed) { impl_->check(); break; }
            auto notification=impl_->listener.GetNotification(event.id);
            if(!notification) continue;
            NotificationNotice item; item.id=event.id;
            item.app=text(notification.AppInfo().DisplayInfo().DisplayName(),64);
            const auto appId=notification.AppInfo().AppUserModelId();
            item.appId=notificationAppId({appId.data(),appId.size()});
            auto binding=notification.Notification().Visual().GetBinding(KnownNotificationBindings::ToastGeneric());
            if(!binding) continue;
            auto elements=binding.GetTextElements();
            if(elements.Size()) item.title=text(elements.GetAt(0).Text(),128);
            for(std::uint32_t n=1;n<std::min<std::uint32_t>(elements.Size(),4);++n) {
                if(!item.body.empty()) item.body+=L" ";
                item.body+=text(elements.GetAt(n).Text(),256-item.body.size());
                if(item.body.size()>=256) break;
            }
            impl_->notices.push(std::move(item),now);
        } catch(...) { /* Notification may have been removed before this queued event was read. */ }
    }
}
}
