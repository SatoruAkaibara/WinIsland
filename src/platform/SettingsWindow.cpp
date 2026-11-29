#include "platform/SettingsWindow.hpp"
#include <windowsx.h>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include "platform/RenderEngine.hpp"
#include "ui/FontLoader.hpp"

namespace island {
namespace {
double steadyNow() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
} // namespace

SettingsWindow::SettingsWindow(SettingsStore& store, ui::SettingsPanel::HostActions actions)
    : store_(store), panel_(store, std::move(actions)) {}

SettingsWindow::~SettingsWindow() {
    close();
}

void SettingsWindow::open(HINSTANCE instance, HMONITOR monitor) {
    if (isOpen()) {
        ShowWindow(hwnd_, SW_SHOWNORMAL);
        SetForegroundWindow(hwnd_);
        frameRequested_ = true;
        return;
    }

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"WinIsland.SettingsWindow";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        throw std::runtime_error("Could not register settings window class");
    }

    MONITORINFO mi{sizeof(mi)};
    if (!GetMonitorInfoW(monitor, &mi)) {
        mi.rcWork = {0, 0, 1280, 800};
    }

    // Create initially at default size, then adjust for actual window DPI.
    const int initW = static_cast<int>(ui::SettingsPanel::kPanelWidth);
    const int initH = static_cast<int>(ui::SettingsPanel::kPanelHeight);
    hwnd_ = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP,
        wc.lpszClassName,
        L"WinIsland Settings",
        WS_POPUP,
        mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - initW) / 2,
        mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - initH) / 2,
        initW, initH,
        nullptr, nullptr, instance, this);
    if (!hwnd_) throw std::runtime_error("Could not create settings window");

    dpi_ = GetDpiForWindow(hwnd_);
    const int pxW = static_cast<int>(std::lround(ui::SettingsPanel::kPanelWidth * scale()));
    const int pxH = static_cast<int>(std::lround(ui::SettingsPanel::kPanelHeight * scale()));
    const int x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - pxW) / 2;
    const int y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - pxH) / 2;
    SetWindowPos(hwnd_, HWND_TOP, x, y, pxW, pxH, SWP_NOACTIVATE);

    initGraphics();
    panel_.setSize(ui::SettingsPanel::kPanelWidth, ui::SettingsPanel::kPanelHeight);
    panel_.refreshValues();

    openAlpha_ = Spring(store_.motionReduced() ? 1.0 : 0.0, snappy);
    openAlpha_.setTarget(1.0);
    lastFrame_ = steadyNow();
    frameRequested_ = true;

    ShowWindow(hwnd_, SW_SHOWNORMAL);
    SetForegroundWindow(hwnd_);
}

void SettingsWindow::close() {
    panel_.cancelInteraction();
    if (hwnd_ && IsWindow(hwnd_)) {
        DestroyWindow(hwnd_);
    }
    hwnd_ = nullptr;
    releaseGraphics();
}

void SettingsWindow::refreshFromStore() {
    if (!isOpen()) return;
    panel_.refreshValues();
    frameRequested_ = true;
}

bool SettingsWindow::needsFrame() const {
    return isOpen() && (frameRequested_ || !openAlpha_.settled() || !panel_.settled());
}

void SettingsWindow::stepAndDraw(double nowSeconds) {
    if (!isOpen()) return;
    const double dt = std::clamp(nowSeconds - lastFrame_, 0.0, 0.05);
    lastFrame_ = nowSeconds;

    openAlpha_.advance(dt);
    if (store_.motionReduced()) openAlpha_.snap();
    panel_.advance(dt);

    try {
        render();
        frameRequested_ = false;
    } catch (const GraphicsError& err) {
        if (err.code != D2DERR_RECREATE_TARGET && err.code != DXGI_ERROR_DEVICE_REMOVED && err.code != DXGI_ERROR_DEVICE_RESET)
            throw;
        initGraphics();
        frameRequested_ = true;
    }
}

