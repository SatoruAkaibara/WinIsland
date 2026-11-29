#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include <string>
#include "modules/Pomodoro.hpp"
#include "ui/SettingsPanel.hpp"
#include "ui/SettingsStore.hpp"
#include "ui/FontLoader.hpp"

namespace {

std::wstring tempIniPath() {
    wchar_t dir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, dir);
    return std::wstring(dir) + L"winisland_settings_test.ini";
}

void testSettingsStoreRoundTrip() {
    const std::wstring path = tempIniPath();
    DeleteFileW(path.c_str());

    island::SettingsStore s;
    assert(s.themeIndex == 0);
    assert(s.hideWhenIdle);
    assert(s.springPreset == 1);
    assert(s.activePreset().stiffness == island::standard.stiffness);

    int callbackCount = 0;
    s.subscribe([&]() { ++callbackCount; });

    s.themeIndex = 3; // Nord
    s.surfaceOpacity = 0.82f;
    s.cornerRadiusMax = 20;
    s.reducedMotion = true;
    s.hideInFullscreen = false;
    s.hideWhenIdle = false;
    s.hoverDelayMs = 450;
    s.collapseDelayMs = 700;
    s.clipboardPulseMs = 1800;
    s.topOffsetDips = 16;
    s.springPreset = -1;
    s.customStiffness = 410.0f;
    s.customDamping = 30.0f;
    s.albumArtTint = false;
    s.albumTintIntensity = 0.25f;
    s.clipboardCapture = true;
    s.notificationsEnabled = true;
    s.focusMinutes = 40;
    s.shortBreakMinutes = 8;
    s.longBreakMinutes = 20;
    s.completionSound = false;
    s.pinHoverScale = 1.24f;
    s.lastSettingsCategory = 4;
    s.notifyChanged();
    assert(callbackCount == 1);
    assert(s.activePreset().stiffness == 410.0);
    assert(s.activePreset().damping == 30.0);
    assert(std::wstring(s.activeTheme().name) == L"Nord");

    s.saveToIni(path);
    // Old builds persisted capture flags; a restart must still require opt-in.
    WritePrivateProfileStringW(L"Clipboard",L"Capture",L"1",path.c_str());
    WritePrivateProfileStringW(L"Notifications",L"Enabled",L"1",path.c_str());

    island::SettingsStore loaded;
    loaded.loadFromIni(path);
    assert(loaded.themeIndex == 3);
    assert(std::abs(loaded.surfaceOpacity - 0.82f) < 0.02f);
    assert(loaded.cornerRadiusMax == 20);
    assert(loaded.reducedMotion == true);
    assert(loaded.hideInFullscreen == false);
    assert(!loaded.hideWhenIdle);
    assert(loaded.hoverDelayMs == 450);
    assert(loaded.collapseDelayMs == 700);
    assert(loaded.clipboardPulseMs == 1800);
    assert(loaded.topOffsetDips == 16);
    assert(loaded.springPreset == -1);
    assert(loaded.customStiffness == 410.0f);
    assert(loaded.customDamping == 30.0f);
    assert(loaded.albumArtTint == false);
    assert(std::abs(loaded.albumTintIntensity - 0.25f) < 0.02f);
    assert(loaded.clipboardCapture == false);
    assert(loaded.notificationsEnabled == false);
    assert(loaded.focusMinutes == 40);
    assert(loaded.shortBreakMinutes == 8);
    assert(loaded.longBreakMinutes == 20);
    assert(loaded.completionSound == false);
    assert(std::abs(loaded.pinHoverScale - 1.24f) < 0.02f);
    assert(loaded.lastSettingsCategory == 4);

    bool resetNotified = false;
    loaded.subscribe([&]() { resetNotified = true; });
    loaded.resetDefaults(false); // Tests must not change the user's login startup entry.
    assert(resetNotified);
    assert(loaded.themeIndex == 0);
    assert(loaded.focusMinutes == 25);
    assert(loaded.lastSettingsCategory == 4);

    DeleteFileW(path.c_str());
}

void testPomodoroDurations() {
    island::Pomodoro p;
    p.configureDurations(45, 7, 20);
    assert(p.durationMinutes() == 45);
    p.skip();
    assert(p.phase() == island::Phase::ShortBreak);
    assert(p.durationMinutes() == 7);
    p.skip();
    assert(p.phase() == island::Phase::Focus);
    assert(p.durationMinutes() == 45);
}

