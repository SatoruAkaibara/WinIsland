#pragma once
#include <algorithm>
#include <functional>
#include <string>
#include "ui/controls/Control.hpp"

namespace island::ui {

/// macOS-style sidebar search field with icon, placeholder, clear button, and text input.
class SearchField : public Control {
public:
    using Callback = std::function<void(const std::wstring&)>;

    explicit SearchField(Callback onQueryChanged) : onQueryChanged_(std::move(onQueryChanged)) {}

    const std::wstring& query() const { return query_; }
    void clear() {
        if (query_.empty()) return;
        query_.clear();
        if (onQueryChanged_) onQueryChanged_(query_);
    }

    void paint(const ControlContext& ctx) override {
        const std::uint32_t bg = isLightTheme(ctx.theme) ? 0xFFFFFF : ctx.theme.surface;
        fillRounded(ctx, bounds, 7.0f, bg, 0.92f);
        drawRounded(ctx, bounds, 7.0f, focused ? ctx.theme.accent : ctx.theme.border, focused ? 1.5f : 1.0f);

        // Magnifying glass glyph (Segoe MDL2 / Fluent \uE721)
        const Rect iconRect{bounds.x + 8.0f, bounds.y, 18.0f, bounds.height};
        drawText(ctx, L"\uE721", iconRect, ctx.iconFont ? ctx.iconFont : ctx.smallFont,
            ctx.theme.muted, 0.9f, DWRITE_TEXT_ALIGNMENT_CENTER);

        const float clearW = query_.empty() ? 0.0f : 22.0f;
        const Rect textRect{bounds.x + 28.0f, bounds.y, std::max(10.0f, bounds.width - 34.0f - clearW), bounds.height};
        if (query_.empty()) {
            drawText(ctx, L"Search", textRect, ctx.smallFont, ctx.theme.muted, 0.8f);
        } else {
            drawText(ctx, query_, textRect, ctx.smallFont, ctx.theme.text, 1.0f);
        }

        if (!query_.empty()) {
            const Rect clearRect{bounds.x + bounds.width - 24.0f, bounds.y + (bounds.height - 16.0f) * 0.5f, 16.0f, 16.0f};
            if (hotClear_) fillRounded(ctx, clearRect, 8.0f, ctx.theme.text, 0.12f);
            drawText(ctx, L"\u2715", clearRect, ctx.smallFont, ctx.theme.muted, 0.9f, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    }

    void onMouseMove(float x, float y) override {
        hotClear_ = !query_.empty() && clearRect().contains(x, y);
    }

    void onMouseLeave() override {
        Control::onMouseLeave();
        hotClear_ = false;
    }

    bool onMouseDown(float x, float y) override {
        if (disabled) return false;
        pressed = true;
        if (!query_.empty() && clearRect().contains(x, y)) {
            clear();
        }
        return true;
    }

    bool onKeyDown(WPARAM vk) override {
        if (vk == VK_BACK && !query_.empty()) {
            query_.pop_back();
            if (onQueryChanged_) onQueryChanged_(query_);
            return true;
        }
        if (vk == VK_ESCAPE && !query_.empty()) {
            clear();
            return true;
        }
        return false;
    }

    bool onChar(wchar_t ch) override {
        if (ch < 32 || ch == 127) return false;
        if (query_.size() >= 48) return true;
        query_.push_back(ch);
        if (onQueryChanged_) onQueryChanged_(query_);
        return true;
    }

private:
    Rect clearRect() const {
        return {bounds.x + bounds.width - 24.0f, bounds.y + (bounds.height - 16.0f) * 0.5f, 16.0f, 16.0f};
    }

    std::wstring query_;
    bool hotClear_ = false;
    Callback onQueryChanged_;
};

} // namespace island::ui
