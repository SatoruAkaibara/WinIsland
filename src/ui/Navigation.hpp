#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace island {
struct EaseValue {
    double from=0,to=0,at=0,duration=0;
    double value(double now) const {
        if(duration<=0) return to;
        const double p=std::clamp((now-at)/duration,0.0,1.0);
        return from+(to-from)*(1-std::pow(1-p,3));
    }
    void retarget(double target,double now,double seconds) { from=value(now);to=target;at=now;duration=seconds; }
    bool moving(double now) const { return duration>0 && now<at+duration && from!=to; }
};
struct PanelFrame { float opacity=0,y=8; };
class FeatureTransitions {
public:
    FeatureTransitions() { opacity_[0].from=opacity_[0].to=1; offset_[0].from=offset_[0].to=0; }
    int selected() const { return selected_; }
    void select(int tab,double now,bool reduced=false) {
        tab=(tab%4+4)%4;
        if(tab==selected_) return;
        for(int i=0;i<4;++i) {
            const bool incoming=i==tab;
            if(incoming && opacity_[i].value(now)<=.00001) offset_[i]={8,8,now,0};
            opacity_[i].retarget(incoming?1:0,now,reduced?0:incoming?.250:.120);
            offset_[i].retarget(incoming?0:offset_[i].value(now),now,reduced?0:.250);
        }
        selected_=tab;readyAt_=now+(reduced?0:.250);
    }
    void reduce(double now) {
        for(int i=0;i<4;++i) { opacity_[i]={double(i==selected_),double(i==selected_),now,0};offset_[i]={0,0,now,0}; }
        readyAt_=now;
    }
    PanelFrame frame(int tab,double now) const { return {float(opacity_[tab].value(now)),float(offset_[tab].value(now))}; }
    bool ready(double now) const { return now+1e-9>=readyAt_; }
    bool moving(double now) const { for(const auto& a:opacity_) if(a.moving(now)) return true;return false; }
private:
    std::array<EaseValue,4> opacity_{},offset_{{{0,0,0,0},{8,8,0,0},{8,8,0,0},{8,8,0,0}}};
    int selected_=0;
    double readyAt_=0;
};
enum class WheelRoute { Features,Clipboard,Pins,Shelf,Suppressed };
inline WheelRoute wheelRoute(bool expanded,int panel,bool shelf,bool blocked,float x,float y) {
    if(blocked) return WheelRoute::Suppressed;
    if(expanded && x>=38 && x<=430 && y>=72 && y<178) {
        if(panel==2) return WheelRoute::Clipboard;
        if(panel==3) return shelf?WheelRoute::Shelf:WheelRoute::Pins;
    }
    return WheelRoute::Features;
}
class WheelAccumulator {
public:
    void clear() { residual_=0;direction_=0;known_=false; }
    int consume(int delta,WheelRoute route,double now) {
        if(!std::isfinite(now) || route==WheelRoute::Suppressed) {clear();return 0;}
        const int direction=(delta>0)-(delta<0);
        if(!known_ || route!=route_ || now-last_>=.400 || now<last_ || (direction && direction!=direction_)) residual_=0;
        known_=true;route_=route;last_=now;
        if(direction) direction_=direction;
        residual_+=std::clamp(delta,-32768,32767);
        const int steps=residual_/120;residual_%=120;
        return -steps; // Windows positive delta is up/previous.
    }
    static int feature(int current,int steps) { return ((current+steps)%4+4)%4; }
    static int page(int current,int steps,int count) { return std::clamp(current+steps,0,std::max(0,count-1)); }
private:
    WheelRoute route_=WheelRoute::Features;
    int residual_=0,direction_=0;
    double last_=0;
    bool known_=false;
};
}
