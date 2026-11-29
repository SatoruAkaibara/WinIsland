#pragma once
#include <algorithm>
#include <functional>
#include <string>
#include <vector>
#include "ui/controls/Control.hpp"

namespace island::ui {

/// macOS-style pill segmented control with spring-sliding active indicator.
class SegmentedControl : public Control {
public:
    using Callback = std::function<void(int)>;

    SegmentedControl(std::vector<std::wstring> options, int initial, Callback onChange)
        : options_(std::move(options)), selected_(initial), onChange_(std::move(onChange)),
          indicator_(static_cast<double>(std::max(0, initial)), snappy) {}

    void setSelected(int idx, bool snapNow = false) {
        selected_ = idx;
        if (idx >= 0) {
            indicator_.setTarget(static_cast<double>(idx));
            if (snapNow) indicator_.snap();
        }
    }
    int selected() const { return selected_; }

    void paint(const ControlContext& ctx) override {
        if (options_.empty()) return;
        const float h = 28.0f;
        const Rect track{bounds.x, bounds.y + (bounds.height - h) * 0.5f, bounds.width, h};
        const float alpha = disabled ? 0.45f : 1.0f;
        const std::uint32_t trackBg = isLightTheme(ctx.theme) ? 0xE2E8F0 : ctx.theme.surface;
        fillRounded(ctx, track, 8.0f, trackBg, alpha);
        drawRounded(ctx, track, 8.0f, ctx.theme.border, 1.0f, alpha * 0.7f);

        const float segW = track.width / static_cast<float>(options_.size());
        if (selected_ >= 0 && selected_ < static_cast<int>(options_.size())) {
            const float pos = static_cast<float>(indicator_.position());
            const Rect pill{track.x + pos * segW + 2.0f, track.y + 2.0f, segW - 4.0f, h - 4.0f};
            const std::uint32_t pillBg = isLightTheme(ctx.theme) ? 0xFFFFFF : ctx.theme.accent;
            fillRounded(ctx, pill, 6.0f, pillBg, alpha);
            if (isLightTheme(ctx.theme)) {
                drawRounded(ctx, pill, 6.0f, ctx.theme.border, 1.0f, 0.5f * alpha);
            }
        }

        for (int i = 0; i < static_cast<int>(options_.size()); ++i) {
            const Rect segRect{track.x + i * segW, track.y, segW, h};
            const bool isSel = (i == selected_);
            if (!isSel && hotIndex_ == i && !disabled) {
                fillRounded(ctx, {segRect.x + 2.0f, segRect.y + 2.0f, segW - 4.0f, h - 4.0f}, 6.0f, ctx.theme.text, 0.06f);
            }
            const std::uint32_t txtColor = isSel
                ? (isLightTheme(ctx.theme) ? ctx.theme.text : ctx.theme.surface)
                : ctx.theme.muted;
            drawText(ctx, options_[static_cast<std::size_t>(i)], segRect, ctx.smallFont, txtColor, alpha, DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        if (focused) drawFocusRing(ctx, track, 8.0f);
    }

    void onMouseMove(float x, float) override {
        hotIndex_ = indexAt(x);
    }

    void onMouseLeave() override {
        Control::onMouseLeave();
        hotIndex_ = -1;
    }

    bool onMouseDown(float x, float) override {
        if (disabled) return false;
        pressed = true;
        const int idx = indexAt(x);
        if (idx >= 0) select(idx);
        return true;
    }

    bool onKeyDown(WPARAM vk) override {
        if (disabled || options_.empty()) return false;
        if (vk == VK_LEFT) {
            select(std::max(0, (selected_ < 0 ? 0 : selected_ - 1)));
            return true;
        }
        if (vk == VK_RIGHT) {
            select(std::min(static_cast<int>(options_.size()) - 1, selected_ + 1));
            return true;
        }
        return false;
    }

    void advance(double dt, bool reducedMotion) override {
        Control::advance(dt, reducedMotion);
        indicator_.advance(dt);
        if (reducedMotion) indicator_.snap();
    }

    bool settled() const override { return Control::settled() && indicator_.settled(); }

private:
    int indexAt(float x) const {
        if (options_.empty() || bounds.width <= 0) return -1;
        const float segW = bounds.width / static_cast<float>(options_.size());
        const int idx = static_cast<int>((x - bounds.x) / segW);
        return std::clamp(idx, 0, static_cast<int>(options_.size()) - 1);
    }

    void select(int idx) {
        if (idx == selected_) return;
        selected_ = idx;
        indicator_.setTarget(static_cast<double>(idx));
        if (onChange_) onChange_(selected_);
    }

    std::vector<std::wstring> options_;
    int selected_ = 0;
    int hotIndex_ = -1;
    Callback onChange_;
    Spring indicator_;
};

} // namespace island::ui
