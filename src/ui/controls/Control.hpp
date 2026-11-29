#pragma once
#include <d2d1_1.h>
#include <dwrite.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include "core/Spring.hpp"
#include "core/StateArbiter.hpp"
#include "ui/Theme.hpp"

namespace island::ui {

/// Shared rendering & theme context passed to every control's paint() call.
struct ControlContext {
    ID2D1DeviceContext* dc = nullptr;
    ID2D1SolidColorBrush* brush = nullptr;
    IDWriteTextFormat* bodyFont = nullptr;
    IDWriteTextFormat* smallFont = nullptr;
    IDWriteTextFormat* titleFont = nullptr;
    IDWriteTextFormat* iconFont = nullptr;
    const Theme& theme;
    bool reducedMotion = false;
};

inline D2D1_COLOR_F toColorF(std::uint32_t rgb, float alpha = 1.0f) {
    return D2D1::ColorF(
        ((rgb >> 16) & 255) / 255.0f,
        ((rgb >> 8) & 255) / 255.0f,
        (rgb & 255) / 255.0f,
        alpha);
}

inline std::uint32_t lerpColor(std::uint32_t a, std::uint32_t b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto mix = [&](int shift) -> std::uint32_t {
        const float ca = static_cast<float>((a >> shift) & 255);
        const float cb = static_cast<float>((b >> shift) & 255);
        return static_cast<std::uint32_t>(std::lround(ca + (cb - ca) * t)) << shift;
    };
    return mix(16) | mix(8) | mix(0);
}

inline void setBrush(const ControlContext& ctx, std::uint32_t rgb, float alpha = 1.0f) {
    ctx.brush->SetColor(toColorF(rgb, alpha));
}

inline void fillRounded(const ControlContext& ctx, Rect r, float radius, std::uint32_t rgb, float alpha = 1.0f) {
    setBrush(ctx, rgb, alpha);
    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.x + r.width, r.y + r.height), radius, radius), ctx.brush);
}

inline void drawRounded(const ControlContext& ctx, Rect r, float radius, std::uint32_t rgb, float width = 1.0f, float alpha = 1.0f) {
    setBrush(ctx, rgb, alpha);
    ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.x + r.width, r.y + r.height), radius, radius), ctx.brush, width);
}

inline void drawText(const ControlContext& ctx, std::wstring_view text, Rect r, IDWriteTextFormat* font,
    std::uint32_t rgb, float alpha = 1.0f, DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING) {
    if (text.empty() || !font) return;
    setBrush(ctx, rgb, alpha);
    font->SetTextAlignment(align);
    font->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    ctx.dc->DrawText(text.data(), static_cast<UINT32>(text.size()), font,
        D2D1::RectF(r.x, r.y, r.x + r.width, r.y + r.height), ctx.brush, D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

inline void drawFocusRing(const ControlContext& ctx, Rect r, float radius) {
    drawRounded(ctx, {r.x - 2.0f, r.y - 2.0f, r.width + 4.0f, r.height + 4.0f},
        radius + 2.0f, ctx.theme.accent, 1.75f, 0.85f);
}

/// Returns true if the theme is light (e.g. Porcelain) so controls can adapt contrast.
inline bool isLightTheme(const Theme& t) {
    const int r = (t.surface >> 16) & 255;
    const int g = (t.surface >> 8) & 255;
    const int b = t.surface & 255;
    return (r * 299 + g * 587 + b * 114) > 128000;
}

/// Base class for all custom Direct2D settings controls.
class Control {
public:
    Rect bounds{};
    bool hovered = false;
    bool focused = false;
    bool disabled = false;
    bool pressed = false;
    Spring hoverAlpha{0.0, snappy};

    virtual ~Control() = default;
    virtual void paint(const ControlContext& ctx) = 0;
    virtual bool hitTest(float x, float y) const { return !disabled && bounds.contains(x, y); }
    virtual void onMouseEnter() { hovered = true; hoverAlpha.setTarget(1.0); }
    virtual void onMouseLeave() { hovered = false; pressed = false; hoverAlpha.setTarget(0.0); }
    virtual bool onMouseDown(float, float) { if (disabled) return false; pressed = true; return true; }
    virtual void onMouseMove(float, float) {}
    virtual void onMouseUp(float, float) { pressed = false; }
    virtual bool onKeyDown(WPARAM) { return false; }
    virtual bool onChar(wchar_t) { return false; }
    virtual void advance(double dt, bool reducedMotion) {
        hoverAlpha.advance(dt);
        if (reducedMotion) hoverAlpha.snap();
    }
    virtual bool settled() const { return hoverAlpha.settled(); }
};

} // namespace island::ui
