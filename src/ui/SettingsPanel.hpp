#pragma once
#include <algorithm>
#include <cmath>
#include <cwctype>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "core/Spring.hpp"
#include "core/StateArbiter.hpp"
#include "ui/SettingsStore.hpp"
#include "ui/Theme.hpp"
#include "ui/controls/Button.hpp"
#include "ui/controls/Control.hpp"
#include "ui/controls/SearchField.hpp"
#include "ui/controls/SegmentedControl.hpp"
#include "ui/controls/Slider.hpp"
#include "ui/controls/Stepper.hpp"
#include "ui/controls/ThemePicker.hpp"
#include "ui/controls/Toggle.hpp"

namespace island::ui {

/// macOS System Settings-style split-view panel rendered in Direct2D.
class SettingsPanel {
public:
    struct HostActions {
        bool notificationPackaged = false;
        std::wstring settingsFolderPath;
        std::wstring pinsFilePath;
        std::function<void()> onEditPins;
        std::function<void()> onOpenSettingsFolder;
        std::function<void()> onOpenGitHub;
        std::function<void()> onRequestClose;
    };

    static constexpr float kSidebarWidth = 196.0f;
    static constexpr float kTitleBarHeight = 40.0f;
    static constexpr float kPanelWidth = 680.0f;
    static constexpr float kPanelHeight = 520.0f;

    SettingsPanel(SettingsStore& store, HostActions actions)
        : store_(store),
          actions_(std::move(actions)),
          searchField_([this](const std::wstring&) { rebuildContent(); }),
          sidebarIndicatorY_(0.0, snappy),
          scrollY_(0.0, snappy),
          scrollbarAlpha_(0.0, smooth) {
        categories_ = {
            {L"\uE713", L"General"},
            {L"\uE790", L"Appearance"},
            {L"\uE945", L"Animation"},
            {L"\uEA8F", L"Notifications"},
            {L"\uE8D6", L"Media"},
            {L"\uE77F", L"Clipboard"},
            {L"\uE916", L"Pomodoro"},
            {L"\uE8A9", L"Apps & Shelf"},
            {L"\uE946", L"About"},
        };
        selectedCategory_ = std::clamp(store_.lastSettingsCategory, 0, static_cast<int>(categories_.size()) - 1);
        sidebarIndicatorY_ = Spring(static_cast<double>(selectedCategory_), snappy);
        rebuildContent();
    }

    void setSize(float width, float height) {
        width_ = width;
        height_ = height;
        layout();
    }

    void selectCategory(int index) {
        index = std::clamp(index, 0, static_cast<int>(categories_.size()) - 1);
        if (selectedCategory_ == index && searchField_.query().empty()) return;
        selectedCategory_ = index;
        store_.lastSettingsCategory = index;
        sidebarIndicatorY_.setTarget(static_cast<double>(index));
        if (!searchField_.query().empty()) searchField_.clear();
        scrollY_ = Spring(0.0, snappy);
        focusedControl_ = nullptr;
        rebuildContent();
    }

    void refreshValues() {
        // Store notifications can arrive inside a control's callback.
        // Rebuild after that callback returns and its mouse capture is released.
        refreshPending_ = true;
    }