void SettingsWindow::initGraphics() {
    releaseGraphics();
    check(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        nullptr, 0, D3D11_SDK_VERSION, &d3d_, nullptr, nullptr));
    Ptr<IDXGIDevice> dxgi;
    check(d3d_.As(&dxgi));
    Ptr<IDXGIAdapter> adapter;
    check(dxgi->GetAdapter(&adapter));
    Ptr<IDXGIFactory2> dxgiFactory;
    check(adapter->GetParent(IID_PPV_ARGS(&dxgiFactory)));

    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = static_cast<UINT>(std::lround(ui::SettingsPanel::kPanelWidth * scale()));
    desc.Height = static_cast<UINT>(std::lround(ui::SettingsPanel::kPanelHeight * scale()));
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    desc.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    check(dxgiFactory->CreateSwapChainForComposition(d3d_.Get(), &desc, nullptr, &swap_));

    Ptr<IDXGISwapChain2> swap2;
    check(swap_.As(&swap2));
    check(swap2->SetMaximumFrameLatency(1));
    frameReady_ = swap2->GetFrameLatencyWaitableObject();
    if (!frameReady_) throw GraphicsError(E_HANDLE);

    D2D1_FACTORY_OPTIONS options{};
    check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &options,
        reinterpret_cast<void**>(factory_.GetAddressOf())));
    check(factory_->CreateDevice(dxgi.Get(), &device_));
    check(device_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &context_));

    Ptr<IDXGISurface> surface;
    check(swap_->GetBuffer(0, IID_PPV_ARGS(&surface)));
    const auto bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(desc.Format, D2D1_ALPHA_MODE_PREMULTIPLIED),
        static_cast<float>(dpi_), static_cast<float>(dpi_));
    check(context_->CreateBitmapFromDxgiSurface(surface.Get(), &bp, &target_));
    context_->SetTarget(target_.Get());
    context_->SetDpi(static_cast<float>(dpi_), static_cast<float>(dpi_));
    context_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    check(context_->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f), &brush_));

    check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(write_.GetAddressOf())));

    const auto resolved = ui::resolveAppleFonts(write_.Get());
    auto makeFont = [&](const wchar_t* family, DWRITE_FONT_WEIGHT weight, float pt, Ptr<IDWriteTextFormat>& out,IDWriteFontCollection* collection=nullptr) {
        check(write_->CreateTextFormat(family, collection, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, pt, L"en-US", &out));
        check(out->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
        check(out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
    };
    makeFont(resolved.text.c_str(), DWRITE_FONT_WEIGHT_NORMAL, 13.0f, bodyFont_,resolved.textCollection.Get());
    makeFont(resolved.text.c_str(), DWRITE_FONT_WEIGHT_NORMAL, 11.0f, smallFont_,resolved.textCollection.Get());
    makeFont(resolved.display.c_str(), DWRITE_FONT_WEIGHT_SEMI_BOLD, 20.0f, titleFont_,resolved.displayCollection.Get());
    makeFont(L"Segoe MDL2 Assets", DWRITE_FONT_WEIGHT_NORMAL, 13.0f, iconFont_);

    check(DCompositionCreateDevice(dxgi.Get(), __uuidof(IDCompositionDevice),
        reinterpret_cast<void**>(composition_.GetAddressOf())));
    check(composition_->CreateTargetForHwnd(hwnd_, TRUE, &compositionTarget_));
    check(composition_->CreateVisual(&visual_));
    check(visual_->SetContent(swap_.Get()));
    check(compositionTarget_->SetRoot(visual_.Get()));
    check(composition_->Commit());
    ++generation_;
}

void SettingsWindow::releaseGraphics() {
    if (frameReady_) {
        CloseHandle(frameReady_);
        frameReady_ = nullptr;
    }
    visual_.Reset();
    compositionTarget_.Reset();
    composition_.Reset();
    iconFont_.Reset();
    titleFont_.Reset();
    smallFont_.Reset();
    bodyFont_.Reset();
    write_.Reset();
    brush_.Reset();
    target_.Reset();
    context_.Reset();
    device_.Reset();
    factory_.Reset();
    swap_.Reset();
    d3d_.Reset();
}

void SettingsWindow::render() {
    if (!context_ || !swap_) return;
    context_->BeginDraw();
    context_->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));

    const float alpha = static_cast<float>(std::clamp(openAlpha_.position(), 0.0, 1.0));
    if (alpha < 0.999f) {
        context_->PushLayer(
            D2D1::LayerParameters1(D2D1::InfiniteRect(), nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                D2D1::IdentityMatrix(), alpha),
            nullptr);
    }

    const ui::ControlContext ctx{
        context_.Get(),
        brush_.Get(),
        bodyFont_.Get(),
        smallFont_.Get(),
        titleFont_.Get(),
        iconFont_.Get(),
        store_.activeTheme(),
        store_.motionReduced()
    };
    panel_.paint(ctx);

    if (alpha < 0.999f) {
        context_->PopLayer();
    }

    check(context_->EndDraw());
    check(swap_->Present(1, 0));
}

