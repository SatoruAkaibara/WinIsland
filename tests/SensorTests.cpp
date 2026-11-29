#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
#include "platform/HoverSensor.hpp"
int main() {
    using namespace island;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const auto instance=GetModuleHandleW(nullptr);
    HWND owner=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"Sensor test",WS_POPUP,0,0,1,1,nullptr,nullptr,instance,nullptr);
    assert(owner);
    HoverSensor sensor;sensor.initialize(instance,owner,WM_APP+12);
    const auto style=GetWindowLongPtrW(sensor.window(),GWL_EXSTYLE);
    assert((style&WS_EX_NOACTIVATE) && (style&WS_EX_TOOLWINDOW));
    for(UINT dpi:{96u,120u,144u,192u}) for(int width:{800,1280,1920,2560,3440,3840}) for(int left:{-3840,0,2560}) {
        RECT monitor{left,-1440,left+width,0};
        const auto expected=sensorGeometry(left,-1440,width,dpi/96.0);
        sensor.configure(monitor,dpi,-1400,210,false,true);
        RECT actual{};GetWindowRect(sensor.window(),&actual);
        assert(actual.left==expected.x && actual.top==expected.y && actual.right-actual.left==expected.width && actual.bottom-actual.top==expected.height);
        assert(!sensor.configure(monitor,dpi,-1400,210,false,true)); // An unchanged idle sensor must not publish window messages forever.
        sensor.configure(monitor,dpi,-1400,210,true,true);
        HRGN region=CreateRectRgn(0,0,0,0);assert(GetWindowRgn(sensor.window(),region)!=ERROR);
        GetWindowRect(sensor.window(),&actual);
        const int w=actual.right-actual.left;
        assert(PtInRegion(region,w/2,20));
        assert(!PtInRegion(region,-1,20) && !PtInRegion(region,w+1,20));
        DeleteObject(region);
        assert(SendMessageW(sensor.window(),WM_MOUSEACTIVATE,0,0)==MA_NOACTIVATE);
        assert(SendMessageW(sensor.window(),WM_NCHITTEST,0,0)==HTCLIENT);
    }
    RECT monitor{0,0,2560,1440};sensor.configure(monitor,96,12,210,false,false);assert(!IsWindowVisible(sensor.window()));
    sensor.close();DestroyWindow(owner);
    std::cout<<"PASS: native sensor styles, hit regions/corridor, idle configuration and synthetic monitor/DPI matrix.\n";
}
