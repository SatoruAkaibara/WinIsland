#include "ui/LiveActivity.hpp"
#include "ui/ActivityPresentation.hpp"
#include "ui/IslandMotion.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>

int main() {
    using namespace island;
    int checks=0;
    const auto require=[&](bool ok,const char* message) { ++checks; if(!ok) throw std::runtime_error(message); };
    try {
        for(auto preset:{smooth,standard,bouncy,snappy,SpringPreset{600,10}}) {
            for(int hz:{30,60,144,360}) {
                IslandMotion motion;
                const auto expanded=resolve({false,false,true,true,true});
                const auto dual=resolve({false,false,false,true,true});
                const auto initial=motion.geometry();
                motion.retarget(expanded,preset,false);
                require(motion.geometry().main.width==initial.main.width,"retarget jumped the shell");
                require(motion.expandedOpacity()==0 && motion.compactOpacity()==1,"content appeared before opening");
                for(int i=0;i<hz*4;++i) {
                    // Reverse twice before settling, including a notification interruption.
                    if(i==hz/5 || i==hz/2 || i==hz) {
                        const auto before=motion.geometry(); const auto art=motion.artwork();
                        const float alpha=motion.expandedOpacity();
                        motion.retarget(i==hz/5?dual:i==hz/2?resolve({true,false,false,true,true}):expanded,preset,false);
                        const auto after=motion.geometry(); const auto nextArt=motion.artwork();
                        require(before.main.x==after.main.x && before.main.height==after.main.height && before.bubble.width==after.bubble.width,"interruption reset geometry");
                        require(art.x==nextArt.x && art.width==nextArt.width && alpha==motion.expandedOpacity(),"interruption reset content/artwork");
                    }
                    motion.advance(1.0/hz,false);
                    const auto g=motion.geometry(); const auto art=motion.artwork();
                    require(g.main.x>=6 && g.main.x+g.main.width<=474.01f && g.main.y+g.main.height<=196,"morph escaped host");
                    require(g.bubble.width==0 || g.bubble.x+g.bubble.width<=474.01f,"satellite escaped host");
                    const float right=g.bubble.width>0?g.bubble.x+g.bubble.width:g.main.x+g.main.width;
                    require(std::abs((g.main.x+right)/2-240)<.001f,"morph lost monitor centering");
                    require(art.width>=18 && art.width<=52.01f && art.x>=g.main.x && art.x+art.width<=g.main.x+g.main.width,"artwork escaped shell horizontally");
                    require(motion.expandedOpacity()>=0 && motion.expandedOpacity()<=1 && motion.compactOpacity()>=0 && motion.compactOpacity()<=1,"invalid content opacity");
                }
                require(!motion.moving(),"interrupted shell did not settle");
                const auto art=motion.artwork();
                require(art.x==42 && art.y==42 && art.width==52,"expanded art endpoint wrong");
                require(motion.expandedOpacity()==1 && motion.compactOpacity()==0,"expanded content did not finish");
                motion.retarget(dual,preset,true);
                require(!motion.moving() && motion.geometry().bubble.width==36,"reduced motion did not apply immediately");
                require(motion.expandedOpacity()==0 && motion.compactOpacity()==1,"reduced motion left hidden content active");
                require(motion.geometry().bubble.x-motion.geometry().main.x-motion.geometry().main.width==8,"satellite final gap wrong");
                motion.retarget(expanded,preset,false); motion.advance(.08,false);
                motion.advance(.001,true);
                require(!motion.moving() && motion.geometry().main.height==175,"enabling reduced motion failed midflight");
                motion.retarget(resolve({}),preset,false); motion.advance(120,false);
                require(!motion.moving() && motion.geometry().main.width==126,"resume after long pause did not settle");
            }
        }
        IslandMotion whole,partitioned;
        whole.retarget(resolve({false,false,true}),standard,false);
        partitioned.retarget(resolve({false,false,true}),standard,false);
        whole.advance(.12,false);
        for(int i=0;i<36;++i) partitioned.advance(.12/36,false);
        require(std::abs(whole.geometry().main.height-partitioned.geometry().main.height)<.001f,"shell depends on refresh rate");
        NotificationQueue noticeQueue;
        noticeQueue.push({7,L"App",L"Title",L"Body",L"App!Id"},0);
        NotificationMotion noticeMotion;
        noticeMotion.present(noticeQueue.current(),true,true,false);
        require(noticeMotion.notice() && !noticeMotion.interactive(),"notification became clickable before appearing");
        noticeMotion.advance(2,false);
        require(noticeMotion.interactive() && noticeMotion.opacity()==1 && !noticeMotion.moving(),"notification did not settle");
        noticeQueue.dismiss(0);
        noticeMotion.present(noticeQueue.current(),false,true,false);
        require(noticeMotion.notice() && noticeMotion.notice()->id==7 && !noticeMotion.interactive(),"outgoing notice retained actions or lost its fade");
        noticeMotion.advance(.06,false);
        const float outgoingOpacity=noticeMotion.opacity();
        noticeQueue.push({8,L"New app",L"New title",L"New body",L"New!Id"},0);
        noticeMotion.present(noticeQueue.current(),true,true,false);
        require(noticeMotion.notice()->id==8 && noticeMotion.opacity()==outgoingOpacity,"replacement notice reset its fade or identity");
        noticeMotion.present(noticeQueue.current(),false,true,false);
        require(!noticeMotion.interactive(),"clipboard preemption retained notification actions");
        noticeMotion.advance(3,false);
        require(!noticeMotion.notice() && !noticeMotion.moving(),"outgoing text stayed cached after fading");
        noticeMotion.present(noticeQueue.current(),true,true,true);
        require(noticeMotion.interactive() && !noticeMotion.moving(),"reduced-motion notice did not appear immediately");
        noticeMotion.present(noticeQueue.current(),true,false,false);
        require(!noticeMotion.notice() && !noticeMotion.interactive() && !noticeMotion.moving(),"opt-out/revocation retained notification text");
        ActivityState dual{false,false,false,true,true};
        require(activityTab(dual,false)==0 && activityTab(dual,true)==1,"media/timer routing reversed");
        require(activityTab({false,false,false,false,true},false)==1,"timer-only routing broken");
        require(activityTab({},false)==-1,"idle navigation replaced the chosen module");
        require(resolve({true,true,true,true,true,true}).view==View::ClipboardPulse,"copy confirmation did not preempt alert");
        require(resolve({true,false,true,true,true,true}).view==View::Notification,"notification did not preempt status/media");
        require(resolve({false,false,false,true,true,true}).view==View::SystemStatus,"system event feedback did not preempt persistence");
        require(mediaSeekFraction(mediaSeekTrack.x)==0 && mediaSeekFraction(mediaSeekTrack.x+mediaSeekTrack.width)==1,"seek endpoints differ from drawn track");
        require(mediaSeekFraction(-100)==0 && mediaSeekFraction(1000)==1,"scrub escaped the track");
        require(mediaSeekFraction(std::numeric_limits<float>::quiet_NaN())==0,"nonfinite seek accepted");
        SystemStatus status;
        require(!status.observeMute(false,0) && !status.active(),"startup generated a mute notification");
        require(status.observeMute(true,1) && status.kind()==StatusKind::Muted,"mute change lost");
        require(!status.observeMute(true,1.1),"volume-only event repeated the mute pulse");
        require(status.expire(3) && !status.active(),"status pulse failed to expire");
        require(status.observeMute(false,4) && status.kind()==StatusKind::Unmuted,"unmute change lost");
        SystemStatus battery;
        require(!battery.observePower(true,true,75,0),"startup generated a charging notification");
        require(!battery.observePower(false,true,75,1) && battery.observePower(true,true,75,2),"plug-in transition lost");
        require(battery.kind()==StatusKind::Charging && battery.percent()==75,"charging data was changed");
        SystemStatus desktop;
        desktop.observePower(false,false,255,0);
        require(!desktop.observePower(true,false,255,1) && !desktop.active(),"desktop invented a battery");
        for(int hz:{30,60,144,360}) {
            LiveWaveform wave;
            require(!wave.moving(),"silent meter woke rendering");
            wave.sample(.0001f); wave.advance(1.0/hz);
            require(!wave.moving(),"noise floor animated bars");
            wave.sample(1);
            for(int i=0;i<hz;++i) {
                wave.advance(1.0/hz);
                for(float h:wave.heights(i*1.0/hz)) require(h>=3 && h<=18,"bar escaped visual bounds");
            }
            require(wave.heights(1)[2]>3,"real peak did not animate");
            wave.sample(0);
            for(int i=0;i<2*hz;++i) wave.advance(1.0/hz);
            require(!wave.moving(),"silence did not suspend visual animation");
            for(float h:wave.heights(5)) require(h==3,"paused bars did not become dots");
            wave.sample(std::numeric_limits<float>::quiet_NaN()); wave.advance(.1);
            require(!wave.moving(),"invalid meter value propagated");
        }
        require(marqueeOffset(0,100)==0 && marqueeOffset(-5,10)==0,"short title scrolled");
        require(marqueeOffset(120,.9)==0,"initial reading pause missing");
        require(marqueeOffset(120,6.3)==120,"end reading pause missing");
        float last=0;
        for(int i=0;i<6000;++i) {
            const auto offset=marqueeOffset(120,i*.01);
            require(offset>=0 && offset<=120,"marquee escaped bounds");
            require(std::abs(offset-last)<=.241f,"marquee jumped at loop seam"); last=offset;
        }
        require(smoothProgress(.08,.12,.18)==0 && smoothProgress(.3,.12,.18)==1,"content timing not clamped");
        require(hexSwatch(L"#f80")==0xFF8800u && hexSwatch(L"#5EEaD4")==0x5EEAD4u,"hex color parsing changed content");
        require(!hexSwatch(L"#GG0000") && !hexSwatch(L"#12345678") && !hexSwatch(L"plain text") && !hexSwatch(L""),"non-colors were shown as swatches");
    } catch(const std::exception& error) { std::cerr<<"FAIL: "<<error.what()<<'\n'; return 1; }
    std::cout<<"PASS: "<<checks<<" checks across interruptible motion, notice fades, centering, artwork, audio and marquee.\n";
}