    void paint(const ControlContext& ctx) {
        const auto& t = ctx.theme;
        const bool light = isLightTheme(t);

        // Window background
        fillRounded(ctx, {0.0f, 0.0f, width_, height_}, 12.0f, t.surface, 0.98f);

        // Sidebar background (translucent raised tint)
        ctx.dc->PushAxisAlignedClip(D2D1::RectF(0.0f, 0.0f, kSidebarWidth, height_), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        fillRounded(ctx, {0.0f, 0.0f, kSidebarWidth + 16.0f, height_}, 12.0f, t.raised, light ? 0.68f : 0.72f);
        ctx.dc->PopAxisAlignedClip();

        // Sidebar divider
        setBrush(ctx, t.border, 0.85f);
        ctx.dc->DrawLine(D2D1::Point2F(kSidebarWidth, 0.0f), D2D1::Point2F(kSidebarWidth, height_), ctx.brush, 1.0f);

        // macOS-style titlebar label & close button
        drawText(ctx, L"WinIsland Settings", {kSidebarWidth + 24.0f, 8.0f, width_ - kSidebarWidth - 72.0f, 28.0f},
            ctx.smallFont, t.muted, 0.9f);
        paintCloseButton(ctx);

        // Sidebar title + SearchField
        drawText(ctx, L"Settings", {16.0f, 10.0f, kSidebarWidth - 32.0f, 26.0f}, ctx.bodyFont, t.text, 0.95f);
        searchField_.paint(ctx);

        // Sidebar items
        const bool searching = !searchField_.query().empty();
        if (!searching) {
            const float indY = sidebarStartY() + static_cast<float>(sidebarIndicatorY_.position()) * kSidebarRowH;
            const Rect indRect{10.0f, indY + 2.0f, kSidebarWidth - 20.0f, kSidebarRowH - 4.0f};
            const std::uint32_t selBg = light ? 0xFFFFFF : t.accent;
            fillRounded(ctx, indRect, 7.0f, selBg, light ? 0.92f : 0.16f);
            if (light) drawRounded(ctx, indRect, 7.0f, t.border, 1.0f, 0.5f);
        }

        for (int i = 0; i < static_cast<int>(categories_.size()); ++i) {
            const Rect row{10.0f, sidebarStartY() + i * kSidebarRowH, kSidebarWidth - 20.0f, kSidebarRowH};
            const bool isSel = (!searching && i == selectedCategory_);
            if (!isSel && hotSidebar_ == i) {
                fillRounded(ctx, {row.x, row.y + 2.0f, row.width, row.height - 4.0f}, 7.0f, t.text, 0.06f);
            }
            const std::uint32_t iconColor = isSel ? (light ? t.text : t.accent) : t.muted;
            const std::uint32_t textColor = isSel ? t.text : t.muted;
            drawText(ctx, categories_[static_cast<std::size_t>(i)].icon, {row.x + 8.0f, row.y, 22.0f, row.height},
                ctx.iconFont ? ctx.iconFont : ctx.smallFont, iconColor, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
            drawText(ctx, categories_[static_cast<std::size_t>(i)].label, {row.x + 34.0f, row.y, row.width - 40.0f, row.height},
                ctx.bodyFont, textColor, 1.0f);
        }

        // Content pane (clipped + scrolled)
        const Rect pane = contentPaneRect();
        ctx.dc->PushAxisAlignedClip(D2D1::RectF(pane.x, pane.y, pane.x + pane.width, pane.y + pane.height),
            D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

        const float scroll = static_cast<float>(scrollY_.position());
        D2D1_MATRIX_3X2_F prevTransform{};
        ctx.dc->GetTransform(&prevTransform);
        ctx.dc->SetTransform(D2D1::Matrix3x2F::Translation(0.0f, -scroll) * prevTransform);

        const std::wstring headerTitle = searching
            ? (L"Results for \u201C" + searchField_.query() + L"\u201D")
            : categories_[static_cast<std::size_t>(selectedCategory_)].label;
        drawText(ctx, headerTitle, {pane.x + kContentPadX, pane.y + 6.0f, pane.width - kContentPadX * 2.0f, 32.0f},
            ctx.titleFont, t.text, 1.0f);

        if (groups_.empty()) {
            drawText(ctx, L"No matching settings found.",
                {pane.x + kContentPadX, pane.y + 64.0f, pane.width - kContentPadX * 2.0f, 28.0f},
                ctx.bodyFont, t.muted, 0.9f);
        } else {
            for (const auto& group : groups_) {
                if (!group.title.empty()) {
                    drawText(ctx, group.title,
                        {group.cardRect.x + 4.0f, group.cardRect.y - 22.0f, group.cardRect.width - 8.0f, 18.0f},
                        ctx.smallFont, t.muted, 0.9f);
                }
                fillRounded(ctx, group.cardRect, 10.0f, t.raised, light ? 0.92f : 0.85f);
                drawRounded(ctx, group.cardRect, 10.0f, t.border, 1.0f, 0.75f);

                for (std::size_t r = 0; r < group.rows.size(); ++r) {
                    const auto& row = group.rows[r];
                    if (r > 0) {
                        setBrush(ctx, t.border, 0.65f);
                        ctx.dc->DrawLine(
                            D2D1::Point2F(group.cardRect.x + 14.0f, row.rowRect.y),
                            D2D1::Point2F(group.cardRect.x + group.cardRect.width - 14.0f, row.rowRect.y),
                            ctx.brush, 1.0f);
                    }
                    const float labelW = row.fullWidthControl ? 0.0f : (row.rowRect.width - row.controlWidth - 36.0f);
                    if (!row.fullWidthControl) {
                        if (row.subtitle.empty()) {
                            drawText(ctx, row.title,
                                {row.rowRect.x + 14.0f, row.rowRect.y, labelW, row.rowRect.height},
                                ctx.bodyFont, t.text, row.control && row.control->disabled ? 0.5f : 1.0f);
                        } else {
                            drawText(ctx, row.title,
                                {row.rowRect.x + 14.0f, row.rowRect.y + 8.0f, labelW, 20.0f},
                                ctx.bodyFont, t.text, row.control && row.control->disabled ? 0.5f : 1.0f);
                            drawText(ctx, row.subtitle,
                                {row.rowRect.x + 14.0f, row.rowRect.y + 27.0f, labelW, 16.0f},
                                ctx.smallFont, t.muted, 0.9f);
                        }
                    }
                    if (row.control) row.control->paint(ctx);
                }
            }
        }

        ctx.dc->SetTransform(prevTransform);
        ctx.dc->PopAxisAlignedClip();

        // Scrollbar thumb
        const float maxScroll = maxScrollOffset();
        const float sbAlpha = static_cast<float>(scrollbarAlpha_.position());
        if (maxScroll > 1.0f && sbAlpha > 0.01f) {
            const float trackH = pane.height - 16.0f;
            const float thumbH = std::max(28.0f, trackH * (pane.height / contentHeight_));
            const float thumbY = pane.y + 8.0f + (trackH - thumbH) * (scroll / maxScroll);
            fillRounded(ctx, {width_ - 9.0f, thumbY, 4.0f, thumbH}, 2.0f, t.muted, 0.55f * sbAlpha);
        }

        // Outer border
        drawRounded(ctx, {0.5f, 0.5f, width_ - 1.0f, height_ - 1.0f}, 12.0f, t.border, 1.0f);
    }

    bool isTitleBarDragArea(float x, float y) const {
        return y >= 0.0f && y < kTitleBarHeight && x >= kSidebarWidth && !closeButtonRect().contains(x, y);
    }

    void onMouseMove(float x, float y) {
        hotClose_ = closeButtonRect().contains(x, y);
        hotSidebar_ = sidebarIndexAt(x, y);

        if (capturedControl_) {
            const float cy = (capturedControl_ == &searchField_) ? y : y + static_cast<float>(scrollY_.position());
            capturedControl_->onMouseMove(x, cy);
            return;
        }

        if (searchField_.hitTest(x, y)) {
            setHoverControl(&searchField_, x, y);
            return;
        }

        const Rect pane = contentPaneRect();
        if (pane.contains(x, y)) {
            const float contentY = y + static_cast<float>(scrollY_.position());
            Control* hit = findControlAt(x, contentY);
            setHoverControl(hit, x, contentY);
        } else {
            setHoverControl(nullptr, x, y);
        }
    }

    void onMouseLeave() {
        hotClose_ = false;
        hotSidebar_ = -1;
        setHoverControl(nullptr, 0.0f, 0.0f);
    }

    void onMouseDown(float x, float y) {
        if (closeButtonRect().contains(x, y)) {
            pressedClose_ = true;
            return;
        }
        if (searchField_.hitTest(x, y)) {
            setFocusControl(&searchField_);
            capturedControl_ = &searchField_;
            searchField_.onMouseDown(x, y);
            return;
        }
        const int sbIdx = sidebarIndexAt(x, y);
        if (sbIdx >= 0) {
            selectCategory(sbIdx);
            return;
        }
        const Rect pane = contentPaneRect();
        if (pane.contains(x, y)) {
            const float contentY = y + static_cast<float>(scrollY_.position());
            if (Control* hit = findControlAt(x, contentY)) {
                setFocusControl(hit);
                capturedControl_ = hit;
                hit->onMouseDown(x, contentY);
            } else {
                setFocusControl(nullptr);
            }
        }
    }

    void onMouseUp(float x, float y) {
        if (pressedClose_) {
            const bool inside = closeButtonRect().contains(x, y);
            pressedClose_ = false;
            if (inside && actions_.onRequestClose) actions_.onRequestClose();
            return;
        }
        if (capturedControl_) {
            const float cy = (capturedControl_ == &searchField_) ? y : y + static_cast<float>(scrollY_.position());
            capturedControl_->onMouseUp(x, cy);
            capturedControl_ = nullptr;
        }
    }

    void cancelInteraction() {
        if (capturedControl_) capturedControl_->onMouseLeave();
        capturedControl_ = nullptr;
        pressedClose_ = false;
        onMouseLeave();
    }

    void onMouseWheel(float x, float y, float delta) {
        if (!contentPaneRect().contains(x, y)) return;
        const float maxScroll = maxScrollOffset();
        if (maxScroll <= 0.0f) return;
        const double next = std::clamp(scrollY_.target() - static_cast<double>(delta) * 0.45, 0.0, static_cast<double>(maxScroll));
        scrollY_.setTarget(next);
        scrollbarAlpha_.setTarget(1.0);
        scrollbarFadeTimer_ = 1.2;
    }

    bool onKeyDown(WPARAM vk, bool ctrl, bool shift) {
        if (ctrl && (vk == 'F' || vk == 'f')) {
            setFocusControl(&searchField_);
            return true;
        }
        if (vk == VK_TAB) {
            cycleFocus(shift);
            return true;
        }
        if (vk == VK_ESCAPE) {
            if (!searchField_.query().empty()) {
                searchField_.clear();
                return true;
            }
            if (actions_.onRequestClose) {
                actions_.onRequestClose();
                return true;
            }
        }
        if (focusedControl_ && focusedControl_->onKeyDown(vk)) return true;
        if (!focusedControl_ && searchField_.query().empty()) {
            if (vk == VK_UP && selectedCategory_ > 0) { selectCategory(selectedCategory_ - 1); return true; }
            if (vk == VK_DOWN && selectedCategory_ + 1 < static_cast<int>(categories_.size())) { selectCategory(selectedCategory_ + 1); return true; }
        }
        return false;
    }

    bool onChar(wchar_t ch) {
        if (focusedControl_ == &searchField_) {
            return searchField_.onChar(ch);
        }
        return false;
    }

    void advance(double dt) {
        if (refreshPending_ && !capturedControl_) {
            refreshPending_ = false;
            rebuildContent();
        }
        const bool rm = store_.motionReduced();
        sidebarIndicatorY_.advance(dt);
        scrollY_.advance(dt);
        if (scrollbarFadeTimer_ > 0.0) {
            scrollbarFadeTimer_ -= dt;
            if (scrollbarFadeTimer_ <= 0.0) scrollbarAlpha_.setTarget(0.0);
        }
        scrollbarAlpha_.advance(dt);
        searchField_.advance(dt, rm);
        for (auto& g : groups_) {
            for (auto& r : g.rows) {
                if (r.control) r.control->advance(dt, rm);
            }
        }
        if (rm) {
            sidebarIndicatorY_.snap();
            scrollY_.snap();
            scrollbarAlpha_.snap();
        }
    }

    bool settled() const {
        if (refreshPending_ && !capturedControl_) return false;
        if (!sidebarIndicatorY_.settled() || !scrollY_.settled() || !scrollbarAlpha_.settled() || scrollbarFadeTimer_ > 0.0)
            return false;
        if (!searchField_.settled()) return false;
        for (const auto& g : groups_) {
            for (const auto& r : g.rows) {
                if (r.control && !r.control->settled()) return false;
            }
        }
        return true;
    }

private:
    struct SidebarCategory {
        std::wstring icon;
        std::wstring label;
    };

    struct SettingRow {
        std::wstring title;
        std::wstring subtitle;
        std::wstring keywords;
        std::unique_ptr<Control> control;
        float rowHeight = 46.0f;
        float controlWidth = 170.0f;
        bool fullWidthControl = false;
        Rect rowRect{};
    };

    struct SettingGroup {
        std::wstring title;
        std::vector<SettingRow> rows;
        Rect cardRect{};
    };

    static constexpr float kSidebarRowH = 34.0f;
    static constexpr float kContentPadX = 24.0f;

    float sidebarStartY() const { return 84.0f; }

    Rect closeButtonRect() const { return {width_ - 34.0f, 8.0f, 24.0f, 24.0f}; }

    Rect contentPaneRect() const {
        return {kSidebarWidth + 1.0f, kTitleBarHeight, width_ - kSidebarWidth - 1.0f, height_ - kTitleBarHeight - 8.0f};
    }

    float maxScrollOffset() const {
        return std::max(0.0f, contentHeight_ - contentPaneRect().height);
    }

    void paintCloseButton(const ControlContext& ctx) const {
        const Rect r = closeButtonRect();
        if (hotClose_) {
            fillRounded(ctx, r, 6.0f, pressedClose_ ? 0xEF4444 : ctx.theme.text, pressedClose_ ? 0.85f : 0.10f);
        }
        drawText(ctx, L"\u2715", r, ctx.smallFont,
            (hotClose_ && pressedClose_) ? 0xFFFFFF : ctx.theme.muted, 0.95f, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    int sidebarIndexAt(float x, float y) const {
        if (!searchField_.query().empty()) return -1;
        if (x < 10.0f || x >= kSidebarWidth - 10.0f) return -1;
        const float rel = y - sidebarStartY();
        if (rel < 0.0f) return -1;
        const int idx = static_cast<int>(rel / kSidebarRowH);
        return (idx >= 0 && idx < static_cast<int>(categories_.size())) ? idx : -1;
    }

    Control* findControlAt(float x, float contentY) {
        for (auto& g : groups_) {
            for (auto& r : g.rows) {
                if (r.control && r.control->hitTest(x, contentY)) return r.control.get();
            }
        }
        return nullptr;
    }

    void setHoverControl(Control* next, float x, float y) {
        if (hoveredControl_ != next) {
            if (hoveredControl_) hoveredControl_->onMouseLeave();
            hoveredControl_ = next;
            if (hoveredControl_) hoveredControl_->onMouseEnter();
        }
        if (hoveredControl_) hoveredControl_->onMouseMove(x, y);
    }

    void setFocusControl(Control* next) {
        if (focusedControl_ == next) return;
        if (focusedControl_) focusedControl_->focused = false;
        focusedControl_ = next;
        if (focusedControl_) focusedControl_->focused = true;
    }

    void cycleFocus(bool reverse) {
        std::vector<Control*> list;
        list.push_back(&searchField_);
        for (auto& g : groups_) {
            for (auto& r : g.rows) {
                if (r.control && !r.control->disabled) list.push_back(r.control.get());
            }
        }
        if (list.empty()) return;
        auto it = std::find(list.begin(), list.end(), focusedControl_);
        if (it == list.end()) {
            setFocusControl(reverse ? list.back() : list.front());
            return;
        }
        const std::ptrdiff_t idx = it - list.begin();
        const std::ptrdiff_t next = (idx + (reverse ? -1 : 1) + static_cast<std::ptrdiff_t>(list.size())) % static_cast<std::ptrdiff_t>(list.size());
        setFocusControl(list[static_cast<std::size_t>(next)]);
    }

    static std::wstring toLower(std::wstring s) {
        for (auto& c : s) c = static_cast<wchar_t>(std::towlower(c));
        return s;
    }

    static bool matchesQuery(const SettingRow& row, const std::wstring& qLower) {
        return toLower(row.title).find(qLower) != std::wstring::npos ||
               toLower(row.subtitle).find(qLower) != std::wstring::npos ||
               toLower(row.keywords).find(qLower) != std::wstring::npos;
    }

    void appendCategoryGroups(int cat, std::vector<SettingGroup>& out) {
        auto notify = [this]() { store_.notifyChanged(); };
        switch (cat) {
        case 0: { // General
            SettingGroup startup{L"STARTUP & WINDOW"};
            startup.rows.push_back({
                L"Start with Windows", L"Launch WinIsland automatically when you sign in", L"autostart boot login",
                std::make_unique<Toggle>(store_.startWithWindows, [this, notify](bool v) {
                    store_.startWithWindows = v;
                    SettingsStore::applyStartupRegistry(v);
                    notify();
                })
            });
            startup.rows.push_back({
                L"Hide when idle", L"Hide after 600 ms without playback, timers or pointer interaction", L"idle hide reveal sensor",
                std::make_unique<Toggle>(store_.hideWhenIdle, [this, notify](bool v) { store_.hideWhenIdle=v;notify(); })
            });
            startup.rows.push_back({
                L"Hide in fullscreen", L"Automatically hide the island over fullscreen apps & games", L"fullscreen game hide",
                std::make_unique<Toggle>(store_.hideInFullscreen, [this, notify](bool v) {
                    store_.hideInFullscreen = v;
                    notify();
                })
            });
            startup.rows.push_back({
                L"Top screen offset", L"Distance in DIPs from the top edge of your display", L"position margin offset top",
                std::make_unique<Stepper>(0, 32, 1, store_.topOffsetDips,
                    [](int v) { return std::to_wstring(v) + L" px"; },
                    [this, notify](int v) { store_.topOffsetDips = v; notify(); })
            });
            out.push_back(std::move(startup));

            SettingGroup timing{L"INTERACTION TIMING"};
            timing.rows.push_back({
                L"Hover expand delay", L"Time before hovering opens the expanded island", L"hover delay ms",
                std::make_unique<Slider>(100.0f, 1000.0f, 50.0f, static_cast<float>(store_.hoverDelayMs),
                    [](float v) { return std::to_wstring(static_cast<int>(std::lround(v))) + L" ms"; },
                    [this, notify](float v) { store_.hoverDelayMs = static_cast<int>(std::lround(v)); notify(); }),
                48.0f, 210.0f
            });
            timing.rows.push_back({
                L"Collapse delay", L"Grace period after pointer leaves before collapsing", L"collapse leave delay ms",
                std::make_unique<Slider>(150.0f, 2000.0f, 50.0f, static_cast<float>(store_.collapseDelayMs),
                    [](float v) { return std::to_wstring(static_cast<int>(std::lround(v))) + L" ms"; },
                    [this, notify](float v) { store_.collapseDelayMs = static_cast<int>(std::lround(v)); notify(); }),
                48.0f, 210.0f
            });
            timing.rows.push_back({
                L"Clipboard pulse duration", L"How long the capsule highlights a new copy", L"clipboard pulse ms",
                std::make_unique<Slider>(500.0f, 3000.0f, 100.0f, static_cast<float>(store_.clipboardPulseMs),
                    [](float v) { return std::to_wstring(static_cast<int>(std::lround(v))) + L" ms"; },
                    [this, notify](float v) { store_.clipboardPulseMs = static_cast<int>(std::lround(v)); notify(); }),
                48.0f, 210.0f
            });
            out.push_back(std::move(timing));
            break;
        }
        case 1: { // Appearance
            SettingGroup themeGrp{L"THEME"};
            themeGrp.rows.push_back({
                L"Theme", L"", L"theme color dark light obsidian graphite slate nord porcelain",
                std::make_unique<ThemePicker>(store_.themeIndex, [this, notify](int idx) {
                    store_.themeIndex = idx;
                    notify();
                }),
                64.0f, 400.0f, true
            });
            out.push_back(std::move(themeGrp));

            SettingGroup surfaceGrp{L"CAPSULE STYLE"};
            surfaceGrp.rows.push_back({
                L"Surface opacity", L"Transparency of the island background", L"opacity alpha transparency",
                std::make_unique<Slider>(60.0f, 100.0f, 2.0f, store_.surfaceOpacity * 100.0f,
                    [](float v) { return std::to_wstring(static_cast<int>(std::lround(v))) + L" %"; },
                    [this, notify](float v) { store_.surfaceOpacity = v / 100.0f; notify(); }),
                48.0f, 210.0f
            });
            surfaceGrp.rows.push_back({
                L"Max corner radius", L"Roundness of the expanded island", L"radius roundness corner",
                std::make_unique<Slider>(10.0f, 30.0f, 1.0f, static_cast<float>(store_.cornerRadiusMax),
                    [](float v) { return std::to_wstring(static_cast<int>(std::lround(v))) + L" px"; },
                    [this, notify](float v) { store_.cornerRadiusMax = static_cast<int>(std::lround(v)); notify(); }),
                48.0f, 210.0f
            });
            out.push_back(std::move(surfaceGrp));
            break;
        }
        case 2: { // Animation
            SettingGroup motionGrp{L"MOTION"};
            motionGrp.rows.push_back({
                L"Reduce motion", L"Snap transitions immediately without spring physics", L"reduce motion accessibility snap",
                std::make_unique<Toggle>(store_.reducedMotion, [this, notify](bool v) {
                    store_.reducedMotion = v;
                    notify();
                })
            });
            motionGrp.rows.push_back({
                L"Spring preset", L"Select the feel of island expand & collapse animations", L"spring physics preset smooth standard bouncy snappy",
                std::make_unique<SegmentedControl>(
                    std::vector<std::wstring>{L"Smooth", L"Standard", L"Bouncy", L"Snappy"},
                    store_.springPreset,
                    [this, notify](int idx) {
                        store_.springPreset = idx;
                        const SpringPreset p = store_.activePreset();
                        store_.customStiffness = static_cast<float>(p.stiffness);
                        store_.customDamping = static_cast<float>(p.damping);
                        notify();
                        refreshValues();
                    }),
                52.0f, 260.0f
            });
            out.push_back(std::move(motionGrp));

            SettingGroup fineGrp{L"FINE-TUNING"};
            fineGrp.rows.push_back({
                L"Spring stiffness", L"Higher values respond faster", L"stiffness tension speed",
                std::make_unique<Slider>(100.0f, 600.0f, 10.0f, store_.customStiffness,
                    [](float v) { return std::to_wstring(static_cast<int>(std::lround(v))); },
                    [this, notify](float v) {
                        store_.springPreset = -1;
                        store_.customStiffness = v;
                        notify();
                    }),
                48.0f, 210.0f
            });
            fineGrp.rows.push_back({
                L"Spring damping", L"Lower values allow more bounce", L"damping friction bounce",
                std::make_unique<Slider>(10.0f, 50.0f, 1.0f, store_.customDamping,
                    [](float v) { return std::to_wstring(static_cast<int>(std::lround(v))); },
                    [this, notify](float v) {
                        store_.springPreset = -1;
                        store_.customDamping = v;
                        notify();
                    }),
                48.0f, 210.0f
            });
            out.push_back(std::move(fineGrp));
            break;
        }
        case 3: { // Notifications
            SettingGroup notifGrp{L"TOAST PREVIEWS"};
            auto toggle = std::make_unique<Toggle>(store_.notificationsEnabled, [this, notify](bool v) {
                store_.notificationsEnabled = v;
                notify();
            });
            if (!actions_.notificationPackaged) {
                toggle->disabled = true;
            }
            notifGrp.rows.push_back({
                L"Notification previews",
                actions_.notificationPackaged
                    ? L"Mirror incoming Windows toast notifications into the island"
                    : L"Requires the installed MSIX package (unavailable in portable mode)",
                L"notifications toast msix preview",
                std::move(toggle),
                50.0f
            });
            out.push_back(std::move(notifGrp));
            break;
        }
        case 4: { // Media
            SettingGroup mediaGrp{L"NOW PLAYING"};
            mediaGrp.rows.push_back({
                L"Album art background tint", L"Subtly tint the island with the dominant album color", L"media album art color tint glow",
                std::make_unique<Toggle>(store_.albumArtTint, [this, notify](bool v) {
                    store_.albumArtTint = v;
                    notify();
                })
            });
            mediaGrp.rows.push_back({
                L"Tint intensity", L"Strength of the album art glow", L"media tint intensity opacity",
                std::make_unique<Slider>(0.0f, 35.0f, 1.0f, store_.albumTintIntensity * 100.0f,
                    [](float v) { return std::to_wstring(static_cast<int>(std::lround(v))) + L" %"; },
                    [this, notify](float v) { store_.albumTintIntensity = v / 100.0f; notify(); }),
                48.0f, 210.0f
            });
            out.push_back(std::move(mediaGrp));
            break;
        }
        case 5: { // Clipboard
            SettingGroup clipGrp{L"CLIPBOARD HISTORY"};
            clipGrp.rows.push_back({
                L"Capture clipboard (text only)", L"Keep your last 15 text copies in memory", L"clipboard history capture text",
                std::make_unique<Toggle>(store_.clipboardCapture, [this, notify](bool v) {
                    store_.clipboardCapture = v;
                    notify();
                })
            });
            out.push_back(std::move(clipGrp));
            break;
        }
        case 6: { // Pomodoro
            SettingGroup pomoGrp{L"TIMER DURATIONS"};
            pomoGrp.rows.push_back({
                L"Focus duration", L"Default length of a focus session", L"pomodoro focus work minutes",
                std::make_unique<Stepper>(1, 90, 1, store_.focusMinutes,
                    [](int v) { return std::to_wstring(v) + L" min"; },
                    [this, notify](int v) { store_.focusMinutes = v; notify(); })
            });
            pomoGrp.rows.push_back({
                L"Short break", L"Break duration after each focus session", L"pomodoro short break minutes",
                std::make_unique<Stepper>(1, 30, 1, store_.shortBreakMinutes,
                    [](int v) { return std::to_wstring(v) + L" min"; },
                    [this, notify](int v) { store_.shortBreakMinutes = v; notify(); })
            });
            pomoGrp.rows.push_back({
                L"Long break", L"Extended break after every 4 focus sessions", L"pomodoro long break minutes",
                std::make_unique<Stepper>(5, 60, 5, store_.longBreakMinutes,
                    [](int v) { return std::to_wstring(v) + L" min"; },
                    [this, notify](int v) { store_.longBreakMinutes = v; notify(); })
            });
            pomoGrp.rows.push_back({
                L"Completion sound", L"Play a chime when a Pomodoro phase ends", L"pomodoro sound chime audio",
                std::make_unique<Toggle>(store_.completionSound, [this, notify](bool v) {
                    store_.completionSound = v;
                    notify();
                })
            });
            out.push_back(std::move(pomoGrp));
            break;
        }
        case 7: { // Apps & Shelf
            SettingGroup pinsGrp{L"QUICK APPS (PINS)"};
            pinsGrp.rows.push_back({
                L"Pin hover magnification", L"Scale factor when hovering pinned app icons", L"pins hover scale magnification",
                std::make_unique<Slider>(100.0f, 135.0f, 2.0f, store_.pinHoverScale * 100.0f,
                    [](float v) { return std::to_wstring(static_cast<int>(std::lround(v))) + L" %"; },
                    [this, notify](float v) { store_.pinHoverScale = v / 100.0f; notify(); }),
                48.0f, 210.0f
            });
            pinsGrp.rows.push_back({
                L"Pinned apps configuration", actions_.pinsFilePath.empty() ? L"pins.json" : actions_.pinsFilePath,
                L"pins json edit notepad",
                std::make_unique<Button>(L"Edit pins.json", false, [this]() {
                    if (actions_.onEditPins) actions_.onEditPins();
                }),
                48.0f, 124.0f
            });
            out.push_back(std::move(pinsGrp));
            break;
        }
        case 8: { // About
            SettingGroup aboutGrp{L"WINISLAND"};
            aboutGrp.rows.push_back({
                L"WinIsland v0.8.0", L"Hardware-accelerated Dynamic Island for Windows 11", L"about version",
                std::make_unique<Button>(L"GitHub", false, [this]() {
                    if (actions_.onOpenGitHub) actions_.onOpenGitHub();
                }),
                50.0f, 96.0f
            });
            aboutGrp.rows.push_back({
                L"Settings folder", actions_.settingsFolderPath.empty() ? L"%LocalAppData%\\WinIsland" : actions_.settingsFolderPath,
                L"settings ini folder path",
                std::make_unique<Button>(L"Open Folder", false, [this]() {
                    if (actions_.onOpenSettingsFolder) actions_.onOpenSettingsFolder();
                }),
                50.0f, 110.0f
            });
            aboutGrp.rows.push_back({
                L"Reset all settings", L"Restore every option to its factory default", L"reset defaults factory",
                std::make_unique<Button>(L"Reset Defaults", true, [this]() {
                    store_.resetDefaults();
                    refreshValues();
                }),
                50.0f, 124.0f
            });
            out.push_back(std::move(aboutGrp));
            break;
        }
        default:
            break;
        }
    }

    void rebuildContent() {
        const bool searchFocused = focusedControl_ == &searchField_;
        std::wstring focusedTitle;
        for (const auto& group : groups_)
            for (const auto& row : group.rows)
                if (row.control && row.control.get() == focusedControl_) focusedTitle = row.title;
        hoveredControl_ = nullptr;
        capturedControl_ = nullptr;
        focusedControl_ = searchFocused ? &searchField_ : nullptr;
        groups_.clear();

        const std::wstring q = toLower(searchField_.query());
        if (q.empty()) {
            appendCategoryGroups(selectedCategory_, groups_);
        } else {
            for (int cat = 0; cat < static_cast<int>(categories_.size()); ++cat) {
                std::vector<SettingGroup> catGroups;
                appendCategoryGroups(cat, catGroups);
                for (auto& g : catGroups) {
                    SettingGroup filtered;
                    filtered.title = categories_[static_cast<std::size_t>(cat)].label + (g.title.empty() ? L"" : L" \u2014 " + g.title);
                    for (auto& r : g.rows) {
                        if (matchesQuery(r, q)) filtered.rows.push_back(std::move(r));
                    }
                    if (!filtered.rows.empty()) groups_.push_back(std::move(filtered));
                }
            }
        }
        if (!searchFocused && !focusedTitle.empty()) {
            for (auto& group : groups_)
                for (auto& row : group.rows)
                    if (row.control && !row.control->disabled && row.title == focusedTitle) setFocusControl(row.control.get());
        }
        layout();
    }

    void layout() {
        searchField_.bounds = {12.0f, 42.0f, kSidebarWidth - 24.0f, 28.0f};
        const Rect pane = contentPaneRect();
        const float cardX = pane.x + kContentPadX;
        const float cardW = pane.width - kContentPadX * 2.0f;
        float y = pane.y + 52.0f;

        for (auto& g : groups_) {
            if (!g.title.empty()) y += 22.0f;
            const float cardTop = y;
            for (auto& r : g.rows) {
                r.rowRect = {cardX, y, cardW, r.rowHeight};
                if (r.control) {
                    if (r.fullWidthControl) {
                        r.control->bounds = {cardX + 14.0f, y + 6.0f, cardW - 28.0f, r.rowHeight - 12.0f};
                    } else {
                        r.control->bounds = {
                            cardX + cardW - r.controlWidth - 14.0f,
                            y + (r.rowHeight - 32.0f) * 0.5f,
                            r.controlWidth,
                            32.0f
                        };
                    }
                }
                y += r.rowHeight;
            }
            g.cardRect = {cardX, cardTop, cardW, y - cardTop};
            y += 18.0f;
        }
        contentHeight_ = (y - pane.y) + 12.0f;
        const double maxS = static_cast<double>(maxScrollOffset());
        if (scrollY_.target() > maxS) scrollY_.setTarget(maxS);
    }

    SettingsStore& store_;
    HostActions actions_;
    SearchField searchField_;
    std::vector<SidebarCategory> categories_;
    std::vector<SettingGroup> groups_;
    int selectedCategory_ = 0;
    int hotSidebar_ = -1;
    bool hotClose_ = false;
    bool pressedClose_ = false;
    Control* hoveredControl_ = nullptr;
    Control* capturedControl_ = nullptr;
    Control* focusedControl_ = nullptr;
    bool refreshPending_ = false;
    Spring sidebarIndicatorY_;
    Spring scrollY_;
    Spring scrollbarAlpha_;
    double scrollbarFadeTimer_ = 0.0;
    float width_ = kPanelWidth;
    float height_ = kPanelHeight;
    float contentHeight_ = 0.0f;
};

} // namespace island::ui
