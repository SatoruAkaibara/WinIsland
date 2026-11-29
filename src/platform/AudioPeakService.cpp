#include "AudioPeakService.hpp"
#include <atomic>
#include <mutex>
#include <cmath>

namespace island {
class AudioPeakService::Listener final : public IMMNotificationClient,public IAudioEndpointVolumeCallback {
public:
    Listener(HWND window,UINT message,UINT muteMessage):window_(window),message_(message),muteMessage_(muteMessage) {}
    void close() { std::lock_guard lock(mutex_); window_=nullptr; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(id==__uuidof(IUnknown) || id==__uuidof(IMMNotificationClient)) {
            *out=static_cast<IMMNotificationClient*>(this); AddRef(); return S_OK;
        }
        if(id==__uuidof(IAudioEndpointVolumeCallback)) {
            *out=static_cast<IAudioEndpointVolumeCallback*>(this); AddRef(); return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override { const auto n=--refs_; if(!n) delete this; return n; }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow,ERole role,LPCWSTR) override {
        if(flow==eRender && role==eMultimedia) signal(message_);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR,DWORD) override { signal(message_); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { signal(message_); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR,const PROPERTYKEY) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA) override { signal(muteMessage_); return S_OK; }
private:
    void signal(UINT message) { std::lock_guard lock(mutex_); if(window_ && message) PostMessageW(window_,message,0,0); }
    std::atomic<ULONG> refs_{1};
    std::mutex mutex_;
    HWND window_;
    UINT message_,muteMessage_;
};
AudioPeakService::~AudioPeakService() { shutdown(); }
void AudioPeakService::shutdown() {
    active_=false; meter_.Reset();
    if(listener_) {
        listener_->close();
        if(volume_) volume_->UnregisterControlChangeNotify(listener_);
        if(enumerator_) enumerator_->UnregisterEndpointNotificationCallback(listener_);
        listener_->Release();
        listener_=nullptr;
    }
    volume_.Reset();
    enumerator_.Reset();
}
void AudioPeakService::initialize(HWND window,UINT message,UINT muteMessage) {
    shutdown();
    if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&enumerator_)))) return;
    listener_=new Listener(window,message,muteMessage);
    if(FAILED(enumerator_->RegisterEndpointNotificationCallback(listener_))) { listener_->Release(); listener_=nullptr; }
    bindVolume();
}
void AudioPeakService::bind() {
    meter_.Reset();
    if(!active_ || !enumerator_) return;
    Microsoft::WRL::ComPtr<IMMDevice> endpoint;
    if(SUCCEEDED(enumerator_->GetDefaultAudioEndpoint(eRender,eMultimedia,&endpoint)))
        endpoint->Activate(outputPeakMeterId,CLSCTX_INPROC_SERVER,nullptr,reinterpret_cast<void**>(meter_.GetAddressOf()));
}
void AudioPeakService::active(bool enabled) {
    if(active_==enabled) return;
    active_=enabled; retryAt_=0;
    if(enabled) bind(); else meter_.Reset();
}
void AudioPeakService::bindVolume() {
    if(volume_ && listener_) volume_->UnregisterControlChangeNotify(listener_);
    volume_.Reset();
    if(!enumerator_ || !listener_) return;
    Microsoft::WRL::ComPtr<IMMDevice> endpoint;
    if(SUCCEEDED(enumerator_->GetDefaultAudioEndpoint(eRender,eMultimedia,&endpoint)) &&
        SUCCEEDED(endpoint->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_INPROC_SERVER,nullptr,reinterpret_cast<void**>(volume_.GetAddressOf()))))
        volume_->RegisterControlChangeNotify(listener_);
}
bool AudioPeakService::muted(bool& value) const {
    BOOL muted=FALSE;
    if(!volume_ || FAILED(volume_->GetMute(&muted))) return false;
    value=muted!=FALSE; return true;
}
void AudioPeakService::deviceChanged() { retryAt_=0; bind(); bindVolume(); }
float AudioPeakService::sample(double now) {
    if(!active_) return 0;
    if(!meter_ && now>=retryAt_) { bind(); retryAt_=now+2; }
    float peak=0;
    if(meter_ && FAILED(meter_->GetPeakValue(&peak))) { meter_.Reset(); retryAt_=now+2; }
    return std::isfinite(peak)?peak:0;
}
}
