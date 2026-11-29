#pragma once
#include "ui/Navigation.hpp"
#include <optional>

namespace island {
enum class VisibilityState { IdleHidden,Revealing,Visible,Hiding,FullscreenSuppressed };
struct VisibilityInput { bool activity=false,interaction=false,fullscreen=false,hideIdle=true,reduced=false; };
class IdleVisibility {
public:
    VisibilityState state() const {return state_;}
    double opacity(double now) const {return fade_.value(now);}
    bool hidden() const {return state_==VisibilityState::IdleHidden || state_==VisibilityState::FullscreenSuppressed;}
    bool moving(double now) const {return fade_.moving(now);}
    bool sensorEnabled() const {return state_!=VisibilityState::FullscreenSuppressed;}
    std::optional<double> deadline() const {return idleAt_;}
    void reveal(double now,bool reduced=false) {idleAt_.reset();start(true,now,reduced);}
    void update(double now,VisibilityInput input) {
        if(!std::isfinite(now)) return;
        if(input.fullscreen) {state_=VisibilityState::FullscreenSuppressed;fade_={0,0,now,0};idleAt_.reset();return;}
        if(state_==VisibilityState::FullscreenSuppressed) state_=VisibilityState::IdleHidden;
        if(input.reduced && fade_.moving(now)) {fade_={fade_.to,fade_.to,now,0};}
        if(!fade_.moving(now)) {
            if(state_==VisibilityState::Revealing) state_=VisibilityState::Visible;
            if(state_==VisibilityState::Hiding) state_=VisibilityState::IdleHidden;
        }
        if(input.activity || input.interaction || !input.hideIdle) {
            idleAt_.reset();
            if(state_==VisibilityState::IdleHidden || state_==VisibilityState::Hiding) start(true,now,input.reduced);
        } else if(state_==VisibilityState::Visible || state_==VisibilityState::Revealing) {
            if(!idleAt_) idleAt_=now+.600;
            if(now+1e-9>=*idleAt_) {idleAt_.reset();start(false,now,input.reduced);}
        }
    }
private:
    void start(bool show,double now,bool reduced) {
        fade_.retarget(show?1:0,now,reduced?0:.180);
        state_=reduced?(show?VisibilityState::Visible:VisibilityState::IdleHidden):(show?VisibilityState::Revealing:VisibilityState::Hiding);
    }
    EaseValue fade_{};
    VisibilityState state_=VisibilityState::IdleHidden;
    std::optional<double> idleAt_;
};
struct SensorGeometry { int x,y,width,height; };
inline SensorGeometry sensorGeometry(int left,int top,int width,double scale) {
    const int w=int(std::lround(160*scale)),h=std::max(1,int(std::lround(8*scale)));
    return {left+(width-w)/2,top,w,h};
}
}
