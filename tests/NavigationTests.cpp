#include "ui/Navigation.hpp"
#include "ui/Visibility.hpp"
#include "modules/MediaSelection.hpp"
#include "modules/MediaState.hpp"
#include <iostream>
#include <stdexcept>

namespace {int checks=0;void check(bool ok,const char* message) {++checks;if(!ok) throw std::runtime_error(message);} }
int main() {
    using namespace island;
    try {
        FeatureTransitions panels;
        panels.select(1,0);check(panels.selected()==1 && !panels.ready(.249),"selection/entrance deadline");
        check(panels.frame(1,0).opacity==0 && panels.frame(1,0).y==8,"entrance origin");
        check(panels.frame(0,.120).opacity==0,"outgoing duration");
        const auto before=panels.frame(1,.08);panels.select(2,.08);
        check(panels.frame(1,.08).opacity==before.opacity && panels.frame(1,.08).y==before.y,"interruption jumped outgoing panel");
        const auto returning=panels.frame(1,.1);panels.select(1,.1);
        check(panels.frame(1,.1).opacity==returning.opacity && panels.frame(1,.1).y==returning.y,"returning panel reset position");
        check(panels.ready(.35) && panels.frame(1,.35).opacity==1 && panels.frame(1,.35).y==0,"entrance completion");
        for(int n=0;n<100;++n) {panels.select(n%4,1+n*.001);check(panels.selected()==n%4,"queued intermediate selection");}
        panels.reduce(2);check(panels.ready(2) && !panels.moving(2),"reduced-motion panel still moves");
        check(wheelRoute(true,2,false,false,100,90)==WheelRoute::Clipboard && wheelRoute(true,2,false,false,100,20)==WheelRoute::Features,"clipboard/header route");
        check(wheelRoute(true,3,true,false,100,90)==WheelRoute::Shelf && wheelRoute(true,3,false,false,100,90)==WheelRoute::Pins,"apps subsection route");
        check(wheelRoute(false,2,false,false,100,90)==WheelRoute::Features && wheelRoute(true,1,false,false,100,90)==WheelRoute::Features,"compact/timer route");
        check(wheelRoute(true,0,false,true,100,20)==WheelRoute::Suppressed,"busy route");
        WheelAccumulator wheel;
        check(wheel.consume(-40,WheelRoute::Features,0)==0 && wheel.consume(-40,WheelRoute::Features,.1)==0 && wheel.consume(-40,WheelRoute::Features,.2)==1,"partial wheel accumulation");
        check(WheelAccumulator::feature(3,1)==0 && WheelAccumulator::feature(0,-1)==3,"feature wrapping");
        wheel.consume(-80,WheelRoute::Features,1);check(wheel.consume(40,WheelRoute::Features,1.1)==0 && wheel.consume(80,WheelRoute::Features,1.2)==-1,"direction residue");
        wheel.consume(-80,WheelRoute::Features,2);check(wheel.consume(-40,WheelRoute::Clipboard,2.1)==0,"routing residue");
        wheel.clear();wheel.consume(-80,WheelRoute::Features,3);check(wheel.consume(-40,WheelRoute::Features,3.401)==0,"idle residue");
        check(wheel.consume(-240,WheelRoute::Suppressed,3.5)==0,"suppressed wheel navigated");
        check(WheelAccumulator::page(0,-1,4)==0 && WheelAccumulator::page(3,2,4)==3 && WheelAccumulator::page(0,1,0)==0,"list boundaries");
        IdleVisibility visibility;
        VisibilityInput idle;
        visibility.update(0,idle);check(visibility.hidden(),"idle startup displayed");
        visibility.reveal(.12);const auto alpha=visibility.opacity(.20);check(alpha>0 && alpha<1,"180ms reveal");
        auto pointer=idle;pointer.interaction=true;visibility.update(.3,pointer);check(visibility.state()==VisibilityState::Visible,"compact reveal not complete");
        visibility.update(1,idle);check(visibility.deadline() && *visibility.deadline()==1.6,"idle hold deadline");
        visibility.update(1.599,idle);check(visibility.state()==VisibilityState::Visible,"hid early");
        visibility.update(1.6,idle);check(visibility.state()==VisibilityState::Hiding && visibility.opacity(1.6)==1,"hide transition");
        auto active=idle;active.activity=true;const auto hiding=visibility.opacity(1.65);visibility.update(1.65,active);
        check(visibility.state()==VisibilityState::Revealing && visibility.opacity(1.65)==hiding,"activity arrival jumped opacity");
        visibility.update(2,active);auto full=active;full.fullscreen=true;visibility.update(2.1,full);
        check(visibility.hidden() && !visibility.sensorEnabled(),"fullscreen did not suppress sensor");
        visibility.update(2.2,idle);check(visibility.hidden(),"fullscreen exit revealed idle");
        idle.reduced=true;visibility.reveal(3,true);visibility.update(3,pointer);visibility.update(4,idle);visibility.update(4.6,idle);
        check(visibility.hidden() && visibility.opacity(4.6)==0,"reduced motion ignored deadline/final opacity");
        auto always=idle;always.hideIdle=false;visibility.update(5,always);check(!visibility.hidden() && visibility.opacity(5)==1,"idle preference off");
        for(double scale:{1.0,1.25,1.5,2.0}) for(int width:{800,1280,1920,2560,3440,3840}) for(int left:{-3840,0,2560}) {
            const auto sensor=sensorGeometry(left,-1440,width,scale);
            check(sensor.y==-1440 && sensor.width==int(std::lround(160*scale)) && sensor.height==int(std::lround(8*scale)),"sensor DPI dimensions");
            check(std::abs((sensor.x+sensor.width/2.0)-(left+width/2.0))<=.5,"sensor centering/negative coordinates");
        }
        MediaSelection selection;
        selection.update({{1,false},{2,true}},2);check(selection.selected()==2 && selection.anyPlaying(),"system playing precedence");
        selection.manual(1);selection.update({{1,false},{2,true}},2);check(selection.selected()==1 && selection.mode()==SelectionMode::Manual,"manual paused override");
        selection.update({{1,false},{2,true},{3,true}},2);check(selection.mode()==SelectionMode::Manual,"initial discovery counted as start");
        selection.update({{1,false},{2,false},{3,true}},0);check(selection.selected()==1,"ordinary update canceled manual override");
        selection.update({{1,false},{2,true},{3,true}},3);check(selection.selected()==3 && selection.mode()==SelectionMode::Automatic,"new start did not follow playing Windows current");
        selection.manual(2);selection.update({{1,false},{2,false},{3,true}},1);check(selection.selected()==3,"manual source pause failed to return automatic");
        selection.update({{1,false},{2,false},{3,true}},0);check(selection.selected()==3,"selected playing retention");
        selection.update({{1,true},{2,true}},0);check(selection.selected()==1,"simultaneous/removal deterministic choice");
        selection.update({{1,false},{2,false}},2);check(selection.selected()==1 && !selection.anyPlaying(),"paused fallback retention");
        selection.manual(1);selection.update({{2,false}},2);check(selection.selected()==2 && selection.mode()==SelectionMode::Automatic,"manual source removal");
        selection.update({},0);check(selection.selected()==0 && !selection.anyPlaying(),"empty sessions");
        selection.update({{1,true},{2,true}},2);check(selection.selected()==2,"multiple playing providers system precedence");
        selection.update({{1,true},{2,false}},0);check(selection.selected()==1,"selected playback stop");
        selection.update({{1,false},{2,false},{3,false}},0);
        selection.update({{1,false},{2,true},{3,false}},0);
        selection.update({{1,false},{2,false},{3,true}},0);check(selection.selected()==3,"most recent playback start");
        selection.update({{3,false,false},{4,false,true}},3);check(selection.selected()==4,"stopped source displaced a paused fallback");
        // Binding checks are shared by host scrubbing and asynchronous response publication.
        check(!mediaBindingMatches(1,4,2,4) && !mediaBindingMatches(2,3,2,4) && mediaBindingMatches(2,4,2,4),"stale source/track response accepted");
    } catch(const std::exception& e) {std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
    std::cout<<"PASS: "<<checks<<" navigation, visibility, monitor geometry and media-selection checks.\n";
}
