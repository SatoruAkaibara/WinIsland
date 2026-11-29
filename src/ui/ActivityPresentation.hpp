#pragma once
#include "core/StateArbiter.hpp"
#include <algorithm>
#include <cmath>

namespace island {
inline int activityTab(const ActivityState& state,bool satellite) {
    if(satellite && state.media && state.timer) return 1;
    return state.media?0:state.timer?1:-1;
}
inline constexpr Rect mediaSeekTrack{92,112,284,4};
inline double mediaSeekFraction(float x) {
    if(!std::isfinite(x)) return 0;
    return std::clamp(static_cast<double>((x-mediaSeekTrack.x)/mediaSeekTrack.width),0.0,1.0);
}
enum class StatusKind { None,Charging,Muted,Unmuted };
class SystemStatus {
public:
    StatusKind kind() const { return kind_; }
    bool active() const { return kind_!=StatusKind::None; }
    unsigned percent() const { return percent_; }
    bool observeMute(bool muted,double now) {
        const bool changed=muteKnown_ && muted_!=muted;
        muteKnown_=true; muted_=muted;
        if(changed) pulse(muted?StatusKind::Muted:StatusKind::Unmuted,now);
        return changed;
    }
    bool observePower(bool ac,bool hasBattery,unsigned percent,double now) {
        const bool plugged=powerKnown_ && !ac_ && ac && hasBattery;
        powerKnown_=true; ac_=ac; percent_=percent;
        if(plugged) pulse(StatusKind::Charging,now);
        return plugged;
    }
    bool expire(double now) {
        if(active() && now>=until_) { kind_=StatusKind::None; return true; }
        return false;
    }
private:
    void pulse(StatusKind kind,double now) { if(std::isfinite(now)) {kind_=kind; until_=now+1.8;} }
    StatusKind kind_=StatusKind::None;
    bool muteKnown_=false,muted_=false,powerKnown_=false,ac_=false;
    unsigned percent_=255;
    double until_=0;
};
}