void testSettingsPanelInteraction() {
    island::SettingsStore store;
    bool closed = false;
    island::ui::SettingsPanel::HostActions actions;
    actions.notificationPackaged = true;
    actions.onRequestClose = [&]() { closed = true; };

    island::ui::SettingsPanel panel(store, actions);
    panel.setSize(island::ui::SettingsPanel::kPanelWidth, island::ui::SettingsPanel::kPanelHeight);

    // Select Appearance (index 1)
    panel.selectCategory(1);
    assert(store.lastSettingsCategory == 1);

    // Ctrl+F focuses search, typing filters results, Esc clears search, second Esc closes
    assert(panel.onKeyDown('F', true, false));
    assert(panel.onChar(L'p'));
    panel.refreshValues();
    panel.advance(0.016);
    assert(panel.onChar(L'o'));
    assert(panel.onChar(L'm'));
    assert(panel.onKeyDown(VK_ESCAPE, false, false)); // clears search
    assert(!closed);
    assert(panel.onKeyDown(VK_ESCAPE, false, false)); // requests close
    assert(closed);

    // Advance springs to settled
    for (int i = 0; i < 120; ++i) panel.advance(0.016);
    assert(panel.settled());
}

void testSettingsFocusAndCapture() {
    island::SettingsStore store;
    island::ui::SettingsPanel panel(store,{});
    store.subscribe([&]() { panel.refreshValues(); });
    panel.selectCategory(5); // Clipboard: a session-only toggle, no registry writes.
    panel.onMouseDown(620,135);
    panel.cancelInteraction(); // Simulate lost OS capture before mouse-up.
    panel.onMouseMove(620,135);
    panel.onMouseUp(620,135);
    assert(!store.clipboardCapture);

    assert(panel.onKeyDown(VK_TAB,false,false)); // Search
    assert(panel.onKeyDown(VK_TAB,false,false)); // Clipboard toggle
    assert(panel.onKeyDown(VK_SPACE,false,false));
    assert(store.clipboardCapture);
    panel.advance(.016); // Store refresh must preserve the focused control.
    assert(panel.onKeyDown(VK_SPACE,false,false));
    assert(!store.clipboardCapture);

    store.systemReducedMotion = true;
    assert(store.motionReduced());
    store.systemReducedMotion = false;
    store.reducedMotion = true;
    assert(store.motionReduced());
}

} // namespace

int main() {
    {
        Microsoft::WRL::ComPtr<IDWriteFactory> factory;
        assert(SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(factory.GetAddressOf()))));
        const auto fonts=island::ui::resolveAppleFonts(factory.Get());
        assert(island::ui::fontFamilyExists(fonts.displayCollection.Get(),fonts.display.c_str()));
        assert(island::ui::fontFamilyExists(fonts.textCollection.Get(),fonts.text.c_str()));
        Microsoft::WRL::ComPtr<IDWriteTextFormat> format;
        assert(SUCCEEDED(factory->CreateTextFormat(fonts.text.c_str(),fonts.textCollection.Get(),DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,13,L"en-US",&format)));
        Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
        assert(SUCCEEDED(factory->CreateTextLayout(L"00:59",5,format.Get(),100,30,&layout)));
        island::ui::applyTabularFigures(factory.Get(),layout.Get(),5);
        Microsoft::WRL::ComPtr<IDWriteTypography> typography; DWRITE_TEXT_RANGE range{};
        assert(SUCCEEDED(layout->GetTypography(0,&typography,&range)) && typography);
        DWRITE_FONT_FEATURE feature{}; assert(SUCCEEDED(typography->GetFontFeature(0,&feature)) && feature.nameTag==DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES);
        // Exercise an actual custom collection using a Windows-owned font, without copying/installing it.
        wchar_t windows[MAX_PATH]{}; assert(GetWindowsDirectoryW(windows,MAX_PATH));
        const std::wstring file=std::wstring(windows)+L"\\Fonts\\segoeui.ttf";
        if(GetFileAttributesW(file.c_str())!=INVALID_FILE_ATTRIBUTES) {
            Microsoft::WRL::ComPtr<island::ui::font_detail::Loader> loader;
            loader.Attach(new island::ui::font_detail::Loader({file}));
            assert(SUCCEEDED(factory->RegisterFontCollectionLoader(loader.Get())));
            Microsoft::WRL::ComPtr<IDWriteFontCollection> collection; const unsigned key=1;
            assert(SUCCEEDED(factory->CreateCustomFontCollection(loader.Get(),&key,sizeof(key),&collection)));
            assert(island::ui::fontFamilyExists(collection.Get(),L"Segoe UI"));
            collection.Reset(); assert(SUCCEEDED(factory->UnregisterFontCollectionLoader(loader.Get())));
        }
    }
    testSettingsStoreRoundTrip();
    testPomodoroDurations();
    testSettingsPanelInteraction();
    testSettingsFocusAndCapture();
    std::printf("PASS: SettingsStore, Pomodoro durations, and SettingsPanel interaction checks.\n");
    return 0;
}
