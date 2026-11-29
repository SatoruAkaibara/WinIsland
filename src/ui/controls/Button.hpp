#pragma once
#include <functional>
#include <string>
#include "ui/controls/Control.hpp"

namespace island::ui {

/// Clean macOS-style push button (primary accent or secondary raised).
class Button : public Control {
public:
    using Callback = std::function<void()>;

    Button(std::wstring label, bool primary, Callback onClick)
        : label_(std::move(label)), primary_(primary), onClick_(std::move(onClick)) {}

    void setLabel(std::wstring label) { label_ = std::move(label); }

    void paint(const ControlContext& ctx) override {
        const float h = 28.0f;
        const Rect r{bounds.x, bounds.y + (bounds.height - h) * 0.5f, bounds.width, h};
        const float alpha = disabled ? 0.45f : 1.0f;

        if (primary_) {
            fillRounded(ctx, r, 7.0f, ctx.theme.accent, alpha);
        } else {
            const std::uint32_t bg = isLightTheme(ctx.theme) ? 0xFFFFFF : ctx.theme.surface;
            fillRounded(ctx, r, 7.0f, bg, alpha);
            drawRounded(ctx, r, 7.0f, ctx.theme.border, 1.0f, alpha);
        }

        if (hovered && !disabled) {
            fillRounded(ctx, r, 7.0f, ctx.theme.text, (pressed ? 0.14f : 0.08f) * static_cast<float>(hoverAlpha.position()));
        }

        const std::uint32_t txtColor = primary_
            ? (isLightTheme(ctx.theme) ? 0xFFFFFF : ctx.theme.surface)
            : ctx.theme.text;
        drawText(ctx, label_, r, ctx.smallFont, txtColor, alpha, DWRITE_TEXT_ALIGNMENT_CENTER);

        if (focused) drawFocusRing(ctx, r, 7.0f);
    }

    void onMouseUp(float x, float y) override {
        const bool wasPressed = pressed;
        pressed = false;
        if (wasPressed && !disabled && bounds.contains(x, y) && onClick_) {
            onClick_();
        }
    }

    bool onKeyDown(WPARAM vk) override {
        if (!disabled && (vk == VK_SPACE || vk == VK_RETURN) && onClick_) {
            onClick_();
            return true;
        }
        return false;
    }

private:
    std::wstring label_;
    bool primary_;
    Callback onClick_;
};

} // namespace island::ui
