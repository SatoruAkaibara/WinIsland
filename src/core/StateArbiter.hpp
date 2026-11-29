#pragma once
#include <algorithm>

namespace island {
enum class View { Notification, ClipboardPulse, Expanded, DualActivity, SingleActivity, Idle, SystemStatus };
struct ActivityState { bool notification = false, clipboardPulse = false, expanded = false, media = false, timer = false, statusPulse = false; };
struct Layout { View view; double width, height, bubble; };
inline Layout resolve(const ActivityState& s) {
    if (s.clipboardPulse) return {View::ClipboardPulse, 210, 36, 0};
    if (s.notification) return {View::Notification, 380, 76, 0};
    if (s.statusPulse) return {View::SystemStatus, 230, 38, 0};
    if (s.expanded) return {View::Expanded, 440, 175, 0};
    if (s.media && s.timer) return {View::DualActivity, 220, 36, 36};
    if (s.media || s.timer) return {View::SingleActivity, 210, 36, 0};
    return {View::Idle, 126, 32, 0};
}
struct Rect {
    float x, y, width, height;
    bool contains(float px, float py) const { return px >= x && px < x + width && py >= y && py < y + height; }
};
// Matches the rounded silhouette; the OS window region also excludes all other pixels.
inline bool hitRounded(Rect r, float radius, float x, float y) {
    if (!r.contains(x, y)) return false;
    radius = std::clamp(radius, 0.f, std::min(r.width, r.height) / 2);
    const float cx = std::clamp(x, r.x + radius, r.x + r.width - radius);
    const float cy = std::clamp(y, r.y + radius, r.y + r.height - radius);
    return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= radius * radius;
}
struct LiveGeometry { Rect main,bubble; };
inline LiveGeometry liveGeometry(float width,float height,float bubbleSize,float separation=-1.f) {
    const float bubble=bubbleSize>.5f?std::clamp(bubbleSize,0.f,42.f):0.f;
    const float gap=bubble?8.f*(separation<0?std::min(bubble/36.f,1.f):std::clamp(separation,0.f,1.f)):0.f;
    const float w=std::clamp(width,32.f,468.f-bubble-gap),h=std::clamp(height,28.f,192.f);
    const float left=(480-w-bubble-gap)/2;
    return {{left,4,w,h},{left+w+gap,4+(h-bubble)/2,bubble,bubble}};
}
}
