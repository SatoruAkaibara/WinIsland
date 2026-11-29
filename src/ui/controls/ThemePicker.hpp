#pragma once
#include <algorithm>
#include <functional>
#include "ui/controls/Control.hpp"

namespace island::ui {

/// Visual 5-swatch theme selector (Obsidian / Graphite / Slate / Nord / Porcelain).
class ThemePicker : public Control {
public:
    using Callback = std::function<void(int)>;

    ThemePicker(int initial, Callback onChange)
        : selected_(initial), onChange_(std::move(onChange)) {}

    void setSelected(int idx) { selected_ = std::clamp(idx, 0, static_cast<int>(themes.size()) - 1); }
    int selected() const { return selected_; }

    void paint(const ControlContext& ctx) override {
        const int count = static_cast<int>(themes.size());
        const float slotW = bounds.width / static_cast<float>(count);
        const float swatchSize = 26.0f;

        for (int i = 0; i < count; ++i) {
            const auto& th = themes[static_cast<std::size_t>(i)];
            const float cx = bounds.x + i * slotW + slotW * 0.5f;
            const float cy = bounds.y + 18.0f;
            const Rect circle{cx - swatchSize * 0.5f, cy - swatchSize * 0.5f, swatchSize, swatchSize};

            const bool isSel = (i == selected_);
            if (isSel) {
                drawRounded(ctx, {circle.x - 3.5f, circle.y - 3.5f, swatchSize + 7.0f, swatchSize + 7.0f},
                    (swatchSize + 7.0f) * 0.5f, ctx.theme.accent, 2.0f);
            } else if (hotIndex_ == i) {
                drawRounded(ctx, {circle.x - 2.5f, circle.y - 2.5f, swatchSize + 5.0f, swatchSize + 5.0f},
                    (swatchSize + 5.0f) * 0.5f, ctx.theme.muted, 1.25f, 0.7f);
            }

            fillRounded(ctx, circle, swatchSize * 0.5f, th.surface);
            drawRounded(ctx, circle, swatchSize * 0.5f, th.border, 1.0f);

            // Inner accent dot
            const float dot = 8.0f;
            fillRounded(ctx, {cx - dot * 0.5f, cy - dot * 0.5f, dot, dot}, dot * 0.5f, th.accent);

            // Label underneath
            drawText(ctx, th.name, {bounds.x + i * slotW, cy + swatchSize * 0.5f + 5.0f, slotW, 18.0f},
                ctx.smallFont, isSel ? ctx.theme.text : ctx.theme.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        if (focused) drawFocusRing(ctx, bounds, 8.0f);
    }

    void onMouseMove(float x, float) override { hotIndex_ = indexAt(x); }
    void onMouseLeave() override { Control::onMouseLeave(); hotIndex_ = -1; }

    bool onMouseDown(float x, float) override {
        if (disabled) return false;
        pressed = true;
        const int idx = indexAt(x);
        if (idx >= 0 && idx != selected_) {
            selected_ = idx;
            if (onChange_) onChange_(selected_);
        }
        return true;
    }

    bool onKeyDown(WPARAM vk) override {
        if (disabled) return false;
        if (vk == VK_LEFT && selected_ > 0) {
            --selected_;
            if (onChange_) onChange_(selected_);
            return true;
        }
        if (vk == VK_RIGHT && selected_ < static_cast<int>(themes.size()) - 1) {
            ++selected_;
            if (onChange_) onChange_(selected_);
            return true;
        }
        return false;
    }

private:
    int indexAt(float x) const {
        if (bounds.width <= 0) return -1;
        const float slotW = bounds.width / static_cast<float>(themes.size());
        return std::clamp(static_cast<int>((x - bounds.x) / slotW), 0, static_cast<int>(themes.size()) - 1);
    }

    int selected_ = 0;
    int hotIndex_ = -1;
    Callback onChange_;
};

} // namespace island::ui
