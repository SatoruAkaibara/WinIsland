#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace island {
struct SessionPlayback { std::uint64_t id=0;bool playing=false,paused=true; };
enum class SelectionMode { Automatic,Manual };
class MediaSelection {
public:
    static constexpr std::size_t capacity=8;
    std::uint64_t selected() const {return selected_;}
    SelectionMode mode() const {return mode_;}
    bool anyPlaying() const {return std::any_of(items_.begin(),items_.end(),[](const auto& s){return s.playing;});}
    void manual(std::uint64_t id) {if(find(id)) {selected_=id;mode_=SelectionMode::Manual;}}
    void update(std::vector<SessionPlayback> sessions,std::uint64_t system) {
        if(sessions.size()>capacity) sessions.resize(capacity);
        std::vector<Item> next;next.reserve(sessions.size());
        bool otherStarted=false;const auto* old=find(selected_);const bool wasPlaying=old && old->playing;
        ++epoch_;
        for(const auto& s:sessions) {
            if(!s.id || std::any_of(next.begin(),next.end(),[&](const auto& n){return n.id==s.id;})) continue;
            const auto* before=find(s.id);
            const bool started=before && !before->playing && s.playing;
            if(started && s.id!=selected_) otherStarted=true;
            next.push_back({s.id,s.playing,s.paused,started?epoch_:before?before->started:0});
        }
        items_=std::move(next);
        const auto* current=find(selected_);
        if(mode_==SelectionMode::Manual && (!current || otherStarted || (wasPlaying && !current->playing && anyPlaying()))) mode_=SelectionMode::Automatic;
        if(mode_==SelectionMode::Manual) return;
        if(const auto* preferred=find(system);preferred && preferred->playing) {selected_=system;return;}
        if(current && current->playing) return;
        const Item* recent=nullptr;
        for(const auto& i:items_) if(i.playing && (!recent || i.started>recent->started || (i.started==recent->started && i.id<recent->id))) recent=&i;
        if(recent) {selected_=recent->id;return;}
        if(current && current->paused) return;
        if(const auto* preferred=find(system);preferred && preferred->paused) {selected_=system;return;}
        for(const auto& item:items_) if(item.paused) {selected_=item.id;return;}
        if(current) return;
        selected_=find(system)?system:items_.empty()?0:items_.front().id;
    }
private:
    struct Item {std::uint64_t id;bool playing,paused;std::uint64_t started;};
    const Item* find(std::uint64_t id) const {const auto i=std::find_if(items_.begin(),items_.end(),[&](const auto& s){return s.id==id;});return i==items_.end()?nullptr:&*i;}
    std::vector<Item> items_;
    std::uint64_t selected_=0,epoch_=0;
    SelectionMode mode_=SelectionMode::Automatic;
};
}
