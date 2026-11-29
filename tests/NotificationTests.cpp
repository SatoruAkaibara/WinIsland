#include "modules/NotificationQueue.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
int checks=0;
void require(bool condition,const char* text) { ++checks; if(!condition) throw std::runtime_error(text); }
island::NotificationNotice item(unsigned id) {return {id,L"Mail",L"Subject",L"Body",L"Mail.App"};}
}
int main() {
    using island::NotificationQueue;
    try {
        const auto exact=std::wstring(128,L'a');
        require(island::notificationAppId(exact)==exact,"maximum-length launch identity changed");
        require(island::notificationAppId(exact+L'b').empty(),"service extraction truncated a launch identity");
        require(island::notificationAppId(std::wstring(L"Mail\0.Other",11)).empty(),"embedded NUL changed the launch target");
        require(island::notificationAppId(L"Mail\nOther").empty(),"display sanitization changed a launch identity");
        NotificationQueue q;
        q.push(item(1),10); q.push(item(2),10);
        require(q.current()->id==1 && q.size()==2,"notification order wrong");
        q.step(100); require(q.current()->id==1 && q.remaining()==4.5,"unseen banner expired");
        q.presentation(true,false,100); q.step(102);
        require(q.remaining()==2.5,"visible elapsed time not consumed");
        q.presentation(true,true,102); q.step(500);
        require(q.current()->id==1 && q.remaining()==2.5 && !q.ticking(),"hover did not pause expiry");
        q.presentation(true,false,500); q.step(502.4);
        require(q.current()->id==1,"banner expired early after hover");
        require(q.step(502.6) && q.current()->id==2 && q.remaining()==4.5,"next banner missed full display duration");
        q.presentation(false,false,503); q.step(5000);
        require(q.current()->id==2,"hidden/fullscreen banner expired");
        q.presentation(true,false,5000); q.step(5000.5);
        const auto before=q.remaining(); q.step(4990); q.step(5000.5);
        require(q.remaining()==before,"backward clock double-counted duration");
        q.remove(2,5001); require(!q.current(),"system removal did not remove banner");
        for(unsigned id=1;id<=20;++id) q.push(item(id),6000);
        require(q.size()==8 && q.current()->id==1,"burst did not preserve current banner/capacity");
        q.dismiss(6000); require(q.current()->id==14,"old pending notifications were not dropped first");
        auto replacement=item(14);replacement.title=L"Updated";q.push(replacement,6000);
        require(q.size()==7 && q.current()->title==L"Updated","duplicate notification not updated in place");
        q.clear(); require(q.size()==0 && !q.ticking(),"disable did not clear retained notifications");
        auto large=item(9);large.app=std::wstring(500,L'a');large.title=std::wstring(500,L'b');large.body=std::wstring(500,L'c');
        q.push(large,7000);
        require(q.current()->app.size()==64 && q.current()->title.size()==128 && q.current()->body.size()==256,"notification text limits failed");
        large.appId=std::wstring(129,L'a'); q.push(large,7000);
        require(q.current()->appId.empty(),"oversized app identity was truncated into a different launch target");
        q.push(item(99),std::numeric_limits<double>::quiet_NaN()); require(q.size()==1,"invalid timestamp changed queue");
        q.presentation(true,false,7000);q.step(7005); require(!q.current(),"final expiry left a stuck banner");
    } catch(const std::exception& error) {std::cerr<<"FAIL: "<<error.what()<<'\n';return 1;}
    std::cout<<"PASS: "<<checks<<" notification queue scenarios (expiry, hover, hidden state, clock changes, bursts, removal and limits).\n";
}
