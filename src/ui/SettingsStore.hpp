#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>
#include "core/Spring.hpp"
#include "ui/Theme.hpp"

namespace island {

/// Centralized, observable settings store persisted to WinIsland's INI file.
struct SettingsStore {
    // ---- General ----
    bool hideInFullscreen = true;
    bool hideWhenIdle = true;
    bool startWithWindows = false;
    int hoverDelayMs = 300;
    int collapseDelayMs = 450;
    int clipboardPulseMs = 1400;
    int topOffsetDips = 8;

    // ---- Appearance ----
    int themeIndex = 0;
    float surfaceOpacity = 1.0f;
    int cornerRadiusMax = 25;

    // ---- Animation ----
    bool reducedMotion = false;
    bool systemReducedMotion = false; // Effective OS preference; never persisted.
    bool motionReduced() const { return reducedMotion || systemReducedMotion; }
    int springPreset = 1; // 0=Smooth, 1=Standard, 2=Bouncy, 3=Snappy, -1=Custom
    float customStiffness = 320.0f;
    float customDamping = 25.0f;

    // ---- Notifications ----
    bool notificationsEnabled = false;

    // ---- Media ----
    bool albumArtTint = true;
    float albumTintIntensity = 0.14f;

    // ---- Clipboard ----
    bool clipboardCapture = false;

    // ---- Pomodoro ----
    int focusMinutes = 25;
    int shortBreakMinutes = 5;
    int longBreakMinutes = 15;
    bool completionSound = true;

    // ---- Apps & Shelf ----
    float pinHoverScale = 1.16f;

    // ---- UI State ----
    int lastSettingsCategory = 0;

    SpringPreset activePreset() const {
        switch (springPreset) {
        case 0: return smooth;
        case 1: return standard;
        case 2: return bouncy;
        case 3: return snappy;
        default:
            return {
                std::clamp(static_cast<double>(customStiffness), 100.0, 600.0),
                std::clamp(static_cast<double>(customDamping), 10.0, 50.0)
            };
        }
    }

    const Theme& activeTheme() const {
        const int idx = std::clamp(themeIndex, 0, static_cast<int>(themes.size()) - 1);
        return themes[static_cast<std::size_t>(idx)];
    }

    void resetDefaults(bool updateStartup = true) {
        const int savedCat = lastSettingsCategory;
        auto listeners = std::move(listeners_);
        *this = SettingsStore{};
        listeners_ = std::move(listeners);
        lastSettingsCategory = savedCat;
        if (updateStartup) applyStartupRegistry(false);
        notifyChanged();
    }

    void loadFromIni(const std::wstring& path) {
        const wchar_t* p = path.c_str();
        themeIndex = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Appearance", L"Theme", 0, p)), 0, static_cast<int>(themes.size()) - 1);
        surfaceOpacity = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Appearance", L"SurfaceOpacity", 100, p)), 60, 100) / 100.0f;
        cornerRadiusMax = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Appearance", L"CornerRadiusMax", 25, p)), 10, 30);

        reducedMotion = GetPrivateProfileIntW(L"Appearance", L"ReducedMotion", 0, p) != 0;
        hideInFullscreen = GetPrivateProfileIntW(L"Behavior", L"HideFullscreen", 1, p) != 0;
        hideWhenIdle = GetPrivateProfileIntW(L"Behavior", L"HideWhenIdle", 1, p) != 0;
        startWithWindows = readStartupRegistry();
        hoverDelayMs = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Behavior", L"HoverDelayMs", 300, p)), 100, 1000);
        collapseDelayMs = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Behavior", L"CollapseDelayMs", 450, p)), 150, 2000);
        clipboardPulseMs = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Behavior", L"ClipboardPulseMs", 1400, p)), 500, 3000);
        topOffsetDips = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Behavior", L"TopOffsetDips", 8, p)), 0, 32);

        springPreset = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Animation", L"SpringPreset", 1, p)), -1, 3);
        customStiffness = static_cast<float>(std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Animation", L"CustomStiffness", 320, p)), 100, 600));
        customDamping = static_cast<float>(std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Animation", L"CustomDamping", 25, p)), 10, 50));

        // Capture is session-only opt-in. Ignore values written by older builds.
        notificationsEnabled = false;

        albumArtTint = GetPrivateProfileIntW(L"Media", L"AlbumTint", 1, p) != 0;
        albumTintIntensity = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Media", L"TintIntensity", 14, p)), 0, 35) / 100.0f;

        clipboardCapture = false;

        focusMinutes = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Pomodoro", L"FocusMinutes", 25, p)), 1, 90);
        shortBreakMinutes = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Pomodoro", L"ShortBreakMinutes", 5, p)), 1, 30);
        longBreakMinutes = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Pomodoro", L"LongBreakMinutes", 15, p)), 5, 60);
        completionSound = GetPrivateProfileIntW(L"Pomodoro", L"CompletionSound", 1, p) != 0;

        pinHoverScale = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Pins", L"HoverScale", 116, p)), 100, 135) / 100.0f;
        lastSettingsCategory = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"UI", L"LastCategory", 0, p)), 0, 8);
    }

