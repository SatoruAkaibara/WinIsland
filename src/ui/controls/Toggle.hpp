#pragma once
#include <functional>
#include "ui/controls/Control.hpp"

namespace island::ui {

/// macOS-style capsule toggle switch with spring-animated thumb & track color.
class Toggle : public Control {
public:
    using Callback = std::function<void(bool)>;

    Toggle(bool initial, Callback onChange)
        : value_(initial), onChange_(std::move(onChange)), thumbPos_(initial ? 1.0 : 0.0, snappy) {}

    void setValue(bool v, bool snapNow = false) {
        value_ = v;
        thumbPos_.setTarget(v ? 1.0 : 0.0);
        if (snapNow) thumbPos_.snap();
    }
    bool value() const { return value_; }

    void paint(const ControlContext& ctx) override {
        const float w = 40.0f;
        const float h = 22.0f;
        const Rect track{
            bounds.x + (bounds.width - w),
            bounds.y + (bounds.height - h) * 0.5f,
            w, h
        };
        const float t = static_cast<float>(std::clamp(thumbPos_.position(), 0.0, 1.0));
        const float alpha = disabled ? 0.45f : 1.0f;

        const std::uint32_t offTrack = isLightTheme(ctx.theme) ? 0xCBD5E1 : ctx.theme.border;
        const std::uint32_t trackColor = lerpColor(offTrack, ctx.theme.accent, t);
        fillRounded(ctx, track, h * 0.5f, trackColor, alpha);

        if (hovered && !disabled) {
            fillRounded(ctx, track, h * 0.5f, ctx.theme.text, 0.06f * static_cast<float>(hoverAlpha.position()));
        }

        const float knobSize = pressed ? 19.0f : 17.0f;
        const float pad = (h - knobSize) * 0.5f;
        const float travel = w - knobSize - pad * 2.0f;
        const Rect knob{
            track.x + pad + travel * t,
            track.y + pad,
            knobSize,
            knobSize
        };
        const std::uint32_t knobColor = (t > 0.5f && !isLightTheme(ctx.theme)) ? ctx.theme.surface : 0xFFFFFF;
        fillRounded(ctx, knob, knobSize * 0.5f, knobColor, alpha);

        if (focused) drawFocusRing(ctx, track, h * 0.5f);
    }

    bool onMouseDown(float, float) override {
        if (disabled) return false;
        pressed = true;
        return true;
    }

    void onMouseUp(float x, float y) override {
        const bool wasPressed = pressed;
        pressed = false;
        if (wasPressed && !disabled && bounds.contains(x, y)) {
            toggle();
        }
    }

    bool onKeyDown(WPARAM vk) override {
        if (!disabled && (vk == VK_SPACE || vk == VK_RETURN)) {
            toggle();
            return true;
        }
        return false;
    }

    void advance(double dt, bool reducedMotion) override {
        Control::advance(dt, reducedMotion);
        thumbPos_.advance(dt);
        if (reducedMotion) thumbPos_.snap();
    }

    bool settled() const override { return Control::settled() && thumbPos_.settled(); }

private:
    void toggle() {
        value_ = !value_;
        thumbPos_.setTarget(value_ ? 1.0 : 0.0);
        if (onChange_) onChange_(value_);
    }

    bool value_;
    Callback onChange_;
    Spring thumbPos_;
};

} // namespace island::ui
