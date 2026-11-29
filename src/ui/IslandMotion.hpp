#pragma once
#include "core/Spring.hpp"
#include "core/StateArbiter.hpp"
#include "modules/NotificationQueue.hpp"
#include <optional>

namespace island {
inline float motionRange(float value, float from, float to) {
    const float p = std::clamp((value-from)/(to-from),0.f,1.f);
    return p*p*(3.f-2.f*p);
}

// One interruptible shell drives the silhouette, content and shared artwork.
// No completion callbacks or elapsed-time fades can outlive a newer activity.
class IslandMotion {
public:
    void retarget(Layout layout, SpringPreset preset, bool reduced) {
        const bool opening = layout.height > height_.target() ||
            (layout.height == height_.target() && layout.width > width_.target());
        // A little give on opening; a controlled return on collapse. Custom
        // stiffness still controls speed, with a floor on damping for readability.
        preset.damping = std::max(preset.damping,(opening?1.65:2.0)*std::sqrt(preset.stiffness));
        width_.setPreset(preset); height_.setPreset(preset);
        bubble_.setPreset(preset); separation_.setPreset(preset);
        width_.setTarget(layout.width); height_.setTarget(layout.height);
        bubble_.setTarget(layout.bubble);
        separation_.setTarget(layout.bubble>0?1000:0);
        if(reduced) snap();
    }
    void advance(double dt, bool reduced) {
        if(reduced) { snap(); return; }
        width_.advance(dt); height_.advance(dt); bubble_.advance(dt); separation_.advance(dt);
    }
    void snap() { width_.snap(); height_.snap(); bubble_.snap(); separation_.snap(); }
    bool moving() const { return !width_.settled() || !height_.settled() || !bubble_.settled() || !separation_.settled(); }
    LiveGeometry geometry() const {
        return liveGeometry(static_cast<float>(width_.position()),static_cast<float>(height_.position()),
            static_cast<float>(bubble_.position()),motionRange(static_cast<float>(separation_.position()/1000),.15f,1.f));
    }
    float expansion() const { return motionRange(geometry().main.height,36.f,175.f); }
    float expandedOpacity() const { return motionRange(expansion(),.20f,.88f); }
    float compactOpacity() const { return 1.f-motionRange(expansion(),0.f,.22f); }
    float notificationOpacity() const { return 1.f-motionRange(std::abs(geometry().main.height-76.f),0.f,38.f); }
    Rect artwork(float compactScale=1.f) const {
        const auto r=geometry().main;
        const float size=22.f*compactScale;
        const Rect compact{r.x+19.f-size/2,r.y+(r.height-size)/2,size,size};
        const float p=expansion();
        return {compact.x+(r.x+22.f-compact.x)*p,compact.y+(r.y+38.f-compact.y)*p,
            size+(52.f-size)*p,size+(52.f-size)*p};
    }
private:
    Spring width_{126},height_{32},bubble_{0},separation_{0};
};

// Retain only the last bounded queue item for its outgoing fade. It cannot
// receive actions after removal/preemption, and opting out clears it immediately.
class NotificationMotion {
public:
    void present(const NotificationNotice* notice,bool visible,bool enabled,bool reduced) {
        active_=enabled && visible && notice;
        if(active_) notice_=*notice;
        presence_.setTarget(active_?1000:0);
        if(!enabled || reduced) presence_.snap();
        clearIfHidden();
    }
    void advance(double dt,bool reduced) {
        if(reduced) presence_.snap(); else presence_.advance(dt);
        clearIfHidden();
    }
    bool moving() const { return !presence_.settled(); }
    float opacity() const { return static_cast<float>(presence_.position()/1000); }
    bool interactive() const { return active_ && opacity()>=.98f; }
    const NotificationNotice* notice() const { return notice_?&*notice_:nullptr; }
private:
    void clearIfHidden() { if(!active_ && presence_.settled()) notice_.reset(); }
    std::optional<NotificationNotice> notice_;
    Spring presence_{0,smooth};
    bool active_=false;
};
}