    void saveToIni(const std::wstring& path) const {
        if (path.empty()) return;
        const wchar_t* p = path.c_str();
        auto writeInt = [&](const wchar_t* sec, const wchar_t* key, int val) {
            WritePrivateProfileStringW(sec, key, std::to_wstring(val).c_str(), p);
        };
        writeInt(L"Appearance", L"Theme", themeIndex);
        writeInt(L"Appearance", L"SurfaceOpacity", static_cast<int>(std::lround(surfaceOpacity * 100.0f)));
        writeInt(L"Appearance", L"CornerRadiusMax", cornerRadiusMax);
        writeInt(L"Appearance", L"ReducedMotion", reducedMotion ? 1 : 0);

        writeInt(L"Behavior", L"HideFullscreen", hideInFullscreen ? 1 : 0);
        writeInt(L"Behavior", L"HideWhenIdle", hideWhenIdle ? 1 : 0);
        writeInt(L"Behavior", L"HoverDelayMs", hoverDelayMs);
        writeInt(L"Behavior", L"CollapseDelayMs", collapseDelayMs);
        writeInt(L"Behavior", L"ClipboardPulseMs", clipboardPulseMs);
        writeInt(L"Behavior", L"TopOffsetDips", topOffsetDips);

        writeInt(L"Animation", L"SpringPreset", springPreset);
        writeInt(L"Animation", L"CustomStiffness", static_cast<int>(std::lround(customStiffness)));
        writeInt(L"Animation", L"CustomDamping", static_cast<int>(std::lround(customDamping)));

        WritePrivateProfileStringW(L"Notifications", L"Enabled", nullptr, p);

        writeInt(L"Media", L"AlbumTint", albumArtTint ? 1 : 0);
        writeInt(L"Media", L"TintIntensity", static_cast<int>(std::lround(albumTintIntensity * 100.0f)));

        WritePrivateProfileStringW(L"Clipboard", L"Capture", nullptr, p);

        writeInt(L"Pomodoro", L"FocusMinutes", focusMinutes);
        writeInt(L"Pomodoro", L"ShortBreakMinutes", shortBreakMinutes);
        writeInt(L"Pomodoro", L"LongBreakMinutes", longBreakMinutes);
        writeInt(L"Pomodoro", L"CompletionSound", completionSound ? 1 : 0);

        writeInt(L"Pins", L"HoverScale", static_cast<int>(std::lround(pinHoverScale * 100.0f)));
        writeInt(L"UI", L"LastCategory", lastSettingsCategory);
    }

    static bool readStartupRegistry() {
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &key) != ERROR_SUCCESS)
            return false;
        const LONG res = RegQueryValueExW(key, L"WinIsland", nullptr, nullptr, nullptr, nullptr);
        RegCloseKey(key);
        return res == ERROR_SUCCESS;
    }

    static bool applyStartupRegistry(bool enable) {
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS)
            return false;
        bool ok = false;
        if (enable) {
            wchar_t exePath[MAX_PATH]{};
            const DWORD len = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
            if (len > 0 && len < MAX_PATH) {
                const std::wstring quoted = std::wstring(L"\"") + exePath + L"\"";
                ok = RegSetValueExW(key, L"WinIsland", 0, REG_SZ,
                    reinterpret_cast<const BYTE*>(quoted.c_str()),
                    static_cast<DWORD>((quoted.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
            }
        } else {
            const LONG res = RegDeleteValueW(key, L"WinIsland");
            ok = (res == ERROR_SUCCESS || res == ERROR_FILE_NOT_FOUND);
        }
        RegCloseKey(key);
        return ok;
    }

    using ChangeCallback = std::function<void()>;
    void subscribe(ChangeCallback cb) { listeners_.push_back(std::move(cb)); }
    void notifyChanged() {
        for (auto& cb : listeners_) {
            if (cb) cb();
        }
    }

private:
    std::vector<ChangeCallback> listeners_;
};

} // namespace island
