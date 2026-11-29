#include "IslandWindow.hpp"
#include <windowsx.h>
#include <shlobj.h>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cwchar>
#include <filesystem>
#include <fstream>

namespace island {
namespace {
constexpr UINT trayMessage = WM_APP + 1, foregroundMessage = WM_APP + 2,mediaMessage=WM_APP+3;
constexpr UINT notificationMessage=WM_APP+4;
constexpr UINT audioDeviceMessage=WM_APP+5;
constexpr UINT muteMessage=WM_APP+6,sensorMessage=WM_APP+7;
constexpr UINT_PTR hoverTimer = 1, collapseTimer = 2, pulseTimer = 3, clockTimer = 4, retryTimer = 5;
constexpr UINT_PTR mediaClockTimer=6;
constexpr UINT_PTR notificationTimer=7;
constexpr UINT_PTR audioTimer=8, trackPulseTimer=9, timerPulseTimer=10;
constexpr UINT_PTR statusTimer=11,visibilityTimer=12,sensorHoverTimer=13,revealExpandTimer=14,sourceFadeTimer=15,qaTimer=16;
constexpr int timerToggle = 10, timerReset = 11, timerSkip = 12, timerMinus = 13, timerPlus = 14;
constexpr int clipEnable = 20, clipClear = 21, pagePrevious = 22, pageNext = 23;
constexpr int appsPins = 40, appsShelf = 41, pinsEdit = 42, pinsReload = 43, shelfClear = 44;
constexpr int appsPrev = 45, appsNext = 46, shelfPrev = 47, shelfNext = 48;
constexpr int menuExit = 100, menuExpand = 101, menuClipboard = 102, menuHide = 103, menuMove = 104, menuMotion = 105, menuSettings = 108;
constexpr int mediaToggle=900,mediaPrevious=901,mediaNext=902,mediaSource=903,mediaSeek=904,mediaRetry=905;
constexpr int notificationDismiss=1000,notificationOpen=1001,notificationEnable=106,notificationTest=107;
HWND hookTarget = nullptr;
int pixel(float value, float scale) { return static_cast<int>(std::lround(value * scale)); }
std::wstring preview(std::wstring value) {
    for (auto& ch : value) if (ch < 32) ch = L' ';
    if (value.size() > 120) {
        value.resize(119);
        if (!value.empty() && value.back() >= 0xD800 && value.back() <= 0xDBFF) value.pop_back();
        value += L"\u2026";
    }
    return value;
}
}
double IslandWindow::now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
IslandWindow::IslandWindow(HINSTANCE instance,bool inspect) {
    instance_ = instance;
    inspect_=inspect;
    loadSettings();
    settings_.subscribe([this]() {
        applySettings();
        saveSettings();
    });
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = windowProc; wc.hInstance = instance; wc.lpszClassName = L"WinIsland.NativeHost";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) throw std::runtime_error("Could not register window");
    hwnd_ = CreateWindowExW(WS_EX_TOPMOST | (inspect?WS_EX_APPWINDOW:WS_EX_TOOLWINDOW) | WS_EX_NOACTIVATE | WS_EX_NOREDIRECTIONBITMAP,
        wc.lpszClassName, inspect?L"WinIsland UI preview":L"WinIsland", WS_POPUP, 0, 0, 480, 200, nullptr, nullptr, instance, this);
    if (!hwnd_) throw std::runtime_error("Could not create window");
    try {
        dpi_ = GetDpiForWindow(hwnd_);
        renderer_.initialize(hwnd_, dpi_);
        apps_.initialize(settingsPath_.substr(0,settingsPath_.find_last_of(L'\\')));
        drops_.initialize(hwnd_,[this](bool entered){dragHover(entered);},
            [this](const std::vector<std::u16string>& paths){return acceptFiles(paths);});
        sensor_.initialize(instance_,hwnd_,sensorMessage);
        sensorDrops_.initialize(sensor_.window(),[this](bool entered){dragHover(entered);},
            [this](const std::vector<std::u16string>& paths){return acceptFiles(paths);});
        media_.initialize(hwnd_,mediaMessage);
        audio_.initialize(hwnd_,audioDeviceMessage,muteMessage);
        readPowerStatus(); readMuteStatus();
        notifications_.initialize(hwnd_,notificationMessage);
        position(MonitorFromPoint(POINT{0,0}, MONITOR_DEFAULTTOPRIMARY));
        // Honor the OS animation preference without assuming an accessibility setting.
        BOOL animations = TRUE;
        if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0) && !animations) reducedMotion_ = true;
        updateRegion();
        // Idle visibility decides whether startup should display the host.
        taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");
        addTray();
        hookTarget = hwnd_;
        foregroundHook_ = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, eventProc,
            0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
        locationHook_ = SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, nullptr, eventProc,
            0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
        lastFrame_ = now();
        applySettings();
        if(inspect_) manualOpen();
        updateFullscreen();
    } catch (...) {
        if (foregroundHook_) UnhookWinEvent(foregroundHook_);
        if (locationHook_) UnhookWinEvent(locationHook_);
        Shell_NotifyIconW(NIM_DELETE, &tray_);
        hookTarget = nullptr; DestroyWindow(hwnd_); hwnd_ = nullptr;
        throw;
    }
}
IslandWindow::~IslandWindow() {
    settingsWindow_.reset();
    audio_.shutdown();
    hookTarget = nullptr;
    if (foregroundHook_) UnhookWinEvent(foregroundHook_);
    if (locationHook_) UnhookWinEvent(locationHook_);
    clipboard_.enable(hwnd_, false);
    media_.shutdown();
    notifications_.shutdown();
    drops_.shutdown(); sensorDrops_.shutdown(); sensor_.close();
    Shell_NotifyIconW(NIM_DELETE, &tray_);
    if (hwnd_ && IsWindow(hwnd_)) DestroyWindow(hwnd_);
}
int IslandWindow::run() {
    // No animation timer, busy loop, timeBeginPeriod, or frame cap. Settled state waits on messages only.
    while (!closed_) {
        syncVisibility();
        const bool iconMotion=std::any_of(pinScales_.begin(),pinScales_.end(),[](const Spring& s){return !s.settled();});
        const bool contentMotion=!reducedMotion_ && (now()-transitionAt_<.34 || features_.moving(now()) || now()-sourceChangedAt_<.200 || marqueeActive_ || waveform_.moving());
        const bool drawing = !hidden_ && (frameRequested_ || visibility_.moving(now()) || motion_.moving() || iconMotion || contentMotion
            || noticeMotion_.moving() || !timerRemaining_.settled() || !artPresence_.settled() || !wavePresence_.settled() || !press_.settled() || !hover_.settled() || !trackPulse_.settled() || !timerPulse_.settled());
        HANDLE handles[2]{};
        DWORD count = 0;
        HANDLE frame = renderer_.frameReady();
        const auto generation=renderer_.generation();
        int islandWaitIdx = -1;
        if (drawing && frame) { islandWaitIdx = static_cast<int>(count); handles[count++] = frame; }

        const bool settingsDrawing = settingsWindow_ && settingsWindow_->needsFrame();
        HANDLE settingsFrame = settingsDrawing ? settingsWindow_->frameReady() : nullptr;
        const auto settingsGen = settingsDrawing ? settingsWindow_->generation() : 0;
        int settingsWaitIdx = -1;
        if (settingsDrawing && settingsFrame) { settingsWaitIdx = static_cast<int>(count); handles[count++] = settingsFrame; }

        const DWORD result = MsgWaitForMultipleObjectsEx(count, count ? handles : nullptr, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (result == WAIT_FAILED) throw std::runtime_error("Message wait failed");
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { closed_ = true; break; }
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        if (closed_) break;
        syncVisibility();
        if (settingsDrawing && settingsWaitIdx >= 0 && result == WAIT_OBJECT_0 + static_cast<DWORD>(settingsWaitIdx)
            && settingsWindow_ && settingsWindow_->isOpen() && settingsGen == settingsWindow_->generation()) {
            settingsWindow_->stepAndDraw(now());
        }
        // After messages request a new frame, return to the wait so even its first draw is GPU-paced.
        if (!hidden_ && drawing && islandWaitIdx >= 0 && result == WAIT_OBJECT_0 + static_cast<DWORD>(islandWaitIdx) && generation==renderer_.generation()) {
            const double timestamp = now();
            const double elapsed=timestamp-lastFrame_;
            motion_.advance(elapsed,reducedMotion_);
            waveform_.advance(elapsed); artPresence_.advance(elapsed); wavePresence_.advance(elapsed); press_.advance(elapsed); hover_.advance(elapsed);
            trackPulse_.advance(elapsed); timerPulse_.advance(elapsed);
            noticeMotion_.advance(elapsed,reducedMotion_); timerRemaining_.advance(elapsed);
            for(auto& spring:pinScales_) spring.advance(elapsed);
            lastFrame_=timestamp;
            if (reducedMotion_) {
                artPresence_.snap(); wavePresence_.snap(); press_.snap(); hover_.snap(); trackPulse_.snap(); timerPulse_.snap();
                timerRemaining_.snap();
                for(auto& spring:pinScales_) spring.snap();
            }
            if(state_.notification) syncNotifications();
            syncVisibility();
            // Do not queue a Present after hiding: DWM may stop consuming the surface,
            // leaving its latency handle unsignaled when a later activity reveals it.
            if(hidden_) continue;
            updateRegion();
            try { draw(); frameRequested_ = false; }
            catch (const GraphicsError& error) {
                if (error.code != D2DERR_RECREATE_TARGET && error.code != DXGI_ERROR_DEVICE_REMOVED && error.code != DXGI_ERROR_DEVICE_RESET) throw;
                renderer_.initialize(hwnd_, dpi_); frameRequested_ = true;
            }
        }
    }
    return 0;
}
int IslandWindow::verifyUI(const wchar_t* folder) {
    qaFolder_=folder;std::filesystem::create_directories(qaFolder_);
    settings_.hideWhenIdle=true;settings_.hideInFullscreen=false;autoHide_=false;hovered_=true;
    // Controlled animation test only: hosted Server desktops often disable OS animations. No preference is saved.
    reducedMotion_=false;
    manualOpen();SetTimer(hwnd_,qaTimer,500,nullptr);run();return qaResult_;
}
void IslandWindow::qaTick() {
    KillTimer(hwnd_,qaTimer);
    const auto require=[](bool ok,const char* message) {if(!ok) throw std::runtime_error(message);};
    try {
        UINT delay=100;
        auto capture=[&](const wchar_t* name) {captureFrame_=qaFolder_+L"\\"+name;frameRequested_=true;};
        switch(qaStep_++) {
        case 0: require(tab_==0 && features_.ready(now()),"initial panel");capture(L"01-before-media.png");break;
        case 1: routeWheel(-120,240,20);require(tab_==1 && !features_.ready(now()),"wheel did not retarget");capture(L"02-wheel-transition.png");delay=80;break;
        case 2: {
            const LPARAM point=MAKELPARAM(pixel(283,dpi_/96.f),pixel(20,dpi_/96.f));
            SendMessageW(hwnd_,WM_LBUTTONDOWN,MK_LBUTTON,point);SendMessageW(hwnd_,WM_LBUTTONUP,0,point);
            require(tab_==2,"fixed tab header not clickable during incoming panel entrance");capture(L"03-interrupted-clipboard.png");delay=350;break;
        }
        case 3: require(features_.ready(now()),"incoming controls never ready");capture(L"04-after-clipboard.png");break;
        case 4: hovered_=sensorHovered_=menuOpen_=externalDrag_=outgoingDrag_=false;state_.expanded=false;refresh();delay=1000;break;
        case 5: require(hidden_,"idle rendering host not hidden");hiddenFrameCount_=renderedFrames_;delay=150;break;
        case 6: require(renderedFrames_==hiddenFrameCount_,"hidden host still submits frames");pomodoro_.start(now());syncTimer();delay=400;break;
        case 7: require(!hidden_,"new timer activity did not reveal");capture(L"05-activity-reveal.png");delay=350;break;
        case 8: {
            require(captureFrame_.empty() && std::filesystem::exists(std::filesystem::path(qaFolder_)/L"05-activity-reveal.png"),"revealed host did not resume GPU frames");
            pomodoro_.reset();syncTimer();
            fullscreenSuppressed_=true;syncVisibility();require(hidden_ && !IsWindowVisible(sensor_.window()),"fullscreen sensor not disabled");
            fullscreenSuppressed_=false;syncVisibility();require(hidden_,"idle fullscreen exit revealed pill");
            std::ofstream report(std::filesystem::path(qaFolder_)/L"ui-smoke.json");
            report<<"{\n  \"passed\": true,\n  \"method\": \"native HWND messages and GPU captures on hosted Windows; synthetic pointer and fullscreen inputs\",\n  \"hiddenFramesStable\": true,\n  \"realMediaProvidersTested\": false,\n  \"interactiveDesktopValidated\": false\n}\n";
            require(bool(report),"report write");qaResult_=0;DestroyWindow(hwnd_);return;
        }
        default: throw std::runtime_error("unexpected UI verification step");
        }
        SetTimer(hwnd_,qaTimer,delay,nullptr);
    } catch(const std::exception& error) {
        std::ofstream report(std::filesystem::path(qaFolder_)/L"ui-smoke-error.txt");report<<error.what();qaResult_=1;DestroyWindow(hwnd_);
    }
}
LRESULT CALLBACK IslandWindow::windowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<IslandWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        self = static_cast<IslandWindow*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
        self->hwnd_ = hwnd; SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (!self) return DefWindowProcW(hwnd, message, wparam, lparam);
    try { return self->dispatch(message, wparam, lparam); }
    catch (...) {
        MessageBoxW(hwnd, L"WinIsland encountered a Windows API error and will close. Restart the app to try again.", L"WinIsland", MB_OK | MB_ICONERROR);
        DestroyWindow(hwnd); return 0; // Never unwind an exception through user32.
    }
}
void CALLBACK IslandWindow::eventProc(HWINEVENTHOOK, DWORD event, HWND window, LONG object, LONG, DWORD, DWORD) {
    if (!hookTarget) return;
    if (event == EVENT_SYSTEM_FOREGROUND || (object == OBJID_WINDOW && window == GetForegroundWindow()))
        PostMessageW(hookTarget, foregroundMessage, 0, 0);
}
Rect IslandWindow::surface() const {
    auto r=motion_.geometry().main;
    const float scale=.92f+.08f*static_cast<float>(visibility_.opacity(now()));
    r.x+=r.width*(1-scale)/2;r.width*=scale;return r;
}
Rect IslandWindow::bubbleSurface() const {
    return motion_.geometry().bubble;
}
float IslandWindow::radius() const { return std::min(surface().height / 2, static_cast<float>(settings_.cornerRadiusMax)); }
void IslandWindow::updateRegion() {
    const auto r = surface(); const float scale = dpi_ / 96.f;
    const auto bubble=bubbleSurface();
    const std::array<int,10> pixels{pixel(r.x,scale),pixel(r.y,scale),pixel(r.x+r.width,scale)+1,
        pixel(r.y+r.height,scale)+1,pixel(radius()*2,scale),pixel(radius()*2,scale),
        pixel(bubble.x,scale),pixel(bubble.y,scale),pixel(bubble.x+bubble.width,scale)+1,pixel(bubble.y+bubble.height,scale)+1};
    if(pixels==regionPixels_) return;
    HRGN region = CreateRoundRectRgn(pixels[0],pixels[1],pixels[2],pixels[3],pixels[4],pixels[5]);
    if (!region) throw std::runtime_error("Could not create island window region");
    if(bubble.width>.5f) {
        HRGN circle=CreateEllipticRgn(pixels[6],pixels[7],pixels[8],pixels[9]);
        if(!circle) { DeleteObject(region); throw std::runtime_error("Could not create media bubble region"); }
        const int combined=CombineRgn(region,region,circle,RGN_OR); DeleteObject(circle);
        if(combined==ERROR) { DeleteObject(region); throw std::runtime_error("Could not combine island regions"); }
    }
    if (!SetWindowRgn(hwnd_, region, TRUE)) {
        DeleteObject(region); throw std::runtime_error("Could not apply island window region");
    }
    regionPixels_=pixels;
}
void IslandWindow::refresh() {
    state_.notification=notifications_.queue().current()!=nullptr;
    state_.timer = pomodoro_.running();
    state_.statusPulse = systemStatus_.active();
    const auto& media=media_.snapshot();
    state_.media = media.sourceCount>0 && (!media.title.empty() || media.playing);
    if(media.binding!=visualBinding_) {
        renderer_.retainAlbum();outgoingTitle_=visualTitle_;outgoingArtist_=visualArtist_;
        visualBinding_=media.binding;sourceChangedAt_=lastFrame_=now();invalidateControls();
        SetTimer(hwnd_,sourceFadeTimer,200,nullptr);
    }
    visualTitle_=media.title;visualArtist_=media.artist;
    auto next = resolve(state_);
    const auto* priorNotice=noticeMotion_.notice();
    const auto* currentNotice=notifications_.queue().current();
    if(priorNotice && (!currentNotice || priorNotice->id!=currentNotice->id)) invalidateControls();
    noticeMotion_.present(notifications_.queue().current(),next.view==View::Notification,notifications_.enabled(),reducedMotion_);
    const double remaining=1000*(1-pomodoro_.progress(now()));
    if(timerRemaining_.settled() && timerRemaining_.target()!=remaining) lastFrame_=now();
    timerRemaining_.setTarget(remaining);
    if(reducedMotion_) timerRemaining_.snap();
    if((next.view==View::SingleActivity || next.view==View::DualActivity) && state_.media && !media.playing) next.width-=16;
    if (next.view != layout_.view || next.width != layout_.width || next.height != layout_.height || next.bubble!=layout_.bubble) {
        // Restart elapsed time on retarget so time spent idle does not skip the next animation.
        lastFrame_ = now(); transitionAt_=lastFrame_;
        motion_.retarget(next,settings_.activePreset(),reducedMotion_);
        layout_ = next;
        invalidateControls();
        if(next.view==View::Notification || next.view==View::SystemStatus || next.view==View::ClipboardPulse) wheelInput_.clear();
    }
    frameRequested_ = true;
    if(media.binding!=shownBinding_ || media.trackRevision!=shownTrack_) {
        shownBinding_=media.binding; shownTrack_=media.trackRevision; trackAt_=lastFrame_=now();
        if(state_.media && !reducedMotion_) { trackPulse_.setTarget(1.06); SetTimer(hwnd_,trackPulseTimer,100,nullptr); }
    }
    if(shownPlaying_!=media.playing) { shownPlaying_=media.playing; lastFrame_=now(); }
    artPresence_.setTarget(media.playing?1:.85);
    wavePresence_.setTarget(media.playing?1:0);
    syncVisibility();
    syncAudio();
    syncMediaClock();
    syncNotifications();
}
void IslandWindow::statusPulse() {
    SetTimer(hwnd_,statusTimer,1800,nullptr); refresh();
}
void IslandWindow::readPowerStatus() {
    SYSTEM_POWER_STATUS power{};
    if(GetSystemPowerStatus(&power) && power.ACLineStatus!=255 && power.BatteryFlag!=255) {
        const bool hasBattery=(power.BatteryFlag&128)==0;
        if(systemStatus_.observePower(power.ACLineStatus==1,hasBattery,power.BatteryLifePercent,now())) statusPulse();
    }
}
void IslandWindow::readMuteStatus() {
    bool muted=false;
    if(audio_.muted(muted) && systemStatus_.observeMute(muted,now())) statusPulse();
}
void IslandWindow::syncAudio() {
    const bool visibleMedia=layout_.view==View::SingleActivity || layout_.view==View::DualActivity || (layout_.view==View::Expanded && tab_==0);
    const bool needed=!hidden_ && !reducedMotion_ && media_.snapshot().playing && visibleMedia;
    if(needed!=audioActive_) {
        audioActive_=needed; audio_.active(needed);
        if(needed) SetTimer(hwnd_,audioTimer,33,nullptr);
        else { KillTimer(hwnd_,audioTimer); waveform_.sample(0); }
        lastFrame_=now();
    }
}
void IslandWindow::changeTab(int tab) {
    if(tab_==tab) return;
    invalidateControls();features_.select(tab,now(),reducedMotion_);
    tab_=features_.selected();tabAt_=lastFrame_=now();pinHover(-1);marqueeActive_=false;
    wheelInput_.clear();
}
void IslandWindow::invalidateControls() {
    // Message batches can preempt a view before another GPU-paced draw replaces its hit map.
    buttons_.clear(); pressedAction_=releaseAction_=hotAction_=0;
    press_.setTarget(1); hover_.setTarget(0); dragIndex_=-1; seeking_=false;
    if(!outgoingDrag_ && GetCapture()==hwnd_) ReleaseCapture();
    lastFrame_=now(); frameRequested_=true;
}
bool IslandWindow::controlsReady(int action) {
    if(visibility_.opacity(now())<.98) return false;
    if(layout_.view==View::Expanded) {
        return motion_.expandedOpacity()>=.98f && ((action>=300 && action<304) || features_.ready(now()));
    }
    const auto* current=notifications_.queue().current();
    const auto* shown=noticeMotion_.notice();
    return layout_.view==View::Notification && current && shown && current->id==shown->id
        && noticeMotion_.interactive() && motion_.notificationOpacity()*noticeMotion_.opacity()>=.98f;
}
void IslandWindow::updateHot(float x,float y) {
    int action=0;
    for(const auto& b:buttons_) if(b.bounds.contains(x,y)) { action=b.action; break; }
    if(action!=hotAction_) { hotAction_=action; hover_.setTarget(action?1:0); lastFrame_=now(); frameRequested_=true; }
    SetCursor(LoadCursorW(nullptr,action?IDC_HAND:IDC_ARROW));
}
void IslandWindow::syncNotifications() {
    auto& queue=notifications_.queue();
    POINT cursor{}; bool onBanner=false;
    if(!hidden_ && GetCursorPos(&cursor) && ScreenToClient(hwnd_,&cursor)) {
        const float scale=dpi_/96.f;
        onBanner=hitRounded(surface(),radius(),cursor.x/scale,cursor.y/scale);
    }
    queue.presentation(!hidden_ && layout_.view==View::Notification,onBanner,now());
    if((queue.current()!=nullptr)!=state_.notification) { refresh(); return; }
    if(queue.ticking()) SetTimer(hwnd_,notificationTimer,static_cast<UINT>(std::max(1.0,std::ceil(queue.remaining()*1000))),nullptr);
    else KillTimer(hwnd_,notificationTimer);
}
void IslandWindow::syncMediaClock() {
    const auto& media=media_.snapshot();
    const bool needed=!hidden_ && layout_.view==View::Expanded && tab_==0 && media.playing && media.timeline.valid();
    if(needed && !mediaClockActive_) { SetTimer(hwnd_,mediaClockTimer,1000,nullptr); mediaClockActive_=true; }
    else if(!needed && mediaClockActive_) { KillTimer(hwnd_,mediaClockTimer); mediaClockActive_=false; }
}
void IslandWindow::position(HMONITOR monitor) {
    MONITORINFO info{sizeof(info)};
    if (!GetMonitorInfoW(monitor, &info)) return;
    selectedMonitor_=info.rcMonitor;
    const float scale = dpi_ / 96.f;
    const int width = pixel(480,scale), height = pixel(200,scale);
    SetWindowPos(hwnd_, HWND_TOPMOST, info.rcMonitor.left + (info.rcMonitor.right-info.rcMonitor.left-width)/2,
        info.rcMonitor.top + pixel(inspect_?90.f:static_cast<float>(settings_.topOffsetDips),scale), width, height, SWP_NOACTIVATE);
}
void IslandWindow::updateFullscreen() {
    const HWND foreground = GetForegroundWindow();
    RECT bounds{}; MONITORINFO monitor{sizeof(monitor)};
    wchar_t name[64]{}; GetClassNameW(foreground, name, 64);
    const bool desktop = std::wcscmp(name,L"Progman") == 0 || std::wcscmp(name,L"WorkerW") == 0 || std::wcscmp(name,L"Shell_TrayWnd") == 0;
    const HMONITOR output = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTOPRIMARY);
    const bool sameMonitor = output == MonitorFromWindow(foreground, MONITOR_DEFAULTTOPRIMARY);
    const bool full = foreground && foreground != hwnd_ && !desktop && sameMonitor && !IsIconic(foreground)
        && GetWindowRect(foreground, &bounds) && GetMonitorInfoW(output, &monitor)
        && std::abs(bounds.left - monitor.rcMonitor.left) <= 1 && std::abs(bounds.top - monitor.rcMonitor.top) <= 1
        && std::abs(bounds.right - monitor.rcMonitor.right) <= 1 && std::abs(bounds.bottom - monitor.rcMonitor.bottom) <= 1;
    const bool suppressed=!inspect_ && autoHide_ && full;
    if(suppressed!=fullscreenSuppressed_) {
        fullscreenSuppressed_=suppressed;hovered_=sensorHovered_=corridor_=false;
        state_.expanded=false;wheelInput_.clear();invalidateControls();
        KillTimer(hwnd_,hoverTimer);KillTimer(hwnd_,collapseTimer);KillTimer(hwnd_,sensorHoverTimer);KillTimer(hwnd_,revealExpandTimer);
    }
    syncVisibility();refresh();
}
void IslandWindow::syncVisibility() {
    const auto timestamp=now();
    const auto& media=media_.snapshot();
    const bool activity=media.anyPlaying || pomodoro_.running() || notifications_.queue().current() || state_.clipboardPulse || systemStatus_.active();
    const bool interacting=hovered_ || sensorHovered_ || menuOpen_ || externalDrag_ || outgoingDrag_ || seeking_ || GetCapture()==hwnd_;
    visibility_.update(timestamp,{activity,interacting,fullscreenSuppressed_,settings_.hideWhenIdle,reducedMotion_});
    if(visibility_.state()==VisibilityState::Hiding && state_.expanded) {
        state_.expanded=false;layout_=resolve(state_);motion_.retarget(layout_,settings_.activePreset(),reducedMotion_);invalidateControls();
    }
    const bool hidden=visibility_.hidden();
    if(hidden!=hidden_) {
        if(!hidden) {if(shownBefore_) renderer_.resumeSurface(dpi_);shownBefore_=true;}
        hidden_=hidden;ShowWindow(hwnd_,hidden?SW_HIDE:SW_SHOWNOACTIVATE);
        lastFrame_=timestamp;frameRequested_=true;
        if(hidden) {state_.expanded=false;layout_=resolve(state_);motion_.retarget(layout_,settings_.activePreset(),true);corridor_=false;invalidateControls();}
        syncAudio();syncMediaClock();syncNotifications();
    }
    KillTimer(hwnd_,visibilityTimer);
    if(const auto deadline=visibility_.deadline()) SetTimer(hwnd_,visibilityTimer,static_cast<UINT>(std::max(1.0,std::ceil((*deadline-timestamp)*1000))),nullptr);
    RECT window{};GetWindowRect(hwnd_,&window);
    const bool sensorChanged=sensor_.configure(selectedMonitor_,dpi_,window.top+pixel(surface().y,dpi_/96.f),pixel(surface().width,dpi_/96.f),corridor_,visibility_.sensorEnabled() && (settings_.hideWhenIdle || corridor_));
    if(sensorChanged && !hidden) SetWindowPos(hwnd_,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
}
void IslandWindow::manualOpen() {
    if(fullscreenSuppressed_) return;
    visibility_.reveal(now(),reducedMotion_);state_.clipboardPulse=false;state_.expanded=true;
    KillTimer(hwnd_,hoverTimer);KillTimer(hwnd_,revealExpandTimer);refresh();
}
void IslandWindow::routeWheel(int delta,float x,float y) {
    const bool temporary=layout_.view==View::Notification || layout_.view==View::SystemStatus || layout_.view==View::ClipboardPulse;
    const auto route=wheelRoute(layout_.view==View::Expanded,tab_,shelfMode_,
        temporary || seeking_ || externalDrag_ || outgoingDrag_ || dragIndex_>=0 || fullscreenSuppressed_,x,y);
    const int steps=wheelInput_.consume(delta,route,now());
    if(!steps) return;
    if(route==WheelRoute::Features) {
        const int next=WheelAccumulator::feature(tab_,steps);
        manualOpen();
        const auto accumulated=wheelInput_;changeTab(next);wheelInput_=accumulated;
    } else if(route==WheelRoute::Clipboard) page_=WheelAccumulator::page(page_,steps,int((clipboard_.history().size()+2)/3));
    else if(route==WheelRoute::Pins) appsPage_=WheelAccumulator::page(appsPage_,steps,int((apps_.pins().size()+5)/6));
    else if(route==WheelRoute::Shelf) shelfPage_=WheelAccumulator::page(shelfPage_,steps,int((shelf_.paths().size()+2)/3));
    invalidateControls();refresh();
}

void IslandWindow::addTray() {
    tray_ = {}; tray_.cbSize = sizeof(tray_); tray_.hWnd = hwnd_; tray_.uID = 1;
    tray_.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    tray_.uCallbackMessage = trayMessage; tray_.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(tray_.szTip, L"WinIsland - right-click for controls");
    if (!Shell_NotifyIconW(NIM_ADD, &tray_)) throw std::runtime_error("Could not create tray icon");
    tray_.uVersion = NOTIFYICON_VERSION_4; Shell_NotifyIconW(NIM_SETVERSION, &tray_);
}
void IslandWindow::showMenu() {
    notifications_.checkAccess(); refresh();
    settings_.notificationsEnabled = notifications_.enabled() || notifications_.requesting();
    if(settingsWindow_) settingsWindow_->refreshFromStore();
    HMENU menu = CreatePopupMenu(); if (!menu) return;
    AppendMenuW(menu, MF_STRING, menuSettings, L"Settings...");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, menuExpand, L"Open island");
    AppendMenuW(menu, MF_STRING, menuMove, L"Move to active monitor");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (clipboard_.enabled()?MF_CHECKED:0), menuClipboard, L"Capture clipboard (text only)");
    AppendMenuW(menu, MF_STRING | (notifications_.enabled()?MF_CHECKED:0) | (notifications_.requesting()?MF_GRAYED:0),notificationEnable,L"Notification previews");
    AppendMenuW(menu, MF_STRING | (notifications_.enabled()?0:MF_GRAYED),notificationTest,L"Send test notification");
    AppendMenuW(menu, MF_STRING | (autoHide_?MF_CHECKED:0), menuHide, L"Hide in fullscreen");
    AppendMenuW(menu, MF_STRING | (reducedMotion_?MF_CHECKED:0), menuMotion, L"Reduce motion");
    for (int i = 0; i < static_cast<int>(themes.size()); ++i)
        AppendMenuW(menu, MF_STRING | (theme_ == i ? MF_CHECKED : 0), static_cast<UINT_PTR>(200+i), themes[i].name);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, menuExit, L"Quit WinIsland");
    POINT cursor{}; GetCursorPos(&cursor);
    menuOpen_=true;syncVisibility();
    menuSource_ = GetForegroundWindow();
    // Shell notification menus require foreground activation for reliable outside-click dismissal.
    // It is the sole focus exception; overlay buttons themselves remain non-activating.
    SetForegroundWindow(hwnd_);
    const int action = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
        cursor.x, cursor.y, 0, hwnd_, nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0); DestroyMenu(menu);menuOpen_=false;syncVisibility();
    if (menuSource_ && menuSource_ != hwnd_ && IsWindow(menuSource_) && GetForegroundWindow() == hwnd_)
        SetForegroundWindow(menuSource_);
    if (action) invoke(action);
}
void IslandWindow::setClipboard(bool enabled) {
    if (!clipboard_.enable(hwnd_,enabled))
        MessageBoxW(hwnd_, L"Clipboard monitoring could not be enabled. Try restarting WinIsland.", L"WinIsland", MB_OK|MB_ICONWARNING);
    page_ = 0; refresh();
}
void IslandWindow::handleClipboard() {
    const auto result=clipboard_.capture();
    if(result==ClipboardCapture::Busy && retryCount_<3) SetTimer(hwnd_,retryTimer,40,nullptr);
    else KillTimer(hwnd_,retryTimer);
    if (result==ClipboardCapture::Added) {
        retryCount_ = 0;
        state_.clipboardPulse = true; SetTimer(hwnd_,pulseTimer,static_cast<UINT>(settings_.clipboardPulseMs),nullptr); page_ = 0; refresh();
    }
}
void IslandWindow::syncTimer() {
    if (pomodoro_.running()) SetTimer(hwnd_, clockTimer, 200, nullptr);
    else KillTimer(hwnd_, clockTimer);
    refresh();
}
void IslandWindow::invoke(int action) {
    if(action>=600 && action<612) {
        if(!apps_.launch(static_cast<std::size_t>(action-600),hwnd_))
            MessageBoxW(hwnd_,L"This pin could not be opened. Check its target in pins.json.",L"WinIsland",MB_OK|MB_ICONINFORMATION);
        return;
    }
    if(action>=700 && action<708) return; // Shelf rows are dragged, not launched on click.
    if(action>=800 && action<808) { shelf_.remove(static_cast<std::size_t>(action-800)); shelfPage_=0; refresh(); return; }
    if (action >= 200 && action < 200 + static_cast<int>(themes.size())) {
        settings_.themeIndex = action - 200;
        settings_.notifyChanged();
        return;
    }
    if (action >= 300 && action < 304) { changeTab(action-300); refresh(); return; }
    if (action >= 400 && action <= 490) { pomodoro_.setMinutes(action-400); syncTimer(); return; }
    if (action >= 500 && action < 515) {
        if (clipboard_.copy(static_cast<std::size_t>(action-500))) {
            state_.expanded = false; state_.clipboardPulse = true; SetTimer(hwnd_,pulseTimer,static_cast<UINT>(settings_.clipboardPulseMs),nullptr); refresh();
        } else MessageBoxW(hwnd_, L"The clipboard is busy. Try copying this item again.", L"WinIsland", MB_OK|MB_ICONINFORMATION);
        return;
    }
    switch(action) {
    case notificationOpen: {
        const auto* notice=notifications_.queue().current();
        if(!notice) break;
        const auto id=notice->id;
        if(notifications_.openSource()) { notifications_.queue().remove(id,now()); refresh(); }
        else MessageBoxW(hwnd_,L"Windows could not open this notification's app.",L"WinIsland",MB_OK|MB_ICONINFORMATION);
        break;
    }
    case notificationDismiss: notifications_.queue().dismiss(now()); refresh(); break;
    case notificationTest:
        if(!notifications_.sendTest()) MessageBoxW(hwnd_,notifications_.status().c_str(),L"WinIsland",MB_OK|MB_ICONINFORMATION);
        refresh(); break;
    case notificationEnable:
        if(!notifications_.packaged()) MessageBoxW(hwnd_,L"Notification previews require the installed MSIX build. The portable app can still use all other features.",L"WinIsland",MB_OK|MB_ICONINFORMATION);
        else { settings_.notificationsEnabled = !(notifications_.enabled() || notifications_.requesting()); settings_.notifyChanged(); }
        refresh(); break;
    case mediaToggle: media_.command(MediaCommand::Toggle); refresh(); break;
    case mediaPrevious: media_.command(MediaCommand::Previous); refresh(); break;
    case mediaNext: media_.command(MediaCommand::Next); refresh(); break;
    case mediaSource: media_.nextSource(); refresh(); break;
    case mediaRetry: media_.initialize(hwnd_,mediaMessage); refresh(); break;
    case appsPins: invalidateControls();wheelInput_.clear();shelfMode_=false;refresh();break;
    case appsShelf: invalidateControls();wheelInput_.clear();shelfMode_=true;refresh();break;
    case pinsEdit: apps_.edit(hwnd_); break;
    case pinsReload:
        pinHover(-1); renderer_.clearIcons(); apps_.reload(); appsPage_=0;
        if(!apps_.error().empty()) MessageBoxW(hwnd_,apps_.error().c_str(),L"WinIsland",MB_OK|MB_ICONINFORMATION);
        refresh(); break;
    case shelfClear: shelf_.clear(); shelfPage_=0; refresh(); break;
    case appsPrev: appsPage_=std::max(0,appsPage_-1); refresh(); break;
    case appsNext: appsPage_=std::min(std::max(0,static_cast<int>((apps_.pins().size()+5)/6)-1),appsPage_+1); refresh(); break;
    case shelfPrev: shelfPage_=std::max(0,shelfPage_-1); refresh(); break;
    case shelfNext: shelfPage_=std::min(std::max(0,static_cast<int>((shelf_.paths().size()+2)/3)-1),shelfPage_+1); refresh(); break;
    case timerToggle: if (pomodoro_.running()) pomodoro_.pause(now()); else pomodoro_.start(now()); syncTimer(); break;
    case timerReset: pomodoro_.reset(); syncTimer(); break;
    case timerSkip: pomodoro_.skip(); syncTimer(); break;
    case timerMinus: pomodoro_.setMinutes(pomodoro_.durationMinutes()-1); syncTimer(); break;
    case timerPlus: pomodoro_.setMinutes(pomodoro_.durationMinutes()+1); syncTimer(); break;
    case clipEnable: case menuClipboard: settings_.clipboardCapture = !settings_.clipboardCapture; settings_.notifyChanged(); break;
    case clipClear: clipboard_.clear(); page_ = 0; refresh(); break;
    case pagePrevious: page_ = std::max(0,page_-1); refresh(); break;
    case pageNext: page_ = std::min(static_cast<int>((clipboard_.history().size()+2)/3)-1,page_+1); page_ = std::max(0,page_); refresh(); break;
    case menuSettings: openSettings(); break;
    case menuExit: if (settingsWindow_) settingsWindow_->close(); DestroyWindow(hwnd_); break;
    case menuExpand: manualOpen(); break;
    case menuHide: settings_.hideInFullscreen = !settings_.hideInFullscreen; settings_.notifyChanged(); break;
    case menuMove: position(MonitorFromWindow(menuSource_ ? menuSource_ : GetForegroundWindow(),MONITOR_DEFAULTTOPRIMARY)); updateFullscreen(); refresh(); break;
    case menuMotion: settings_.reducedMotion = !settings_.reducedMotion; settings_.notifyChanged(); break;
    default: break;
    }
}
void IslandWindow::button(Rect r, std::wstring label, int action, bool active,bool enabled) {
    const auto& t = themes[theme_];
    const auto hit=r;
    const bool depressed=(pressedAction_==action || (pressedAction_==0 && releaseAction_==action));
    const float scale=depressed?static_cast<float>(press_.position()):1;
    r={r.x+r.width*(1-scale)/2,r.y+r.height*(1-scale)/2,r.width*scale,r.height*scale};
    renderer_.rounded(r, 9, active && enabled ? t.accent : t.raised);
    if(enabled && hotAction_==action) renderer_.rounded(r,9,t.text,.08f*static_cast<float>(hover_.position()));
    renderer_.text(label, r, enabled?(active?t.surface:t.text):t.muted, 0, true);
    if(enabled) buttons_.push_back({hit,std::move(label),action,active});
}
void IslandWindow::glyphButton(Rect r,int kind,int action,unsigned fill,bool enabled,std::wstring label) {
    const auto& t=themes[theme_];
    const bool pressed=pressedAction_==action || (!pressedAction_ && releaseAction_==action);
    const float scale=pressed?static_cast<float>(press_.position()):1.f;
    const Rect glyph{r.x+r.width*(1-scale)/2,r.y+r.height*(1-scale)/2,r.width*scale,r.height*scale};
    if(fill) renderer_.rounded(glyph,glyph.height/2,enabled?fill:t.raised);
    if(enabled && hotAction_==action) renderer_.rounded(glyph,glyph.height/2,t.text,.08f*static_cast<float>(hover_.position()));
    renderer_.mediaGlyph(glyph,kind,fill?0xFFFFFF:t.text,enabled?1.f:.35f);
    if(enabled) buttons_.push_back({r,std::move(label),action,false});
}
void IslandWindow::draw() {
    const auto& t = themes[theme_]; const auto r = surface();
    const auto& media=media_.snapshot(); renderer_.setAlbumArt(media.art,media.artRevision);
    renderer_.begin(); buttons_.clear(); marqueeActive_=false;
    renderer_.pushContent({0,0,480,200},0,static_cast<float>(visibility_.opacity(now())));
    renderer_.rounded(r,radius(),t.surface,settings_.surfaceOpacity);
    renderer_.pushContent(r,radius(),1);
    if(state_.media && settings_.albumArtTint && renderer_.hasAlbum()) {
        const float tintAlpha = media.playing ? settings_.albumTintIntensity : settings_.albumTintIntensity * 0.45f;
        if (tintAlpha > 0.001f) renderer_.glow({r.x-24,r.y-28,150,std::min(r.height+56,160.f)},renderer_.albumAccent(),tintAlpha);
    }
    renderer_.popContent();
    renderer_.outline({r.x+.7f,r.y+.7f,r.width-1.4f,r.height-1.4f},std::max(0.f,radius()-.7f),t.border);
    const auto bubble=bubbleSurface();
    if(bubble.width>.5f) {
        renderer_.rounded(bubble,bubble.width/2,t.surface);
        const unsigned pAccent=pomodoro_.phase()==Phase::Focus?0xFF3B30:0x30D158;
        const float reveal=motionRange(bubble.width,8.f,32.f);
        if(reveal>0) {
            renderer_.pushContent(bubble,bubble.width/2,reveal);
            const float pad=4.f;
            renderer_.ring({bubble.x+pad,bubble.y+pad,bubble.width-pad*2,bubble.height-pad*2},1.f,t.border,2.f);
            renderer_.ring({bubble.x+pad,bubble.y+pad,bubble.width-pad*2,bubble.height-pad*2},
                static_cast<float>(timerRemaining_.position()/1000),pAccent,2.f);
            const float dot=5.f*static_cast<float>(timerPulse_.position());
            renderer_.rounded({bubble.x+(bubble.width-dot)/2,bubble.y+(bubble.height-dot)/2,dot,dot},dot/2,pAccent);
            renderer_.popContent();
        }
    }
    const bool targetExpanded=layout_.view==View::Expanded;
    const float expandedAlpha=motion_.expandedOpacity();
    if(expandedAlpha>0) {
        renderer_.pushContent(r,radius(),expandedAlpha,.98f+.02f*expandedAlpha,6.f*(1-expandedAlpha));
        drawExpanded();
        renderer_.popContent();
        if(!targetExpanded || motion_.expandedOpacity()<.98f) buttons_.clear();
    }
    if(layout_.view!=View::Notification) {
        const float compactAlpha=motion_.compactOpacity();
        if(compactAlpha>0) { renderer_.pushContent(r,radius(),compactAlpha); drawCompact(); renderer_.popContent(); }
    }
    if(const auto* notice=noticeMotion_.notice()) {
        const float alpha=motion_.notificationOpacity()*noticeMotion_.opacity();
        if(alpha>0) {
            const bool interactive=layout_.view==View::Notification && controlsReady();
            renderer_.pushContent(r,radius(),alpha,1,4.f*(1-alpha));
            drawNotification(*notice,interactive); renderer_.popContent();
        }
    }
    const bool mediaSurface=layout_.view==View::Expanded || layout_.view==View::SingleActivity || layout_.view==View::DualActivity;
    if(mediaSurface && (state_.media || (targetExpanded && tab_==0 && media.sourceCount))) {
        const auto panel=features_.frame(0,now());
        const float compact=motion_.compactOpacity();
        const float artAlpha=targetExpanded?compact+(1-compact)*panel.opacity:1.f;
        renderer_.pushContent(r,radius(),1,1,panel.y*motion_.expansion());drawArtwork(artAlpha);renderer_.popContent();
    }
    renderer_.popContent();
    renderer_.end(captureFrame_.empty()?nullptr:captureFrame_.c_str());captureFrame_.clear();++renderedFrames_;
}
void IslandWindow::drawExpanded() {
        const auto& t=themes[theme_];
        constexpr const wchar_t* tabs[]{L"Media",L"Pomodoro",L"Clipboard",L"Apps"};
        for(int i=0;i<4;++i) {
            const Rect tab{76.f+i*84.f,9,78,23};
            if(hotAction_==300+i) renderer_.rounded(tab,11,t.text,.08f*static_cast<float>(hover_.position()));
            renderer_.text(tabs[i],tab,tab_==i?t.text:t.muted,tab_==i?6:3,true);
            if(tab_==i) renderer_.rounded({tab.x+31,tab.y+21,16,2},1,t.text,.75f);
            buttons_.push_back({tab,tabs[i],300+i,tab_==i});
        }
        for(int panel=0;panel<4;++panel) {
            const auto frame=features_.frame(panel,now());if(frame.opacity<=0) continue;
            const auto count=buttons_.size();
            renderer_.pushContent({surface().x,38,surface().width,140},0,frame.opacity,1,frame.y);
            drawPanel(panel);renderer_.popContent();
            if(panel!=tab_ || !features_.ready(now())) buttons_.resize(count);
        }
}
void IslandWindow::drawPanel(int panel) {
        const auto& t=themes[theme_];
        if(panel==0) drawMedia();
        else if (panel == 1) {
            renderer_.text(pomodoro_.phaseName(),{38,52,115,26},t.text,2);
            renderer_.text(std::to_wstring(pomodoro_.completedFocus())+L" sessions done",{38,79,120,17},t.muted,3);
            renderer_.tabularText(pomodoro_.display(now()),{171,48,220,48},t.text,1,DWRITE_TEXT_ALIGNMENT_CENTER);
            const unsigned accent=pomodoro_.phase()==Phase::Focus?0xFF3B30:0x30D158;
            const float ringSize=24.f*static_cast<float>(timerPulse_.position());
            const Rect gauge{412.f-ringSize/2,69.f-ringSize/2,ringSize,ringSize};
            renderer_.ring(gauge,1,t.border,2);
            renderer_.ring(gauge,static_cast<float>(timerRemaining_.position()/1000),accent,2);
            const Rect track{178,99,217,3}; renderer_.rounded(track,1.5f,t.border);
            renderer_.rounded({track.x,track.y,track.width*static_cast<float>(pomodoro_.progress(now())),track.height},1.5f,accent);
            button({38,106,48,24},L"15m",415,false,!pomodoro_.running()); button({91,106,48,24},L"25m",425,false,!pomodoro_.running()); button({144,106,48,24},L"50m",450,false,!pomodoro_.running());
            button({310,106,38,24},L"-",timerMinus,false,!pomodoro_.running()); button({354,106,38,24},L"+",timerPlus,false,!pomodoro_.running());
            button({38,139,174,29},pomodoro_.running()?L"Pause":L"Start",timerToggle,true);
            button({222,139,92,29},L"Reset",timerReset); button({324,139,99,29},L"Skip phase",timerSkip);
        } else if (panel == 2) {
            if (!clipboard_.enabled()) {
                renderer_.text(L"Keep your last 15 text copies here.",{42,58,398,26},t.text,0,true);
                renderer_.text(L"Stored in memory until you quit or clear history.",{42,84,398,24},t.muted,3,true);
                button({133,124,214,32},L"Enable clipboard history",clipEnable,true);
            } else {
                const auto count = clipboard_.history().size();
                renderer_.text(std::to_wstring(count)+L" saved items · click to copy",{40,47,284,23},t.muted,3);
                button({366,48,62,22},L"Clear",clipClear);
                if (!count) renderer_.text(L"Copy some text to get started.",{48,86,384,38},t.muted,0,true);
                for (int row = 0; row < 3; ++row) {
                    const auto index = static_cast<std::size_t>(page_*3+row);
                    if (index >= count) break;
                    button({40,74.f+row*28,388,25},preview(ClipboardService::wide(clipboard_.history().at(index))),500+static_cast<int>(index));
                }
                if (count > 3) {
                    button({40,159,50,17},L"<",pagePrevious);
                    renderer_.text(std::to_wstring(page_+1)+L" / "+std::to_wstring((count+2)/3),{95,159,280,17},t.muted,3,true);
                    button({378,159,50,17},L">",pageNext);
                }
            }
        } else drawApps();
}
void IslandWindow::drawWave(Rect bounds,unsigned color,bool compactMeter) {
    const auto bars=waveform_.heights(now());
    const float barWidth=compactMeter?1.8f:2.5f,spacing=compactMeter?1.2f:1.5f;
    for(std::size_t i=0;i<bars.size();++i) {
        const float h=(3.f+(reducedMotion_?0.f:bars[i]-3.f)*static_cast<float>(wavePresence_.position()))*(compactMeter?.44f:1.f);
        renderer_.rounded({bounds.x+static_cast<float>(i)*(barWidth+spacing),bounds.y+(bounds.height-h)/2,barWidth,h},barWidth/2,color);
    }
}
void IslandWindow::drawCompact() {
    const auto& t=themes[theme_]; const auto r=surface();
    const float cy=r.y+r.height/2;
    if(layout_.view==View::ClipboardPulse) {
        renderer_.rounded({r.x+10,cy-10,20,20},10,0x30D158,.16f);
        const float check=reducedMotion_?1:smoothProgress(now()-transitionAt_,.03,.20);
        const float first=std::min(check*2,1.f),second=std::max(check*2-1,0.f);
        renderer_.line(r.x+15,cy,r.x+15+4*first,cy+4*first,0x30D158,1.8f);
        renderer_.line(r.x+19,cy+4,r.x+19+6*second,cy+4-8*second,0x30D158,1.8f);
        renderer_.text(L"Copied",{r.x+40,r.y,r.width-105,r.height},t.text,0);
        auto kind=std::wstring(L"Text");
        std::optional<unsigned> swatch;
        if(clipboard_.history().size()) {
            const auto value=ClipboardService::wide(clipboard_.history().at(0));
            if(value.starts_with(L"https://") || value.starts_with(L"http://")) kind=L"Link";
            swatch=hexSwatch(value);
        }
        if(swatch) {
            renderer_.rounded({r.x+r.width-72,cy-10,60,20},10,t.raised);
            renderer_.rounded({r.x+r.width-67,cy-6,12,12},4,*swatch);
            renderer_.text(L"#Hex",{r.x+r.width-52,cy-10,36,20},t.muted,3,true);
        } else {
            renderer_.rounded({r.x+r.width-52,cy-10,40,20},10,t.raised);
            renderer_.text(kind,{r.x+r.width-52,cy-10,40,20},t.muted,3,true);
        }
    } else if(layout_.view==View::SystemStatus) {
        if(systemStatus_.kind()==StatusKind::Charging) {
            renderer_.text(L"Charging",{r.x+16,r.y,r.width-105,r.height},t.text,6);
            const auto percent=systemStatus_.percent();
            renderer_.tabularText(percent<=100?std::to_wstring(percent)+L"%":L"",{r.x+r.width-100,r.y,48,r.height},0x30D158,4,DWRITE_TEXT_ALIGNMENT_TRAILING);
            const float reveal=reducedMotion_?1:smoothProgress(now()-transitionAt_,0,.26);
            const float size=24.f+4.f*reveal;
            renderer_.batteryGlyph({r.x+r.width-16-size,cy-6,size,12},percent<=100?percent/100.f:0.f,0x30D158,0x30D158);
        } else {
            const bool silent=systemStatus_.kind()==StatusKind::Muted;
            const unsigned color=silent?0xFF3B30:0x30D158;
            renderer_.rounded({r.x+8,cy-13,48,26},13,color);
            const float reveal=reducedMotion_?1:smoothProgress(now()-transitionAt_,0,.22);
            renderer_.mediaGlyph({r.x+18-4*(1-reveal),cy-11,28,22},silent?7:8,0xFFFFFF,reveal);
            renderer_.text(silent?L"Silent":L"Sound on",{r.x+70,r.y,r.width-88,r.height},color,6);
        }
    } else if(state_.media) {
        const Rect title{r.x+39,r.y,r.width-85,r.height};
        sourceText(false,title,t.text,6);
        drawWave({r.x+r.width-35,cy-9,23,18},renderer_.hasAlbum()?renderer_.albumAccent():t.accent);
    } else if(pomodoro_.running()) {
        const unsigned accent=pomodoro_.phase()==Phase::Focus?0xFF3B30:0x30D158;
        const float dot=6*static_cast<float>(timerPulse_.position());
        renderer_.rounded({r.x+17-dot/2,cy-dot/2,dot,dot},dot/2,accent);
        renderer_.text(pomodoro_.phase()==Phase::Focus?L"Focus":L"Break",{r.x+32,r.y,70,r.height},t.muted,3);
        renderer_.tabularText(pomodoro_.display(now()),{r.x+r.width-99,r.y,62,r.height},t.text,4,DWRITE_TEXT_ALIGNMENT_CENTER);
        renderer_.ring({r.x+r.width-28,cy-8,16,16},1,t.border,2);
        renderer_.ring({r.x+r.width-28,cy-8,16,16},static_cast<float>(timerRemaining_.position()/1000),accent,2);
    } else {
        renderer_.rounded({r.x+17,cy-2,4,4},2,t.accent);
        renderer_.text(L"WinIsland",{r.x+29,r.y,r.width-43,r.height},t.text,3,true);
    }
}
void IslandWindow::drawNotification(const NotificationNotice& value,bool interactive) {
    const auto* notice=&value;
    const auto buttonCount=buttons_.size();
    const auto& t=themes[theme_]; const auto r=surface();
    // Circular avatar/app badge on the left, muted label above bold title, circular dismiss on right.
    const Rect avatar{r.x+14,r.y+21,34,34};
    renderer_.rounded(avatar,17,t.raised);
    auto initial=notice->app.empty()?std::wstring(L"N"):notice->app.substr(0,1);
    if(!initial.empty() && initial[0]>=0xD800 && initial[0]<=0xDBFF && notice->app.size()>1) initial=notice->app.substr(0,2);
    renderer_.text(initial,avatar,t.text,6,true);
    renderer_.text(notice->app.empty()?L"Notification":notice->app,{r.x+58,r.y+8,r.width-152,16},t.muted,3);
    renderer_.text(notice->title,{r.x+58,r.y+23,r.width-152,21},t.text,6);
    renderer_.text(notice->body,{r.x+58,r.y+44,r.width-152,27},t.muted,3,false,true);
    glyphButton({r.x+r.width-86,r.y+22,32,32},5,notificationDismiss,0xFF3B30,true,L"Dismiss");
    glyphButton({r.x+r.width-46,r.y+22,32,32},6,notificationOpen,0x30D158,!notice->appId.empty(),L"Open app");
    if(!interactive) buttons_.resize(buttonCount);
}
void IslandWindow::drawArtwork(float opacity) {
    if(opacity<=0) return;
    const auto& media=media_.snapshot(); const auto& t=themes[theme_];
    const float presence=static_cast<float>(artPresence_.position());
    const float pulse=reducedMotion_?1.f:static_cast<float>(trackPulse_.position());
    auto art=motion_.artwork(presence);
    const float inset=art.width*(1-pulse)/2;
    art={art.x+inset,art.y+inset,art.width-2*inset,art.height-2*inset};
    const float expanded=motion_.expansion();
    const float alpha=opacity*(media.playing?1.f:.65f+.35f*expanded);
    renderer_.pushContent(surface(),radius(),alpha);
    const float incoming=reducedMotion_?1:smoothProgress(now()-sourceChangedAt_,0,.200);
    if(incoming<1) {
        if(!renderer_.album(art,6.f+4.f*expanded,1-incoming,true)) {renderer_.pushContent(surface(),radius(),1-incoming);renderer_.text(L"\u266B",art,t.muted,0,true);renderer_.popContent();}
    } else {renderer_.clearOutgoingAlbum();outgoingTitle_.clear();outgoingArtist_.clear();}
    if(!renderer_.album(art,6.f+4.f*expanded,incoming)) {
        renderer_.pushContent(surface(),radius(),incoming);
        renderer_.rounded(art,6.f+4.f*expanded,t.raised);
        renderer_.text(L"\u266B",art,t.muted,expanded>.5f?2:0,true);
        renderer_.popContent();
    }
    renderer_.popContent();
}
void IslandWindow::sourceText(bool artist,Rect bounds,unsigned color,int size) {
    const auto& media=media_.snapshot();
    const auto& prior=artist?outgoingArtist_:outgoingTitle_;
    const auto incoming=reducedMotion_?1.f:smoothProgress(now()-sourceChangedAt_,0,.200);
    if(incoming<1 && !prior.empty()) {
        renderer_.pushContent(surface(),radius(),1-incoming);renderer_.text(prior,bounds,color,size);renderer_.popContent();
    }
    const auto value=artist?(media.artist.empty()?media.source:media.artist):(media.title.empty()?L"Media player":media.title);
    renderer_.pushContent(surface(),radius(),incoming);
    marqueeActive_|=renderer_.marquee(value,bounds,color,size,now()-trackAt_,media.playing && !reducedMotion_);
    renderer_.popContent();
}
void IslandWindow::drawMedia() {
    const auto& t=themes[theme_]; const auto& media=media_.snapshot();
    if(!media.sourceCount) {
        renderer_.text(media.ready?L"Play music or video in a supported app.":media.status,{38,67,390,38},t.text,6,true);
        renderer_.text(L"Available players appear here automatically.",{38,103,390,25},t.muted,3,true);
        if(!media.ready && !media.connecting) button({163,136,144,30},L"Try again",mediaRetry);
        return;
    }
    // Top row: 52x52 rounded album art, SemiBold title + muted artist, top-right live waveform.
    sourceText(false,{108,42,270,25},t.text,5);
    sourceText(true,{108,67,270,20},t.muted,0);
    drawWave({396,51,23,20},renderer_.hasAlbum()?renderer_.albumAccent():t.accent);
    if(hotAction_==mediaSource) renderer_.text(media.source+L"  "+std::to_wstring(media.sourceIndex+1)+L"/"+std::to_wstring(media.sourceCount),{108,89,270,14},t.muted,3);

    // Middle row: elapsed time (2:50), crisp white progress bar, negative remaining time (-0:51).
    const Rect track=mediaSeekTrack;
    renderer_.rounded(track,2.f,0x3A3A3C);
    if(media.timeline.valid()) {
        const double total=std::max(0.0,media.timeline.end-media.timeline.start);
        const double position=seeking_?media.timeline.seekPosition(seekFraction_):media.timeline.positionAt(now());
        const double elapsed=std::clamp(position-media.timeline.start,0.0,total);
        const double remaining=std::max(0.0,total-elapsed);
        const double progress=total>0.0?elapsed/total:0.0;
        renderer_.rounded({track.x,track.y,track.width*static_cast<float>(progress),track.height},2.f,t.text);
        if(seeking_ || hotAction_==mediaSeek) renderer_.rounded({track.x+track.width*static_cast<float>(progress)-4.f,track.y-2,8,8},4.f,t.text);
        renderer_.tabularText(mediaTime(elapsed),{42,105,46,18},t.muted,3,DWRITE_TEXT_ALIGNMENT_LEADING);
        renderer_.tabularText(L"-"+mediaTime(remaining),{384,105,46,18},t.muted,3,DWRITE_TEXT_ALIGNMENT_TRAILING);
        if(media.timeline.canSeek() && !media.busy) buttons_.push_back({{track.x-2,track.y-8,track.width+4,20},L"Seek",mediaSeek,false});
    }

    // Bottom row: centered vector transport controls + bottom-right AirPlay/source switcher.
    glyphButton({157,135,38,32},0,mediaPrevious,0,media.canPrevious && !media.busy,L"Previous");
    const bool toggle=media.canToggle || (media.playing?media.canPause:media.canPlay);
    glyphButton({219,132,42,38},media.playing?2:1,mediaToggle,0,toggle && !media.busy,media.playing?L"Pause":L"Play");
    glyphButton({285,135,38,32},3,mediaNext,0,media.canNext && !media.busy,L"Next");
    glyphButton({392,138,30,28},4,mediaSource,0,media.sourceCount>1,L"Switch player");
}
void IslandWindow::drawApps() {
    const auto& t=themes[theme_];
    button({38,49,102,23},L"Pinned apps",appsPins,!shelfMode_);
    button({146,49,114,23},L"Shelf ("+std::to_wstring(shelf_.paths().size())+L")",appsShelf,shelfMode_);
    if(!shelfMode_) {
        button({284,49,68,23},L"Edit",pinsEdit); button({358,49,70,23},L"Reload",pinsReload);
        const auto& pins=apps_.pins();
        if(pins.empty()) renderer_.text(apps_.error().empty()?L"Add your apps to pins.json with Edit.":L"Check pins.json, then choose Reload.",{40,90,388,40},t.muted,0,true);
        for(int n=0;n<6;++n) {
            const std::size_t index=static_cast<std::size_t>(appsPage_*6+n); if(index>=pins.size()) break;
            const Rect r{38.f+(n%3)*132.f,79.f+(n/3)*37.f,126,32};
            renderer_.rounded(r,9,t.raised);
            const float size=24.f*static_cast<float>(pinScales_[index].position());
            renderer_.icon(apps_.icon(index),{r.x+17-size/2,r.y+16-size/2,size,size});
            renderer_.text(wide(pins[index].name),{r.x+34,r.y,87,r.height},t.text,3);
            buttons_.push_back({r,wide(pins[index].name),600+static_cast<int>(index),false});
        }
        button({38,158,46,17},L"<",appsPrev); button({382,158,46,17},L">",appsNext);
        renderer_.text(std::to_wstring(appsPage_+1)+L" / "+std::to_wstring(std::max<std::size_t>(1,(pins.size()+5)/6)),{90,158,285,17},t.muted,3,true);
    } else {
        button({358,49,70,23},L"Clear",shelfClear);
        const auto& paths=shelf_.paths();
        if(paths.empty()) {
            renderer_.text(L"Drop up to 8 files here.",{40,89,388,26},t.text,0,true);
            renderer_.text(L"Drag them out into another app when ready.",{40,118,388,20},t.muted,3,true);
        }
        for(int n=0;n<3;++n) {
            const std::size_t index=static_cast<std::size_t>(shelfPage_*3+n); if(index>=paths.size()) break;
            const auto slash=paths[index].find_last_of(u"\\/");
            const auto name=wide(slash==std::u16string::npos || slash+1==paths[index].size()?paths[index]:paths[index].substr(slash+1));
            button({38,79.f+n*26,342,23},name,700+static_cast<int>(index));
            button({386,79.f+n*26,42,23},L"x",800+static_cast<int>(index));
        }
        button({38,158,46,17},L"<",shelfPrev); button({382,158,46,17},L">",shelfNext);
        renderer_.text(L"Drag a file to share · "+std::to_wstring(shelfPage_+1)+L" / "+std::to_wstring(std::max<std::size_t>(1,(paths.size()+2)/3)),{90,158,285,17},t.muted,3,true);
    }
}
void IslandWindow::dragHover(bool entered) {
    externalDrag_=entered;
    if(entered) {
        KillTimer(hwnd_,hoverTimer); KillTimer(hwnd_,collapseTimer);
        visibility_.reveal(now(),reducedMotion_);changeTab(3);shelfMode_=true;state_.clipboardPulse=false;state_.expanded=true;
    } else if(!hovered_) SetTimer(hwnd_,collapseTimer,static_cast<UINT>(settings_.collapseDelayMs),nullptr);
    refresh();
}
void IslandWindow::pinHover(int index) {
    if(index==hotPin_) return;
    hotPin_=index; lastFrame_=now();
    for(std::size_t n=0;n<pinScales_.size();++n) pinScales_[n].setTarget(static_cast<int>(n)==index?static_cast<double>(settings_.pinHoverScale):1.0);
    frameRequested_=true;
}
bool IslandWindow::acceptFiles(const std::vector<std::u16string>& paths) {
    // Atomic model validation comes before any state change. No file bytes are read or staged.
    for(const auto& path:paths) if(GetFileAttributesW(wide(path).c_str())==INVALID_FILE_ATTRIBUTES) return false;
    if(!shelf_.addBatch(paths)) return false;
    shelfPage_=0;changeTab(3);shelfMode_=true;refresh(); return true;
}
void IslandWindow::loadSettings() {
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &local))) return;
    const auto folder = std::wstring(local)+L"\\WinIsland"; CoTaskMemFree(local);
    CreateDirectoryW(folder.c_str(),nullptr); settingsPath_ = folder+L"\\settings.ini";
    settings_.loadFromIni(settingsPath_);
    theme_ = settings_.themeIndex;
    reducedMotion_ = settings_.reducedMotion;
    autoHide_ = settings_.hideInFullscreen;
}
void IslandWindow::saveSettings() {
    settings_.saveToIni(settingsPath_);
}
void IslandWindow::applySettings() {
    theme_ = settings_.themeIndex;
    BOOL animations = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animations,0)) settings_.systemReducedMotion = !animations;
    reducedMotion_ = settings_.motionReduced();
    autoHide_ = settings_.hideInFullscreen;

    const SpringPreset preset = settings_.activePreset();
    motion_.retarget(layout_,preset,reducedMotion_);
    if(reducedMotion_) features_.reduce(now());
    for (auto& s : pinScales_) s.setPreset(preset);

    const std::array<int,3> durations{settings_.focusMinutes,settings_.shortBreakMinutes,settings_.longBreakMinutes};
    if (durations != appliedDurations_) {
        pomodoro_.configureDurations(durations[0],durations[1],durations[2]);
        appliedDurations_ = durations;
    }
    if (hwnd_) {
        if (clipboard_.enabled() != settings_.clipboardCapture) {
            setClipboard(settings_.clipboardCapture);
            settings_.clipboardCapture = clipboard_.enabled();
        }
        if (notifications_.packaged() && notifications_.enabled() != settings_.notificationsEnabled) {
            notifications_.enable(settings_.notificationsEnabled);
        }
        position(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTOPRIMARY));
        updateFullscreen();
        updateRegion();
    }
    if (settingsWindow_ && settingsWindow_->isOpen()) {
        settingsWindow_->refreshFromStore();
    }
    refresh();
}
void IslandWindow::openSettings() {
    if (!settingsWindow_) {
        const auto folder = settingsPath_.empty() ? std::wstring{} : settingsPath_.substr(0, settingsPath_.find_last_of(L'\\'));
        ui::SettingsPanel::HostActions actions;
        actions.notificationPackaged = notifications_.packaged();
        actions.settingsFolderPath = folder;
        actions.pinsFilePath = folder.empty() ? L"pins.json" : (folder + L"\\pins.json");
        actions.onEditPins = [this]() { apps_.edit(hwnd_); };
        actions.onOpenSettingsFolder = [folder]() {
            if (!folder.empty()) ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        };
        actions.onOpenGitHub = []() {
            ShellExecuteW(nullptr, L"open", L"https://github.com/SatoruAkaibara/WinIsland", nullptr, nullptr, SW_SHOWNORMAL);
        };
        actions.onRequestClose = [this]() {
            if (settingsWindow_) settingsWindow_->close();
        };
        settingsWindow_ = std::make_unique<SettingsWindow>(settings_, std::move(actions));
    }
    const HMONITOR mon = MonitorFromWindow(menuSource_ ? menuSource_ : hwnd_, MONITOR_DEFAULTTOPRIMARY);
    settingsWindow_->open(instance_, mon);
}
LRESULT IslandWindow::dispatch(UINT message, WPARAM wparam, LPARAM lparam) {
    if (taskbarCreated_ && message == taskbarCreated_) { addTray(); return 0; }
    switch(message) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_NCHITTEST: return HTCLIENT; // The actual window region, not HTNOWHERE, performs external passthrough.
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps{}; BeginPaint(hwnd_,&ps); EndPaint(hwnd_,&ps); return 0; }
    case WM_MOUSEMOVE:
        updateHot(GET_X_LPARAM(lparam)/(dpi_/96.f),GET_Y_LPARAM(lparam)/(dpi_/96.f));
        if(seeking_) {
            seekFraction_=mediaSeekFraction(GET_X_LPARAM(lparam)/(dpi_/96.f));
            frameRequested_=true; return 0;
        }
        {
            int hot=-1;
            if(layout_.view==View::Expanded && tab_==3 && !shelfMode_) {
                const float scale=dpi_/96.f; const float x=GET_X_LPARAM(lparam)/scale,y=GET_Y_LPARAM(lparam)/scale;
                for(const auto& b:buttons_) if(b.action>=600 && b.action<612 && b.bounds.contains(x,y)) { hot=b.action-600; break; }
            }
            pinHover(hot);
        }
        if((wparam&MK_LBUTTON) && dragIndex_>=0 && !outgoingDrag_) {
            const int dx=std::abs(GET_X_LPARAM(lparam)-dragStart_.x),dy=std::abs(GET_Y_LPARAM(lparam)-dragStart_.y);
            if(dx>=GetSystemMetrics(SM_CXDRAG) || dy>=GetSystemMetrics(SM_CYDRAG)) {
                const auto index=static_cast<std::size_t>(dragIndex_); dragIndex_=-1;
                if(index<shelf_.paths().size()) {
                    const auto path=shelf_.paths()[index]; // Copy: COM drag loop may reenter UI code.
                    outgoingDrag_=true; ReleaseCapture(); drops_.dragOut(path); outgoingDrag_=false;
                    hovered_=false; SetTimer(hwnd_,collapseTimer,static_cast<UINT>(settings_.collapseDelayMs),nullptr); refresh();
                }
                return 0;
            }
        }
        if (!hovered_) {
            hovered_ = true;corridor_=false;KillTimer(hwnd_,collapseTimer);
            TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE, hwnd_, 0}; TrackMouseEvent(&tracking);
            if (!state_.expanded) SetTimer(hwnd_,hoverTimer,static_cast<UINT>(settings_.hoverDelayMs)+(visibility_.state()==VisibilityState::Revealing?180:0),nullptr);
            if(state_.notification) refresh();
        }
        return 0;
    case WM_MOUSELEAVE:
        pinHover(-1);
        hotAction_=0; hover_.setTarget(0); lastFrame_=now(); frameRequested_=true;
        hovered_ = false; KillTimer(hwnd_,hoverTimer);
        if(!externalDrag_ && !outgoingDrag_ && !seeking_) SetTimer(hwnd_,collapseTimer,static_cast<UINT>(settings_.collapseDelayMs),nullptr);
        if(state_.notification) refresh();
        return 0;
    case WM_LBUTTONDOWN: {
        dragIndex_=-1;
        const float pointerX=GET_X_LPARAM(lparam)/(dpi_/96.f),pointerY=GET_Y_LPARAM(lparam)/(dpi_/96.f);
        pressedAction_=0;
        for(const auto& b:buttons_) if(b.bounds.contains(pointerX,pointerY)) { pressedAction_=b.action; break; }
        if(pressedAction_ && !controlsReady(pressedAction_)) {pressedAction_=0;return 0;}
        if(pressedAction_ && pressedAction_!=mediaSeek) {
            releaseAction_=pressedAction_; press_.setTarget(.92); lastFrame_=now(); frameRequested_=true; SetCapture(hwnd_);
        }
        if(tab_==0 && layout_.view==View::Expanded) {
            const float scale=dpi_/96.f,x=GET_X_LPARAM(lparam)/scale,y=GET_Y_LPARAM(lparam)/scale;
            for(const auto& b:buttons_) if(b.action==mediaSeek && b.bounds.contains(x,y)) {
                const auto& media=media_.snapshot(); seekBinding_=media.binding; seekTrack_=media.trackRevision;
                seeking_=true; seekFraction_=mediaSeekFraction(x); SetCapture(hwnd_); frameRequested_=true; return 0;
            }
        }
        if(tab_==3 && shelfMode_ && layout_.view==View::Expanded) {
            const float scale=dpi_/96.f; const float x=GET_X_LPARAM(lparam)/scale,y=GET_Y_LPARAM(lparam)/scale;
            for(const auto& b:buttons_) if(b.action>=700 && b.action<708 && b.bounds.contains(x,y)) {
                dragIndex_=b.action-700; dragStart_={GET_X_LPARAM(lparam),GET_Y_LPARAM(lparam)}; SetCapture(hwnd_); break;
            }
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
        if(!outgoingDrag_) dragIndex_=-1;
        pressedAction_=0; press_.setTarget(1); lastFrame_=now(); frameRequested_=true;
        if(seeking_) { seeking_=false; frameRequested_=true; }
        return 0;
    case WM_LBUTTONUP: {
        const int clickedAction=pressedAction_;
        releaseAction_=pressedAction_; pressedAction_=0; press_.setTarget(1); lastFrame_=now(); frameRequested_=true;
        if(seeking_) {
            seeking_=false;
            if(GetCapture()==hwnd_) ReleaseCapture();
            const auto& media=media_.snapshot();
            if(mediaBindingMatches(seekBinding_,seekTrack_,media.binding,media.trackRevision)) media_.command(MediaCommand::Seek,seekFraction_);
            if(!hovered_) SetTimer(hwnd_,collapseTimer,450,nullptr);
            refresh(); return 0;
        }
        if(GetCapture()==hwnd_) ReleaseCapture(); dragIndex_=-1;
        if (layout_.view == View::Expanded || layout_.view==View::Notification) {
            if(!controlsReady(clickedAction)) return 0;
            const float scale = dpi_ / 96.f, x = GET_X_LPARAM(lparam)/scale, y = GET_Y_LPARAM(lparam)/scale;
            // Copy action before invoke(), which can invalidate buttons_ by requesting a later draw.
            int action = 0;
            for (const auto& b : buttons_) if (b.action==clickedAction && b.bounds.contains(x,y)) { action = b.action; break; }
            if(action==mediaSeek) { media_.command(MediaCommand::Seek,mediaSeekFraction(x)); refresh(); }
            else if (action) invoke(action);
        } else {
            const float scale=dpi_/96.f; const auto bubble=bubbleSurface();
            const float x=GET_X_LPARAM(lparam)/scale,y=GET_Y_LPARAM(lparam)/scale;
            if(!hitRounded(surface(),radius(),x,y) && !hitRounded(bubble,bubble.width/2,x,y)) return 0;
            // Only the timer satellite is an explicit feature shortcut; the main pill restores the last panel.
            if(bubble.contains(x,y) && state_.media && state_.timer) changeTab(1);
            manualOpen();
        }
        return 0;
    }
    case WM_RBUTTONUP: case WM_CONTEXTMENU: showMenu(); return 0;
    case WM_MOUSEWHEEL: {
        POINT point{GET_X_LPARAM(lparam),GET_Y_LPARAM(lparam)};ScreenToClient(hwnd_,&point);
        routeWheel(GET_WHEEL_DELTA_WPARAM(wparam),point.x/(dpi_/96.f),point.y/(dpi_/96.f));return 0;
    }
    case sensorMessage:
        if(fullscreenSuppressed_) return 0;
        if(wparam==HoverSensor::Enter) {SetTimer(hwnd_,sensorHoverTimer,120,nullptr);}
        else if(wparam==HoverSensor::Leave) {sensorHovered_=false;KillTimer(hwnd_,sensorHoverTimer);syncVisibility();}
        else if(wparam==HoverSensor::Click) manualOpen();
        else if(wparam==HoverSensor::Wheel) routeWheel(static_cast<int>(lparam),0,0);
        return 0;
    case WM_CLIPBOARDUPDATE:
        retryCount_ = 0; handleClipboard();
        return 0;
    case WM_POWERBROADCAST:
        if(wparam==PBT_APMPOWERSTATUSCHANGE || wparam==PBT_APMRESUMEAUTOMATIC) readPowerStatus();
        return TRUE;
    case WM_TIMER:
        switch(wparam) {
        case qaTimer: qaTick();break;
        case sensorHoverTimer:
            KillTimer(hwnd_,sensorHoverTimer);sensorHovered_=true;corridor_=true;
            if(visibility_.hidden() || visibility_.state()==VisibilityState::Hiding) {visibility_.reveal(now(),reducedMotion_);state_.expanded=false;}
            refresh();
            SetTimer(hwnd_,revealExpandTimer,(reducedMotion_?0:180)+static_cast<UINT>(settings_.hoverDelayMs),nullptr);break;
        case revealExpandTimer:
            KillTimer(hwnd_,revealExpandTimer);
            if(sensorHovered_ || hovered_) {state_.expanded=true;refresh();}break;
        case sourceFadeTimer: KillTimer(hwnd_,sourceFadeTimer);renderer_.clearOutgoingAlbum();outgoingTitle_.clear();outgoingArtist_.clear();frameRequested_=true;break;
        case visibilityTimer: KillTimer(hwnd_,visibilityTimer);syncVisibility();break;
        case statusTimer:
            KillTimer(hwnd_,statusTimer);
            if(!systemStatus_.expire(now()) && systemStatus_.active()) SetTimer(hwnd_,statusTimer,20,nullptr);
            refresh(); break;
        case audioTimer: {
            const bool wasMoving=waveform_.moving();
            waveform_.sample(audio_.sample(now()));
            if(waveform_.moving()) { if(!wasMoving) lastFrame_=now(); frameRequested_=true; }
            break;
        }
        case trackPulseTimer: KillTimer(hwnd_,trackPulseTimer); trackPulse_.setTarget(1); lastFrame_=now(); frameRequested_=true; break;
        case timerPulseTimer: KillTimer(hwnd_,timerPulseTimer); timerPulse_.setTarget(1); lastFrame_=now(); frameRequested_=true; break;
        case notificationTimer:
            KillTimer(hwnd_,notificationTimer); notifications_.checkAccess(); notifications_.queue().step(now()); refresh(); break;
        case mediaClockTimer: frameRequested_=true; break; // Extrapolate the last timeline; never poll the player.
        case hoverTimer: KillTimer(hwnd_,hoverTimer); if (hovered_) { state_.expanded = true; refresh(); } break;
        case collapseTimer: KillTimer(hwnd_,collapseTimer); if (!hovered_ && !externalDrag_ && !outgoingDrag_ && !seeking_) { state_.expanded = false; refresh(); } break;
        case pulseTimer: KillTimer(hwnd_,pulseTimer); state_.clipboardPulse = false; refresh(); break;
        case clockTimer: {
            static int lastSecond = -1;
            if (pomodoro_.tick(now())) {
                syncTimer(); if (settings_.completionSound) MessageBeep(MB_OK);
                if(!reducedMotion_) { timerPulse_.setTarget(1.3); lastFrame_=now(); SetTimer(hwnd_,timerPulseTimer,180,nullptr); }
                state_.expanded = true; refresh();
            }
            const int remaining = static_cast<int>(std::ceil(pomodoro_.remaining(now())));
            if (remaining != lastSecond) {
                lastSecond = remaining;
                if(pomodoro_.running() && !reducedMotion_ && (remaining%60==0 || remaining<=10)) {
                    timerPulse_.setTarget(1.35); lastFrame_=now(); SetTimer(hwnd_,timerPulseTimer,150,nullptr);
                }
                refresh();
            }
            break;
        }
        case retryTimer: ++retryCount_; handleClipboard(); break;
        default: break;
        }
        return 0;
    case trayMessage:
        if (LOWORD(lparam) == WM_CONTEXTMENU || LOWORD(lparam) == WM_RBUTTONUP) showMenu();
        else if (LOWORD(lparam) == NIN_SELECT || LOWORD(lparam) == NIN_KEYSELECT) invoke(menuExpand);
        return 0;
    case foregroundMessage: updateFullscreen(); return 0;
    case audioDeviceMessage: audio_.deviceChanged(); readMuteStatus(); return 0;
    case muteMessage: readMuteStatus(); return 0;
    case mediaMessage:
        media_.process();
        if(seeking_ && (seekBinding_!=media_.snapshot().binding || seekTrack_!=media_.snapshot().trackRevision)) {
            seeking_=false; if(GetCapture()==hwnd_) ReleaseCapture();
        }
        refresh(); return 0;
    case notificationMessage:
        notifications_.process(now());
        settings_.notificationsEnabled = notifications_.enabled() || notifications_.requesting();
        if(settingsWindow_) settingsWindow_->refreshFromStore();
        if(!notifications_.enabled() && !notifications_.requesting() && !notifications_.status().empty() && notificationStatusShown_!=notifications_.status()) {
            notificationStatusShown_=notifications_.status();
            MessageBoxW(hwnd_,notificationStatusShown_.c_str(),L"WinIsland",MB_OK|MB_ICONINFORMATION);
        }
        refresh(); return 0;
    case WM_DISPLAYCHANGE: position(MonitorFromWindow(hwnd_,MONITOR_DEFAULTTOPRIMARY)); updateFullscreen(); refresh(); return 0;
    case WM_DPICHANGED: {
        dpi_ = HIWORD(wparam); const auto* rectangle = reinterpret_cast<const RECT*>(lparam);
        SetWindowPos(hwnd_,nullptr,rectangle->left,rectangle->top,rectangle->right-rectangle->left,
            rectangle->bottom-rectangle->top,SWP_NOZORDER|SWP_NOACTIVATE);
        renderer_.initialize(hwnd_,dpi_);position(MonitorFromWindow(hwnd_,MONITOR_DEFAULTTOPRIMARY));updateRegion();refresh();return 0;
    }
    case WM_SETTINGCHANGE: {
        if (wparam == SPI_SETCLIENTAREAANIMATION) {
            applySettings();
        }
        return 0;
    }
    case WM_CLOSE: DestroyWindow(hwnd_); return 0;
    case WM_DESTROY: sensorDrops_.shutdown();sensor_.close();audio_.shutdown(); notifications_.shutdown(); media_.shutdown(); drops_.shutdown(); closed_ = true; PostQuitMessage(0); return 0;
    default: return DefWindowProcW(hwnd_,message,wparam,lparam);
    }
}
}