LRESULT CALLBACK SettingsWindow::windowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<SettingsWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        self = static_cast<SettingsWindow*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (!self) return DefWindowProcW(hwnd, message, wparam, lparam);
    if (message == WM_NCDESTROY) {
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);
        self->hwnd_ = nullptr;
        return DefWindowProcW(hwnd,message,wparam,lparam);
    }
    try { return self->dispatch(message, wparam, lparam); }
    catch (...) {
        MessageBoxW(hwnd,L"Settings encountered a Windows graphics error and will close. You can reopen Settings to try again.",L"WinIsland",MB_OK|MB_ICONERROR);
        self->close();
        return 0; // Never unwind C++ exceptions through user32.
    }
}

LRESULT SettingsWindow::dispatch(UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        BeginPaint(hwnd_, &ps);
        EndPaint(hwnd_, &ps);
        frameRequested_ = true;
        return 0;
    }
    case WM_NCHITTEST: {
        POINT pt{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        ScreenToClient(hwnd_, &pt);
        const float x = static_cast<float>(pt.x) / scale();
        const float y = static_cast<float>(pt.y) / scale();
        if (panel_.isTitleBarDragArea(x, y)) return HTCAPTION;
        return HTCLIENT;
    }
    case WM_MOUSEMOVE: {
        if (!trackingLeave_) {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd_, 0};
            TrackMouseEvent(&tme);
            trackingLeave_ = true;
        }
        const float x = static_cast<float>(GET_X_LPARAM(lparam)) / scale();
        const float y = static_cast<float>(GET_Y_LPARAM(lparam)) / scale();
        panel_.onMouseMove(x, y);
        frameRequested_ = true;
        return 0;
    }
    case WM_MOUSELEAVE:
        trackingLeave_ = false;
        panel_.onMouseLeave();
        frameRequested_ = true;
        return 0;
    case WM_LBUTTONDOWN: {
        SetCapture(hwnd_);
        const float x = static_cast<float>(GET_X_LPARAM(lparam)) / scale();
        const float y = static_cast<float>(GET_Y_LPARAM(lparam)) / scale();
        panel_.onMouseDown(x, y);
        frameRequested_ = true;
        return 0;
    }
    case WM_LBUTTONUP: {
        const float x = static_cast<float>(GET_X_LPARAM(lparam)) / scale();
        const float y = static_cast<float>(GET_Y_LPARAM(lparam)) / scale();
        panel_.onMouseUp(x, y);
        if (GetCapture() == hwnd_) ReleaseCapture();
        frameRequested_ = true;
        return 0;
    }
    case WM_CANCELMODE:
        if (GetCapture() == hwnd_) ReleaseCapture();
        [[fallthrough]];
    case WM_CAPTURECHANGED:
        panel_.cancelInteraction();
        frameRequested_ = true;
        return 0;
    case WM_MOUSEWHEEL: {
        POINT pt{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        ScreenToClient(hwnd_, &pt);
        const float x = static_cast<float>(pt.x) / scale();
        const float y = static_cast<float>(pt.y) / scale();
        const float delta = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wparam));
        panel_.onMouseWheel(x, y, delta);
        frameRequested_ = true;
        return 0;
    }
    case WM_KEYDOWN: {
        const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (panel_.onKeyDown(wparam, ctrl, shift)) {
            frameRequested_ = true;
            return 0;
        }
        return DefWindowProcW(hwnd_, message, wparam, lparam);
    }
    case WM_CHAR:
        if (panel_.onChar(static_cast<wchar_t>(wparam))) {
            frameRequested_ = true;
            return 0;
        }
        return 0;
    case WM_DPICHANGED: {
        dpi_ = HIWORD(wparam);
        const auto* rect = reinterpret_cast<const RECT*>(lparam);
        SetWindowPos(hwnd_, nullptr, rect->left, rect->top,
            rect->right - rect->left, rect->bottom - rect->top, SWP_NOZORDER | SWP_NOACTIVATE);
        initGraphics();
        frameRequested_ = true;
        return 0;
    }
    case WM_CLOSE:
        close();
        return 0;
    case WM_DESTROY:
        releaseGraphics();
        return 0;
    default:
        return DefWindowProcW(hwnd_, message, wparam, lparam);
    }
}

} // namespace island
