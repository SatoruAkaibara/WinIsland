#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>

namespace island {
// Launch identities must survive unchanged; display-text truncation/sanitization is unsafe here.
inline std::wstring notificationAppId(std::wstring_view value) {
    if(value.empty() || value.size()>128 || std::any_of(value.begin(),value.end(),[](wchar_t c){return c<32;})) return {};
    return std::wstring(value);
}
struct NotificationNotice {
    std::uint32_t id=0;
    std::wstring app,title,body;
    std::wstring appId;
};
class NotificationQueue {
public:
    static constexpr std::size_t capacity=8;
    static constexpr double duration=4.5;
    const NotificationNotice* current() const { return items_.empty()?nullptr:&items_.front(); }
    std::size_t size() const { return items_.size(); }
    double remaining() const { return remaining_; }
    bool ticking() const { return !items_.empty() && visible_ && !hovered_; }
    void push(NotificationNotice notice,double now) {
        if(!std::isfinite(now)) return;
        step(now);
        if(notice.app.size()>64) notice.app.resize(64);
        if(notice.title.size()>128) notice.title.resize(128);
        if(notice.body.size()>256) notice.body.resize(256);
        notice.appId=notificationAppId(notice.appId);
        const auto old=std::find_if(items_.begin(),items_.end(),[&](const auto& n){return n.id==notice.id;});
        if(old!=items_.end()) { const bool first=old==items_.begin(); *old=std::move(notice); if(first) remaining_=duration; return; }
        if(items_.size()==capacity) items_.erase(items_.begin()+1); // Keep the banner being read; drop oldest pending.
        const bool empty=items_.empty(); items_.push_back(std::move(notice));
        if(empty) { remaining_=duration; observedAt_=now; }
    }
    void remove(std::uint32_t id,double now) {
        if(!std::isfinite(now)) return;
        step(now);
        auto found=std::find_if(items_.begin(),items_.end(),[&](const auto& n){return n.id==id;});
        if(found==items_.end()) return;
        const bool first=found==items_.begin(); items_.erase(found);
        if(first) { remaining_=duration; observedAt_=now; }
    }
    void dismiss(double now) { if(auto item=current()) { const auto id=item->id; remove(id,now); } }
    void clear() { items_.clear(); remaining_=duration; visible_=false; hovered_=false; }
    bool step(double now) {
        if(!std::isfinite(now)) return false;
        const double effective=std::max(now,observedAt_);
        const double elapsed=effective-observedAt_; observedAt_=effective;
        if(ticking()) {
            remaining_=std::max(0.0,remaining_-elapsed);
            if(remaining_<=.000001) { items_.pop_front(); remaining_=duration; return true; }
        }
        return false;
    }
    void presentation(bool visible,bool hovered,double now) {
        if(!std::isfinite(now)) return;
        step(now); visible_=visible; hovered_=hovered;
    }
private:
    std::deque<NotificationNotice> items_;
    double remaining_=duration,observedAt_=0;
    bool visible_=false,hovered_=false;
};
}
