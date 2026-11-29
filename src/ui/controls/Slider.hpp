#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include "ui/controls/Control.hpp"

namespace island::ui {

/// macOS-style horizontal slider with spring-smoothed thumb and right-aligned value label.
class Slider : public Control {
public:
    using Formatter = std::function<std::wstring(float)>;
    using Callback = std::function<void(float)>;

    Slider(float minVal, float maxVal, float step, float initial, Formatter fmt, Callback onChange)
        : min_(minVal), max_(maxVal), step_(step), value_(std::clamp(initial, minVal, maxVal)),
          formatter_(std::move(fmt)), onChange_(std::move(onChange)),
          visualNorm_(normalize(value_), snappy) {}

    void setValue(float v, bool snapNow = false) {
        value_ = std::clamp(v, min_, max_);
        visualNorm_.setTarget(normalize(value_));
        if (snapNow) visualNorm_.snap();
    }
    float value() const { return value_; }

    void paint(const ControlContext& ctx) override {
        const float labelW = 54.0f;
        const float gap = 10.0f;
        const float trackW = std::max(40.0f, bounds.width - labelW - gap);
        const float trackH = 4.0f;
        const float trackX = bounds.x;
        const float trackY = bounds.y + (bounds.height - trackH) * 0.5f;
        const float norm = static_cast<float>(std::clamp(visualNorm_.position(), 0.0, 1.0));
        const float alpha = disabled ? 0.45f : 1.0f;

        const std::uint32_t trackBg = isLightTheme(ctx.theme) ? 0xCBD5E1 : ctx.theme.border;
        fillRounded(ctx, {trackX, trackY, trackW, trackH}, 2.0f, trackBg, alpha);
        if (norm > 0.0f) {
            fillRounded(ctx, {trackX, trackY, trackW * norm, trackH}, 2.0f, ctx.theme.accent, alpha);
        }

        const float thumbSize = (pressed || hovered) ? 15.0f : 13.0f;
        const float thumbX = trackX + trackW * norm - thumbSize * 0.5f;
        const float thumbY = bounds.y + (bounds.height - thumbSize) * 0.5f;
        const std::uint32_t thumbFill = isLightTheme(ctx.theme) ? 0xFFFFFF : ctx.theme.text;
        fillRounded(ctx, {thumbX, thumbY, thumbSize, thumbSize}, thumbSize * 0.5f, thumbFill, alpha);
        drawRounded(ctx, {thumbX, thumbY, thumbSize, thumbSize}, thumbSize * 0.5f, ctx.theme.border, 1.0f, alpha);

        const std::wstring label = formatter_ ? formatter_(value_) : std::to_wstring(static_cast<int>(std::lround(value_)));
        drawText(ctx, label, {trackX + trackW + gap, bounds.y, labelW, bounds.height},
            ctx.smallFont, ctx.theme.muted, alpha, DWRITE_TEXT_ALIGNMENT_TRAILING);

        if (focused) drawFocusRing(ctx, {trackX - 4.0f, bounds.y + 4.0f, trackW + 8.0f, bounds.height - 8.0f}, 6.0f);
    }

    bool onMouseDown(float x, float) override {
        if (disabled) return false;
        pressed = true;
        updateFromX(x, false);
        return true;
    }

    void onMouseMove(float x, float) override {
        if (pressed && !disabled) updateFromX(x, true);
    }

    void onMouseUp(float x, float) override {
        if (pressed && !disabled) updateFromX(x, true);
        pressed = false;
    }

    bool onKeyDown(WPARAM vk) override {
        if (disabled) return false;
        if (vk == VK_LEFT || vk == VK_DOWN) { nudge(-step_); return true; }
        if (vk == VK_RIGHT || vk == VK_UP) { nudge(step_); return true; }
        return false;
    }

    void advance(double dt, bool reducedMotion) override {
        Control::advance(dt, reducedMotion);
        visualNorm_.advance(dt);
        if (reducedMotion) visualNorm_.snap();
    }

    bool settled() const override { return Control::settled() && visualNorm_.settled(); }

private:
    double normalize(float v) const {
        return (max_ > min_) ? static_cast<double>((v - min_) / (max_ - min_)) : 0.0;
    }

    void nudge(float delta) {
        const float next = std::clamp(value_ + delta, min_, max_);
        if (next != value_) {
            value_ = next;
            visualNorm_.setTarget(normalize(value_));
            if (onChange_) onChange_(value_);
        }
    }

    void updateFromX(float x, bool snapNow) {
        const float labelW = 54.0f;
        const float gap = 10.0f;
        const float trackW = std::max(40.0f, bounds.width - labelW - gap);
        const float rawNorm = std::clamp((x - bounds.x) / trackW, 0.0f, 1.0f);
        float next = min_ + rawNorm * (max_ - min_);
        if (step_ > 0.0f) {
            next = min_ + std::round((next - min_) / step_) * step_;
        }
        next = std::clamp(next, min_, max_);
        if (std::abs(next - value_) > 1e-4f) {
            value_ = next;
            visualNorm_.setTarget(normalize(value_));
            if (snapNow) visualNorm_.snap();
            if (onChange_) onChange_(value_);
        }
    }

    float min_, max_, step_, value_;
    Formatter formatter_;
    Callback onChange_;
    Spring visualNorm_;
};

} // namespace island::ui
