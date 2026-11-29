#include "core/Spring.hpp"
#include "core/StateArbiter.hpp"
#include "modules/Pomodoro.hpp"
#include "modules/ClipboardHistory.hpp"
#include <iostream>
#include <array>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
int checks = 0;
void require(bool condition, const char* message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}
void springs() {
    for (auto preset : {island::smooth,island::standard,island::bouncy,island::snappy,island::SpringPreset{100,20},island::SpringPreset{100,40}}) {
        for (int rate : {30,60,120,144,240,360}) {
            island::Spring spring(126,preset); spring.setTarget(440);
            double energy = preset.stiffness * 314 * 314;
            for (int frame=0; frame < rate*5; ++frame) {
                spring.advance(1.0/rate);
                const double y = spring.position()-440;
                const double next = spring.velocity()*spring.velocity()+preset.stiffness*y*y;
                require(std::isfinite(next),"spring produced a nonfinite result");
                require(next <= energy+1e-5,"damped spring gained energy");
                energy = next;
            }
            require(spring.settled(),"spring never settled");
            spring.advance(100); require(spring.position()==440 && spring.velocity()==0,"settled spring woke itself");
            spring.setTarget(126); spring.advance(120);
            require(spring.settled() && spring.position()==126,"large elapsed time failed");
        }
    }
    island::Spring a(0), b(0); a.setTarget(100); b.setTarget(100);
    a.advance(.12); for(int i=0;i<36;++i) b.advance(.12/36);
    require(std::abs(a.position()-b.position()) < 1e-9,"spring depends on display refresh rate");
    a.setTarget(-40); const double before = a.position(); a.advance(.01);
    require(a.position()!=before,"mid-flight retarget did not progress");
    const double after = a.position(); a.advance(-1); a.advance(std::numeric_limits<double>::quiet_NaN());
    require(a.position()==after,"invalid elapsed time corrupted spring");
    bool rejected = false; try { a.setPreset({0,0}); } catch(const std::invalid_argument&) { rejected=true; }
    require(rejected,"invalid spring preset accepted");
}
void priorityAndGeometry() {
    using namespace island;
    // Golden priority table in mask order: notification, pulse, expanded, media, timer.
    // Spec expectations are explicit so the test does not repeat the resolver's branching logic.
    constexpr auto N = View::Notification, C = View::ClipboardPulse, E = View::Expanded;
    constexpr auto S = View::SingleActivity, D = View::DualActivity, I = View::Idle;
    constexpr std::array<View,32> expected{
        I,N,C,C,E,N,C,C,S,N,C,C,E,N,C,C,
        S,N,C,C,E,N,C,C,D,N,C,C,E,N,C,C
    };
    for(unsigned mask=0;mask<32;++mask) {
        ActivityState s{bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),bool(mask&16)};
        const auto l=resolve(s);
        require(l.view==expected[mask],"state arbitration priority violated");
        require(l.width>0 && l.width<480 && l.height<=175,"layout exceeds canvas");
    }
    require(resolve({false,false,false,true,true}).bubble==36,"dual activity bubble missing");
    require(hitRounded({20,4,440,175},25,240,90),"center was not interactive");
    require(!hitRounded({20,4,440,175},25,20,4),"transparent rounded corner intercepted input");
    require(!hitRounded({177,4,126,32},16,20,80),"empty host canvas intercepted input");
    require(hitRounded({177,4,126,32},16,240,20),"collapsed center was not interactive");
}
void timer() {
    using namespace island;
    Pomodoro p;
    require(p.display(0)==L"25:00","timer default");
    p.setMinutes(0); require(p.durationMinutes()==1,"minimum timer bound");
    p.setMinutes(100); require(p.durationMinutes()==90,"maximum timer bound");
    p.setMinutes(25); p.start(100);
    require(p.display(100.1)==L"25:00","timer rounded down early");
    require(!p.setMinutes(1),"running timer duration changed");
    p.pause(130); require(p.remaining(900)==1470,"paused timer drifted");
    p.start(200); require(!p.tick(1669.9),"timer completed early");
    require(p.tick(1670),"timer missed completion after deadline");
    require(p.completedFocus()==1 && p.phase()==Phase::ShortBreak && !p.running(),"first focus transition wrong");
    require(!p.tick(5000),"completion fired twice");
    p.skip(); require(p.phase()==Phase::Focus && p.durationMinutes()==25,"focus preset was lost");
    for(int cycle=2;cycle<=4;++cycle) {
        p.start(10000); require(p.tick(20000),"timer failed after delayed wake");
        require(p.completedFocus()==cycle,"focus count wrong");
        require(p.phase()==(cycle==4?Phase::LongBreak:Phase::ShortBreak),"break cadence wrong");
        p.skip(); require(p.phase()==Phase::Focus,"break skip did not return to focus");
    }
    p.skip(); require(p.completedFocus()==4 && p.phase()==Phase::ShortBreak,"skipped focus incorrectly earned a long break");
    p.setMinutes(12); p.start(0); p.reset();
    require(!p.running() && p.remaining(500)==720,"reset failed");
    require(p.progress(10)==0,"reset progress wrong");
    Pomodoro configured;
    configured.configureDurations(45,7,20);
    configured.start(100); configured.pause(130);
    configured.configureDurations(45,7,20);
    require(configured.remaining(900)==2670,"unchanged settings reset a paused timer");
    configured.configureDurations(45,9,25);
    require(configured.remaining(900)==2670,"another phase's defaults reset a paused timer");
    configured.configureDurations(40,9,25);
    require(configured.remaining(900)==2400,"explicit current-phase duration change was ignored");
}
void clipboard() {
    island::ClipboardHistory history;
    require(!history.add(u""),"empty clipboard entry saved");
    require(!history.add(std::u16string(2049,u'x')),"oversized clipboard entry saved");
    require(history.add(u"hello"),"first clipboard entry rejected");
    require(!history.add(u"hello"),"duplicate latest item added");
    require(history.add(u"world") && history.add(u"hello"),"older clipboard item failed to promote");
    require(history.size()==2 && history.at(0)==u"hello","clipboard promotion wrong");
    for(int i=0;i<20;++i) history.add(std::u16string(1,static_cast<char16_t>(u'A'+i)));
    require(history.size()==15 && history.at(14)==u"F","clipboard ring bound / ordering wrong");
    require(history.add(u"\U0001F600\u4E16\u754C"),"Unicode clipboard text failed");
    require(history.at(0).size()==4,"UTF-16 surrogate pair was damaged");
    history.clear(); require(history.size()==0,"clipboard clear failed");
}
}
int main() {
    try { springs(); priorityAndGeometry(); timer(); clipboard(); }
    catch(const std::exception& error) { std::cerr << "FAIL: " << error.what() << '\n'; return 1; }
    std::cout << "PASS: " << checks << " checks across springs, state arbitration, geometry, timer, and clipboard models.\n";
}
