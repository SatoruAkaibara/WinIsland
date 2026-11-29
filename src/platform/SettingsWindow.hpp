#pragma once
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <dcomp.h>
#include <wrl/client.h>
#include <cstdint>
#include "core/Spring.hpp"
#include "ui/SettingsPanel.hpp"
#include "ui/SettingsStore.hpp"

namespace island {

/// Dedicated macOS-style System Settings window with hardware-accelerated Direct2D + DirectComposition.
class SettingsWindow {
public:
    SettingsWindow(SettingsStore& store, ui::SettingsPanel::HostActions actions);
    ~SettingsWindow();

    void open(HINSTANCE instance, HMONITOR monitor);
    void close();
    bool isOpen() const { return hwnd_ != nullptr && IsWindow(hwnd_); }

    HANDLE frameReady() const { return frameReady_; }
    std::uint64_t generation() const { return generation_; }
    bool needsFrame() const;
    void stepAndDraw(double nowSeconds);
    void requestRedraw() { frameRequested_ = true; }
    void refreshFromStore();

private:
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT dispatch(UINT message, WPARAM wparam, LPARAM lparam);
    void initGraphics();
    void releaseGraphics();
    void render();
    float scale() const { return static_cast<float>(dpi_) / 96.0f; }

    SettingsStore& store_;
    ui::SettingsPanel panel_;
    HWND hwnd_ = nullptr;
    UINT dpi_ = 96;
    bool frameRequested_ = false;
    bool trackingLeave_ = false;
    double lastFrame_ = 0.0;
    Spring openAlpha_{0.0, snappy};

    Ptr<ID3D11Device> d3d_;
    Ptr<IDXGISwapChain1> swap_;
    Ptr<ID2D1Factory1> factory_;
    Ptr<ID2D1Device> device_;
    Ptr<ID2D1DeviceContext> context_;
    Ptr<ID2D1Bitmap1> target_;
    Ptr<ID2D1SolidColorBrush> brush_;
    Ptr<IDWriteFactory> write_;
    Ptr<IDWriteTextFormat> bodyFont_;
    Ptr<IDWriteTextFormat> smallFont_;
    Ptr<IDWriteTextFormat> titleFont_;
    Ptr<IDWriteTextFormat> iconFont_;
    Ptr<IDCompositionDevice> composition_;
    Ptr<IDCompositionTarget> compositionTarget_;
    Ptr<IDCompositionVisual> visual_;
    HANDLE frameReady_ = nullptr;
    std::uint64_t generation_ = 0;
};

} // namespace island
