#pragma once
#include <windows.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <wrl/client.h>

namespace island {
#if defined(__MINGW32__)
// MinGW's endpointvolume.h currently forward-declares this interface only.
// Exact documented IAudioMeterInformation ABI; native SDK builds use its declaration.
struct OutputPeakMeter : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float* peak)=0;
    virtual HRESULT STDMETHODCALLTYPE GetMeteringChannelCount(UINT* channels)=0;
    virtual HRESULT STDMETHODCALLTYPE GetChannelsPeakValues(UINT count,float* peaks)=0;
    virtual HRESULT STDMETHODCALLTYPE QueryHardwareSupport(DWORD* mask)=0;
};
#else
using OutputPeakMeter=IAudioMeterInformation;
#endif
inline constexpr GUID outputPeakMeterId{0xC02216F6,0x8C67,0x4B5B,{0x9D,0x00,0xD0,0x08,0xE7,0x3E,0x00,0x64}};
// Reads only the default multimedia output's peak; never records or retains audio.
class AudioPeakService {
public:
    ~AudioPeakService();
    void initialize(HWND window,UINT message,UINT muteMessage=0);
    void shutdown();
    void active(bool enabled);
    void deviceChanged();
    float sample(double now);
    bool muted(bool& value) const;
private:
    class Listener;
    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator_;
    Microsoft::WRL::ComPtr<OutputPeakMeter> meter_;
    Microsoft::WRL::ComPtr<IAudioEndpointVolume> volume_;
    Listener* listener_=nullptr;
    bool active_=false;
    double retryAt_=0;
    void bind();
    void bindVolume();
};
}
