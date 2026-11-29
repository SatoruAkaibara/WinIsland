#include "modules/MediaState.hpp"
#include "core/StateArbiter.hpp"
#include "core/Spring.hpp"
#include <iostream>
#include <limits>

namespace {
int checks=0;
void require(bool condition,const char* text) { ++checks; if(!condition) throw std::runtime_error(text); }
void timelines() {
    using namespace island;
    MediaTimeline t{10,310,40,20,290,1,100,true,true};
    require(t.valid() && t.canSeek(),"valid seekable timeline rejected");
    require(t.positionAt(110)==50 && std::abs(t.progress(110)-40.0/300)<1e-12,"media progress extrapolation wrong");
    require(t.positionAt(90)==40,"backward clock extrapolated backwards");
    require(t.positionAt(10000)==310,"progress escaped track bounds");
    t.playing=false; require(t.positionAt(200)==40,"paused media progressed");
    t.playing=true; t.rate=2; require(t.positionAt(110)==60,"playback rate ignored");
    t.rate=0; require(t.positionAt(std::numeric_limits<double>::max())==40,"zero-rate media produced nonfinite progress");
    t.rate=1;
    require(t.seekPosition(-1)==20 && t.seekPosition(2)==290,"provider seek bounds ignored");
    require(t.seekPosition(.5)==160,"seek fraction ignored nonzero start time");
    t.seekEnabled=false; require(!t.canSeek() && t.seekPosition(.5)==40,"disabled seeking accepted");
    t.seekEnabled=true; t.maxSeek=9; require(!t.canSeek(),"inverted seek range accepted");
    t.maxSeek=290; t.end=t.start; require(!t.valid() && t.progress(100)==0 && !t.canSeek(),"zero-duration/live media allowed scrubbing");
    t.end=310; t.position=std::numeric_limits<double>::quiet_NaN(); require(!t.valid(),"NaN position accepted");
    t.position=0; t.rate=std::numeric_limits<double>::infinity(); require(!t.valid(),"invalid playback rate accepted");
    require(mediaTime(0)==L"0:00" && mediaTime(65)==L"1:05" && mediaTime(3601)==L"1:00:01","time formatting wrong");
    require(mediaTime(-1)==L"--:--","negative media time formatted as a huge value");
    require(mediaTicks(123.5)==1235000000,"seek seconds-to-ticks conversion wrong");
    require(mediaTicks(std::numeric_limits<double>::max())>0 && mediaTicks(-std::numeric_limits<double>::max())<0,"seek overflow was not clamped");
    require(mediaTicks(std::numeric_limits<double>::quiet_NaN())==0,"nonfinite seek conversion accepted");
}
void colors() {
    using namespace island;
    const std::vector<std::uint8_t> pixels{
        0,0,0,255, 255,255,255,255, 0,0,0,0,
        20,40,200,255, 22,42,202,255, 180,10,10,255
    };
    require(dominantColor(pixels)==0xC92915,"art accent did not follow the dominant color bucket");
    const std::vector<std::uint8_t> alpha{10,20,100,128};
    const auto color=dominantColor(alpha); require(((color>>16)&255)>190,"premultiplied art was not unpremultiplied");
    require(dominantColor({})==0xA1A1AA,"empty art fallback wrong");
    const std::vector<std::uint8_t> invisible{0,0,0,0,255,255,255,255};
    require(dominantColor(invisible,0x123456)==0x123456,"border-only art ignored fallback");
    require(dominantColor(std::span<const std::uint8_t>(pixels.data(),3))==0xA1A1AA,"partial pixel was read");
    require(vibrantColor(pixels)==0xC92915,"vibrant accent lost the repeated chromatic color");
    require(vibrantColor(invisible,0x123456)==0x123456,"neutral art did not use the safe accent fallback");
}
void splitGeometry() {
    using namespace island;
    const auto dual=liveGeometry(220,36,36);
    require(dual.main.width==220 && dual.bubble.width==36,"dual dimensions wrong");
    require(dual.bubble.x-dual.main.x-dual.main.width==8,"bubble gap wrong");
    require(std::abs((dual.main.x+dual.bubble.x+dual.bubble.width)/2-240)<1e-6,"combined activity not centered");
    const float gapX=dual.main.x+dual.main.width+4;
    require(!dual.main.contains(gapX,22) && !dual.bubble.contains(gapX,22),"gap intercepts input");
    const auto idle=liveGeometry(126,32,0); require(idle.bubble.width==0 && idle.main.x==177,"idle geometry shifted");
    // Exercise the actual spring values throughout both morph directions at multiple refresh rates.
    for(int rate:{30,60,144,360}) {
        Spring width(220),height(36),bubble(36); width.setTarget(440); height.setTarget(175); bubble.setTarget(0);
        for(int frame=0;frame<rate*4;++frame) {
            if(frame==rate*2) {width.setTarget(220);height.setTarget(36);bubble.setTarget(36);}
            width.advance(1.0/rate);height.advance(1.0/rate);bubble.advance(1.0/rate);
            const auto g=liveGeometry(static_cast<float>(width.position()),static_cast<float>(height.position()),static_cast<float>(bubble.position()));
            require(g.main.x>=6 && g.main.x+g.main.width<=474,"pill escaped the host during morph");
            require(g.main.y+g.main.height<=196,"pill exceeded host height");
            require(g.bubble.width==0 || g.bubble.x+g.bubble.width<=474.01f,"bubble escaped the host");
        }
        require(width.settled() && height.settled() && bubble.settled(),"split activity motion did not settle");
    }
}
}
int main() {
    try {timelines();colors();splitGeometry();}
    catch(const std::exception& e) {std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
    std::cout<<"PASS: "<<checks<<" checks across media timeline, seeking, art accents and split-activity geometry.\n";
}
