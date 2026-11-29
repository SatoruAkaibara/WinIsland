#pragma once
#include <windows.h>
#include <windowsx.h>
#include <array>
#include <stdexcept>
#include "ui/Visibility.hpp"

namespace island {
class HoverSensor {
public:
    enum Event { Enter,Leave,Click,Wheel };
    ~HoverSensor() {close();}
    HWND window() const {return window_;}
    void initialize(HINSTANCE instance,HWND owner,UINT message) {
        owner_=owner;message_=message;
        WNDCLASSEXW wc{sizeof(wc)};wc.hInstance=instance;wc.lpfnWndProc=proc;wc.lpszClassName=L"WinIsland.HoverSensor";
        wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        if(!RegisterClassExW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) throw std::runtime_error("Sensor class failed");
        window_=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED,wc.lpszClassName,L"",WS_POPUP,
            0,0,1,1,nullptr,nullptr,instance,this);
        if(!window_) throw std::runtime_error("Sensor creation failed");
        // Alpha zero would make the layered window mouse-transparent. One is an almost invisible native hit target.
        SetLayeredWindowAttributes(window_,0,1,LWA_ALPHA);
    }
    bool configure(RECT monitor,UINT dpi,int pillTop,int pillWidth,bool corridor,bool enabled) {
        if(!window_) return false;
        const std::array<int,9> key{monitor.left,monitor.top,monitor.right,monitor.bottom,int(dpi),pillTop,pillWidth,int(corridor),int(enabled)};
        if(configured_ && key==configuration_) return false;configuration_=key;configured_=true;
        if(!enabled) {ShowWindow(window_,SW_HIDE);inside_=false;return true;}
        const double scale=dpi/96.0;
        const auto sensor=sensorGeometry(monitor.left,monitor.top,monitor.right-monitor.left,scale);
        const int width=corridor?std::max(sensor.width,pillWidth):sensor.width;
        const int height=corridor?std::max(sensor.height,pillTop-static_cast<int>(monitor.top)):sensor.height;
        HRGN region=CreateRectRgn((width-sensor.width)/2,0,(width+sensor.width)/2,sensor.height);
        if(corridor && height>sensor.height) {
            HRGN bridge=CreateRectRgn((width-pillWidth)/2,sensor.height,(width+pillWidth)/2,height);
            CombineRgn(region,region,bridge,RGN_OR);DeleteObject(bridge);
        }
        if(!SetWindowRgn(window_,region,FALSE)) DeleteObject(region);
        SetWindowPos(window_,HWND_TOPMOST,monitor.left+(monitor.right-monitor.left-width)/2,monitor.top,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
        return true;
    }
    void close() {owner_=nullptr;if(window_) DestroyWindow(window_);window_=nullptr;}
private:
    std::array<int,9> configuration_{};bool configured_=false;
    HWND window_=nullptr,owner_=nullptr;UINT message_=0;bool inside_=false;
    void post(Event event,int delta=0) {if(owner_) PostMessageW(owner_,message_,event,delta);}
    static LRESULT CALLBACK proc(HWND hwnd,UINT message,WPARAM w,LPARAM l) {
        auto* self=reinterpret_cast<HoverSensor*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
        if(message==WM_NCCREATE) {self=static_cast<HoverSensor*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
        if(!self) return DefWindowProcW(hwnd,message,w,l);
        switch(message) {
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_NCHITTEST:return HTCLIENT;
        case WM_MOUSEMOVE:
            if(!self->inside_) {self->inside_=true;TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,hwnd,0};TrackMouseEvent(&t);self->post(Enter);}return 0;
        case WM_MOUSELEAVE:self->inside_=false;self->post(Leave);return 0;
        case WM_LBUTTONUP:self->post(Click);return 0;
        case WM_MOUSEWHEEL:self->post(Wheel,GET_WHEEL_DELTA_WPARAM(w));return 0;
        case WM_PAINT: {PAINTSTRUCT ps{};BeginPaint(hwnd,&ps);FillRect(ps.hdc,&ps.rcPaint,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));EndPaint(hwnd,&ps);return 0;}
        default:return DefWindowProcW(hwnd,message,w,l);
        }
    }
};
}
