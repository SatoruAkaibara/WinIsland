#pragma once
#include <windows.h>
#include <shellapi.h>
#include <memory>
#include <vector>
#include <string>
#include "core/Spring.hpp"
#include "core/StateArbiter.hpp"
#include "modules/Pomodoro.hpp"
#include "ui/SettingsStore.hpp"
#include "ui/Theme.hpp"
#include "RenderEngine.hpp"
#include "SettingsWindow.hpp"
#include "ClipboardService.hpp"
#include "QuickAppsService.hpp"
#include "FileDropService.hpp"
#include "MediaService.hpp"
#include "NotificationService.hpp"
#include "AudioPeakService.hpp"
#include "ui/LiveActivity.hpp"
#include "ui/ActivityPresentation.hpp"
#include "ui/IslandMotion.hpp"
#include "ui/Navigation.hpp"
#include "ui/Visibility.hpp"
#include "platform/HoverSensor.hpp"

namespace island {
class IslandWindow {
public:
    explicit IslandWindow(HINSTANCE instance,bool inspect=false);
    ~IslandWindow();
    int run();
    int verifyUI(const wchar_t* folder);
private:
    struct Button { Rect bounds; std::wstring label; int action; bool active; };
    HWND hwnd_ = nullptr;
    HINSTANCE instance_ = nullptr;
    HWND menuSource_ = nullptr;
    HWINEVENTHOOK foregroundHook_ = nullptr, locationHook_ = nullptr;
    NOTIFYICONDATAW tray_{};
    UINT taskbarCreated_ = 0, dpi_ = 96;
    RenderEngine renderer_;
    ClipboardService clipboard_;
    QuickAppsService apps_;
    FileDropService drops_,sensorDrops_;
    HoverSensor sensor_;
    IdleVisibility visibility_;
    FeatureTransitions features_;
    WheelAccumulator wheelInput_;
    bool fullscreenSuppressed_=false,sensorHovered_=false,corridor_=false,menuOpen_=false,shownBefore_=false;
    RECT selectedMonitor_{};
    double sourceChangedAt_=-100;
    std::uint64_t visualBinding_=0;
    std::wstring qaFolder_,captureFrame_;
    int qaStep_=0,qaResult_=1;
    std::uint64_t renderedFrames_=0,hiddenFrameCount_=0;
    void qaTick();
    std::wstring outgoingTitle_,outgoingArtist_,visualTitle_,visualArtist_;
    FileShelf shelf_;
    MediaService media_;
    AudioPeakService audio_;
    LiveWaveform waveform_;
    SystemStatus systemStatus_;
    NotificationService notifications_;
    NotificationMotion noticeMotion_;
    Spring timerRemaining_{1000,smooth};
    std::wstring notificationStatusShown_;
    Pomodoro pomodoro_;
    IslandMotion motion_;
    Spring artPresence_{1}, wavePresence_{0,snappy}, press_{1}, hover_{0}, trackPulse_{1}, timerPulse_{1};
    int hotAction_=0, pressedAction_=0, releaseAction_=0;
    double transitionAt_=0, tabAt_=0, trackAt_=0;
    bool audioActive_=false, marqueeActive_=false;
    std::uint64_t shownBinding_=0, shownTrack_=0;
    bool shownPlaying_=false;
    std::vector<Spring> pinScales_=std::vector<Spring>(12,Spring(1));
    int hotPin_=-1;
    ActivityState state_;
    Layout layout_ = resolve(state_);
    std::vector<Button> buttons_;
    int theme_ = 0, tab_ = 0, page_ = 0, retryCount_ = 0;
    int appsPage_ = 0, shelfPage_ = 0, dragIndex_ = -1;
    POINT dragStart_{};
    bool shelfMode_ = false, externalDrag_ = false, outgoingDrag_ = false;
    bool frameRequested_ = true, closed_ = false, hovered_ = false, hidden_ = false;
    bool autoHide_ = true, reducedMotion_ = false;
    bool inspect_=false;
    bool mediaClockActive_=false;
    bool seeking_=false;
    double seekFraction_=0;
    std::uint64_t seekBinding_=0,seekTrack_=0;
    double lastFrame_ = 0;
    std::array<int,10> regionPixels_{-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
    std::wstring settingsPath_;
    SettingsStore settings_;
    std::array<int,3> appliedDurations_{};
    std::unique_ptr<SettingsWindow> settingsWindow_;
    static LRESULT CALLBACK windowProc(HWND, UINT, WPARAM, LPARAM);
    static void CALLBACK eventProc(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD);
    LRESULT dispatch(UINT, WPARAM, LPARAM);
    void refresh();
    void draw();
    void drawExpanded();
    void drawPanel(int panel);
    void syncVisibility();
    void manualOpen();
    void routeWheel(int delta,float x,float y);
    void sourceText(bool artist,Rect bounds,unsigned color,int size);
    void drawCompact();
    void drawWave(Rect bounds,unsigned color,bool compactMeter=false);
    void syncAudio();
    void readPowerStatus();
    void readMuteStatus();
    void statusPulse();
    void glyphButton(Rect bounds,int kind,int action,unsigned fill=0,bool enabled=true,std::wstring label=L"");
    void updateHot(float x,float y);
    void invalidateControls();
    bool controlsReady(int action=0);
    void changeTab(int tab);
    void drawApps();
    void drawMedia();
    void drawArtwork(float opacity);
    void syncMediaClock();
    void syncNotifications();
    void drawNotification(const NotificationNotice& notice,bool interactive);
    bool acceptFiles(const std::vector<std::u16string>& paths);
    void dragHover(bool entered);
    void pinHover(int index);
    void button(Rect r, std::wstring label, int action, bool active = false,bool enabled=true);
    void invoke(int action);
    void updateRegion();
    void position(HMONITOR monitor);
    void updateFullscreen();
    void addTray();
    void showMenu();
    void setClipboard(bool enabled);
    void handleClipboard();
    void syncTimer();
    void loadSettings();
    void saveSettings();
    void applySettings();
    void openSettings();
    Rect surface() const;
    Rect bubbleSurface() const;
    float radius() const;
    static double now();
};
}
