#pragma once
#include <algorithm>
#include <functional>
#include <string>
#include "ui/controls/Control.hpp"

namespace island::ui {

/// Compact macOS-style numeric stepper: [ - ]  value  [ + ]
class Stepper : public Control {
public:
    using Formatter = std::function<std::wstring(int)>;
    using Callback = std::function<void(int)>;

    Stepper(int minVal, int maxVal, int step, int initial, Formatter fmt, Callback onChange)
        : min_(minVal), max_(maxVal), step_(step), value_(std::clamp(initial, minVal, maxVal)),
          formatter_(std::move(fmt)), onChange_(std::move(onChange)) {}

    void setValue(int v) { value_ = std::clamp(v, min_, max_); }
    int value() const { return value_; }

    void paint(const ControlContext& ctx) override {
        const float btnW = 26.0f;
        const float h = 26.0f;
        const float valW = 56.0f;
        const float totalW = btnW * 2.0f + valW;
        const float x0 = bounds.x + (bounds.width - totalW);
        const float y0 = bounds.y + (bounds.height - h) * 0.5f;
        const float alpha = disabled ? 0.45f : 1.0f;

        const Rect pill{x0, y0, totalW, h};
        const std::uint32_t bg = isLightTheme(ctx.theme) ? 0xFFFFFF : ctx.theme.surface;
        fillRounded(ctx, pill, 7.0f, bg, alpha);
        drawRounded(ctx, pill, 7.0f, ctx.theme.border, 1.0f, alpha);

        // Dividers
        setBrush(ctx, ctx.theme.border, alpha);
        ctx.dc->DrawLine(D2D1::Point2F(x0 + btnW, y0 + 4.0f), D2D1::Point2F(x0 + btnW, y0 + h - 4.0f), ctx.brush, 1.0f);
        ctx.dc->DrawLine(D2D1::Point2F(x0 + btnW + valW, y0 + 4.0f), D2D1::Point2F(x0 + btnW + valW, y0 + h - 4.0f), ctx.brush, 1.0f);

        // Hover highlights for - and +
        if (hotSide_ == -1 && !disabled && value_ > min_) {
            fillRounded(ctx, {x0 + 1.0f, y0 + 1.0f, btnW - 2.0f, h - 2.0f}, 6.0f, ctx.theme.text, pressedSide_ == -1 ? 0.14f : 0.07f);
        } else if (hotSide_ == 1 && !disabled && value_ < max_) {
            fillRounded(ctx, {x0 + btnW + valW + 1.0f, y0 + 1.0f, btnW - 2.0f, h - 2.0f}, 6.0f, ctx.theme.text, pressedSide_ == 1 ? 0.14f : 0.07f);
        }

        drawText(ctx, L"\u2212", {x0, y0, btnW, h}, ctx.bodyFont,
            value_ > min_ ? ctx.theme.text : ctx.theme.muted, alpha, DWRITE_TEXT_ALIGNMENT_CENTER);
        const std::wstring text = formatter_ ? formatter_(value_) : std::to_wstring(value_);
        drawText(ctx, text, {x0 + btnW, y0, valW, h}, ctx.smallFont,
            ctx.theme.text, alpha, DWRITE_TEXT_ALIGNMENT_CENTER);
        drawText(ctx, L"+", {x0 + btnW + valW, y0, btnW, h}, ctx.bodyFont,
            value_ < max_ ? ctx.theme.text : ctx.theme.muted, alpha, DWRITE_TEXT_ALIGNMENT_CENTER);

        if (focused) drawFocusRing(ctx, pill, 7.0f);
    }

    void onMouseMove(float x, float y) override {
        hotSide_ = sideAt(x, y);
    }

    void onMouseLeave() override {
        Control::onMouseLeave();
        hotSide_ = 0;
        pressedSide_ = 0;
    }

    bool onMouseDown(float x, float y) override {
        if (disabled) return false;
        pressed = true;
        pressedSide_ = sideAt(x, y);
        return true;
    }

    void onMouseUp(float x, float y) override {
        const int side = pressedSide_;
        pressed = false;
        pressedSide_ = 0;
        if (!disabled && side != 0 && sideAt(x, y) == side) {
            nudge(side * step_);
        }
    }

    bool onKeyDown(WPARAM vk) override {
        if (disabled) return false;
        if (vk == VK_LEFT || vk == VK_DOWN || vk == VK_OEM_MINUS) { nudge(-step_); return true; }
        if (vk == VK_RIGHT || vk == VK_UP || vk == VK_OEM_PLUS) { nudge(step_); return true; }
        return false;
    }

private:
    int sideAt(float x, float y) const {
        const float btnW = 26.0f, h = 26.0f, valW = 56.0f;
        const float totalW = btnW * 2.0f + valW;
        const float x0 = bounds.x + (bounds.width - totalW);
        const float y0 = bounds.y + (bounds.height - h) * 0.5f;
        if (y < y0 || y >= y0 + h) return 0;
        if (x >= x0 && x < x0 + btnW) return -1;
        if (x >= x0 + btnW + valW && x < x0 + totalW) return 1;
        return 0;
    }

    void nudge(int delta) {
        const int next = std::clamp(value_ + delta, min_, max_);
        if (next != value_) {
            value_ = next;
            if (onChange_) onChange_(value_);
        }
    }

    int min_, max_, step_, value_;
    int hotSide_ = 0, pressedSide_ = 0;
    Formatter formatter_;
    Callback onChange_;
};

} // namespace island::ui
