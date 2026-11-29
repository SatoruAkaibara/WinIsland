#include "MediaService.hpp"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#include <atomic>
#include <mutex>
#include <chrono>
#include <limits>
#include <shlobj.h>
#include <wrl/client.h>

namespace island {
namespace {
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Media::Control;
using namespace winrt::Windows::Storage::Streams;
using Manager=GlobalSystemMediaTransportControlsSessionManager;
using Session=GlobalSystemMediaTransportControlsSession;
using Properties=GlobalSystemMediaTransportControlsSessionMediaProperties;
constexpr unsigned listDirty=1,currentDirty=2,playbackDirty=4,timelineDirty=8,metadataDirty=16,contentDirty=32;
constexpr std::uint64_t maxArtBytes=1024*1024;
double steadyNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
std::wstring bounded(const winrt::hstring& value,std::size_t limit=256) {
    std::wstring out(value.data(),std::min<std::size_t>(value.size(),limit));
    if(!out.empty() && out.back()>=0xD800 && out.back()<=0xDBFF) out.pop_back();
    for(auto& c:out) if(c<32) c=L' ';
    return out;
}
std::wstring playerName(const std::wstring& id) {
    // Resolve installed app display names once per binding, not while drawing.
    if(id.find(L'!')!=std::wstring::npos) {
        Microsoft::WRL::ComPtr<IShellItem> app;
        const auto path=L"shell:AppsFolder\\"+id;
        if(SUCCEEDED(SHCreateItemFromParsingName(path.c_str(),nullptr,IID_PPV_ARGS(&app)))) {
            PWSTR name=nullptr;
            if(SUCCEEDED(app->GetDisplayName(SIGDN_NORMALDISPLAY,&name)) && name) {
                std::wstring result(name); CoTaskMemFree(name); return result.substr(0,128);
            }
        }
    }
    std::wstring lower=id;
    for(auto& c:lower) if(c>=L'A' && c<=L'Z') c+=L'a'-L'A';
    if(lower.find(L"spotify")!=std::wstring::npos) return L"Spotify";
    if(lower.find(L"chrome")!=std::wstring::npos) return L"Google Chrome";
    if(lower.find(L"msedge")!=std::wstring::npos) return L"Microsoft Edge";
    if(lower.find(L"firefox")!=std::wstring::npos) return L"Firefox";
    if(lower.find(L"vlc")!=std::wstring::npos) return L"VLC";
    if(lower.find(L"applemusic")!=std::wstring::npos) return L"Apple Music";
    if(lower.ends_with(L".exe")) {
        auto name=id.substr(id.find_last_of(L"\\/")==std::wstring::npos?0:id.find_last_of(L"\\/")+1);
        name.resize(name.size()-4);
        if(!name.empty() && name.front()>=L'a' && name.front()<=L'z') name.front()-=L'a'-L'A';
        return name;
    }
    return L"Media player";
}
template<class T> void cancel(T operation) noexcept { if(operation) { try { operation.Cancel(); } catch(...) {} } }
struct Signal {
    std::mutex mutex;
    HWND owner=nullptr; UINT message=0; unsigned pending=0;
    void post(unsigned bits) noexcept {
        std::lock_guard guard(mutex);
        if(!owner) return;
        const bool wake=pending==0; pending|=bits;
        if(wake && !PostMessageW(owner,message,0,0)) pending=0;
    }
    unsigned take() { std::lock_guard guard(mutex); const auto bits=pending; pending=0; return bits; }
    void close() { std::lock_guard guard(mutex); owner=nullptr; pending=0; }
};
}
struct MediaService::Impl : std::enable_shared_from_this<Impl> {
    std::shared_ptr<Signal> signal=std::make_shared<Signal>();
    std::atomic<bool> alive{true};
    MediaSnapshot view;
    Manager manager{nullptr}; Session current{nullptr};
    std::vector<Session> sessions;
    struct Tracked { Session session{nullptr}; std::uint64_t id=0; Session::PlaybackInfoChanged_revoker playback; };
    std::vector<Tracked> tracked;
    MediaSelection selection;
    std::uint64_t sessionId=0,commandSerial=0;
    unsigned commandsOutstanding=0;
    bool metadataFlight=false,metadataPending=false,artFlight=false,commandFlight=false;
    std::uint64_t binding=0,metadataVersion=0,artVersion=1;
    IRandomAccessStreamReference pendingArt{nullptr};
    IAsyncOperation<Manager> managerOperation{nullptr};
    IAsyncOperation<Properties> metadataOperation{nullptr};
    IAsyncOperation<IRandomAccessStreamWithContentType> artOpenOperation{nullptr};
    IAsyncOperation<std::uint32_t> artReadOperation{nullptr};
    IAsyncOperation<bool> commandOperation{nullptr};
    Manager::SessionsChanged_revoker listRevoker;
    Manager::CurrentSessionChanged_revoker currentRevoker;
    Session::TimelinePropertiesChanged_revoker timelineRevoker;
    Session::MediaPropertiesChanged_revoker metadataRevoker;

    void stop() noexcept {
        alive=false; signal->close();
        listRevoker.revoke(); currentRevoker.revoke(); revokeSession();
        cancel(managerOperation); cancel(metadataOperation); cancel(artOpenOperation); cancel(artReadOperation); cancel(commandOperation);
        pendingArt=nullptr; current=nullptr; tracked.clear(); sessions.clear(); manager=nullptr;
    }
    void revokeSession() noexcept { timelineRevoker.revoke(); metadataRevoker.revoke(); }
    static winrt::fire_and_forget start(std::shared_ptr<Impl> self) {
        try {
            self->view.status=L"Connecting to Windows media...";
            self->view.connecting=true;
            auto operation=Manager::RequestAsync(); self->managerOperation=operation;
            auto manager=co_await operation;
            if(!self->alive) co_return;
            self->manager=manager; self->managerOperation=nullptr;
            const auto weak=std::weak_ptr<Impl>(self);
            self->listRevoker=manager.SessionsChanged(winrt::auto_revoke,[weak](const auto&,const auto&) noexcept {
                if(auto state=weak.lock()) state->signal->post(listDirty);
            });
            self->currentRevoker=manager.CurrentSessionChanged(winrt::auto_revoke,[weak](const auto&,const auto&) noexcept {
                if(auto state=weak.lock()) state->signal->post(currentDirty);
            });
            self->view.ready=true; self->view.connecting=false; self->view.status.clear(); self->refreshSessions();
        } catch(...) {
            if(self->alive) { self->view.ready=false; self->view.connecting=false; self->view.status=L"Windows media access is unavailable."; }
        }
        if(self->alive) self->signal->post(contentDirty);
    }
    void refreshSessions() {
        if(!alive || !manager) return;
        try {
            auto available=manager.GetSessions();
            const auto system=manager.GetCurrentSession();
            std::vector<Session> next;
            // Keep Windows' current source within the bounded tracked set.
            if(system) next.push_back(system);
            std::uint32_t selectedIndex=0;
            if(current && current!=system && available.IndexOf(current,selectedIndex)) next.push_back(current);
            for(std::uint32_t n=0;n<available.Size() && next.size()<MediaSelection::capacity;++n) {
                auto session=available.GetAt(n);
                if(session && std::find(next.begin(),next.end(),session)==next.end()) next.push_back(session);
            }
            std::vector<Tracked> watches;watches.reserve(next.size());
            const auto weak=weak_from_this();
            for(const auto& session:next) {
                const auto old=std::find_if(tracked.begin(),tracked.end(),[&](const auto& t){return t.session==session;});
                if(old!=tracked.end()) watches.push_back(std::move(*old));
                else {
                    Tracked watch;watch.session=session;watch.id=++sessionId;
                    watch.playback=session.PlaybackInfoChanged(winrt::auto_revoke,[weak](const auto&,const auto&) noexcept {
                        if(auto self=weak.lock()) self->signal->post(playbackDirty|timelineDirty);
                    });
                    watches.push_back(std::move(watch));
                }
            }
            tracked=std::move(watches);sessions=std::move(next);selectPlayback();
        } catch(...) { view.status=L"The media session list is unavailable."; }
    }
    void selectPlayback() {
        if(!alive || !manager) return;
        std::vector<SessionPlayback> states;states.reserve(tracked.size());
        Session system{nullptr};try {system=manager.GetCurrentSession();} catch(...) {}
        std::uint64_t systemId=0;
        for(const auto& watch:tracked) {
            bool playing=false,paused=false;
            try {
                const auto status=watch.session.GetPlaybackInfo().PlaybackStatus();
                playing=status==GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
                paused=status==GlobalSystemMediaTransportControlsSessionPlaybackStatus::Paused;
            } catch(...) {}
            states.push_back({watch.id,playing,paused});if(watch.session==system) systemId=watch.id;
        }
        selection.update(std::move(states),systemId);
        Session selected{nullptr};
        for(std::size_t i=0;i<tracked.size();++i) if(tracked[i].id==selection.selected()) {selected=tracked[i].session;view.sourceIndex=i;break;}
        view.sourceCount=tracked.size();bind(selected);
        view.anyPlaying=selection.anyPlaying();view.selectionMode=selection.mode();
    }
    void bind(const Session& session) {
        if(current==session) { readPlayback(); readTimeline(); return; }
        revokeSession(); ++binding; ++metadataVersion; ++artVersion; ++commandSerial;
        commandFlight=false;
        cancel(metadataOperation); cancel(artOpenOperation); cancel(artReadOperation); cancel(commandOperation);
        current=session; pendingArt=nullptr; metadataPending=false;
        const auto count=view.sourceCount,index=view.sourceIndex;
        view={}; view.ready=static_cast<bool>(manager); view.sourceCount=count; view.sourceIndex=index;
        view.artRevision=artVersion; view.busy=commandsOutstanding>=2;
        view.binding=binding; view.trackRevision=metadataVersion;
        if(!current) return;
        try {
            view.source=playerName(bounded(current.SourceAppUserModelId(),128));
            const auto weak=weak_from_this();
            timelineRevoker=current.TimelinePropertiesChanged(winrt::auto_revoke,[weak](const auto&,const auto&) noexcept {
                if(auto self=weak.lock()) self->signal->post(timelineDirty);
            });
            metadataRevoker=current.MediaPropertiesChanged(winrt::auto_revoke,[weak](const auto&,const auto&) noexcept {
                if(auto self=weak.lock()) self->signal->post(metadataDirty);
            });
            readPlayback(); readTimeline(); requestMetadata();
        } catch(...) { view.status=L"This player is unavailable."; }
    }
    void readPlayback() {
        if(!current) return;
        try {
            auto info=current.GetPlaybackInfo();
            view.playing=info.PlaybackStatus()==GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
            auto controls=info.Controls();
            view.canPlay=controls.IsPlayEnabled(); view.canPause=controls.IsPauseEnabled();
            view.canToggle=controls.IsPlayPauseToggleEnabled(); view.canPrevious=controls.IsPreviousEnabled(); view.canNext=controls.IsNextEnabled();
            view.timeline.seekEnabled=controls.IsPlaybackPositionEnabled();
            auto rate=info.PlaybackRate(); view.timeline.rate=rate?rate.Value():1;
            view.timeline.playing=view.playing;
        } catch(...) { view.playing=false; view.canPlay=view.canPause=view.canToggle=view.canPrevious=view.canNext=false; view.timeline={}; }
    }
    void readTimeline() {
        if(!current) return;
        try {
            auto timeline=current.GetTimelineProperties();
            view.timeline.start=timeline.StartTime().count()/10000000.0;
            view.timeline.end=timeline.EndTime().count()/10000000.0;
            view.timeline.position=timeline.Position().count()/10000000.0;
            view.timeline.minSeek=timeline.MinSeekTime().count()/10000000.0;
            view.timeline.maxSeek=timeline.MaxSeekTime().count()/10000000.0;
            double age=0;
            if(timeline.LastUpdatedTime().time_since_epoch().count()>0) {
                const double candidate=std::chrono::duration<double>(winrt::clock::now()-timeline.LastUpdatedTime()).count();
                if(std::isfinite(candidate) && candidate>=0 && candidate<=86400) age=candidate;
            }
            view.timeline.observedAt=steadyNow()-age; view.timeline.playing=view.playing;
        } catch(...) {
            const bool seek=view.timeline.seekEnabled; const double rate=view.timeline.rate;
            view.timeline={}; view.timeline.seekEnabled=seek; view.timeline.rate=rate; view.timeline.playing=view.playing;
        }
    }
    void requestMetadata() {
        if(!current || !alive) return;
        ++metadataVersion; ++artVersion; view.art.clear(); view.artRevision=artVersion;
        view.trackRevision=metadataVersion;
        pendingArt=nullptr; cancel(artOpenOperation); cancel(artReadOperation);
        metadataPending=true;
        if(!metadataFlight) { metadataFlight=true; fetchMetadata(shared_from_this()); }
    }
    static winrt::fire_and_forget fetchMetadata(std::shared_ptr<Impl> self) {
        // One in-flight request, plus one coalesced latest request. No unbounded coroutine queue.
        while(self->alive && self->metadataPending && self->current) {
            self->metadataPending=false;
            const auto version=self->metadataVersion,binding=self->binding;
            auto session=self->current;
            try {
                auto operation=session.TryGetMediaPropertiesAsync(); self->metadataOperation=operation;
                auto properties=co_await operation;
                if(!self->alive) break;
                if(!mediaBindingMatches(binding,version,self->binding,self->metadataVersion)) continue;
                self->view.title=bounded(properties.Title()); self->view.artist=bounded(properties.Artist()); self->view.status.clear();
                self->pendingArt=properties.Thumbnail(); ++self->artVersion;
                if(self->pendingArt && !self->artFlight) { self->artFlight=true; fetchArt(self); }
                self->signal->post(contentDirty);
            } catch(...) {
                if(self->alive && binding==self->binding && version==self->metadataVersion) {
                    self->view.status=L"Track information is unavailable."; self->signal->post(contentDirty);
                }
            }
        }
        self->metadataOperation=nullptr; self->metadataFlight=false;
    }
    static winrt::fire_and_forget fetchArt(std::shared_ptr<Impl> self) {
        while(self->alive && self->pendingArt) {
            auto reference=self->pendingArt; self->pendingArt=nullptr; const auto version=self->artVersion;
            try {
                auto open=reference.OpenReadAsync(); self->artOpenOperation=open;
                auto stream=co_await open;
                if(!self->alive) { stream.Close(); break; }
                if(version!=self->artVersion) { stream.Close(); continue; }
                const auto size=stream.Size();
                if(!size || size>maxArtBytes) { stream.Close(); continue; }
                DataReader reader(stream.GetInputStreamAt(0));
                auto read=reader.LoadAsync(static_cast<std::uint32_t>(size)); self->artReadOperation=read;
                const auto loaded=co_await read;
                if(self->alive && version==self->artVersion && loaded==size) {
                    std::vector<std::uint8_t> bytes(loaded); reader.ReadBytes(bytes);
                    self->view.art=std::move(bytes); self->view.artRevision=version; self->signal->post(contentDirty);
                }
                reader.Close(); stream.Close();
            } catch(...) { /* Art is optional. The player still works with its fallback tile. */ }
        }
        self->artOpenOperation=nullptr; self->artReadOperation=nullptr; self->artFlight=false;
    }
    static winrt::fire_and_forget finishCommand(std::shared_ptr<Impl> self,IAsyncOperation<bool> operation,std::uint64_t binding,std::uint64_t serial) {
        try {
            const bool accepted=co_await operation;
            if(self->alive && self->binding==binding) {
                if(!accepted) self->view.status=L"The player did not accept that action.";
                else { self->view.status.clear(); self->readPlayback(); self->readTimeline(); }
            }
        } catch(...) { if(self->alive && self->binding==binding) self->view.status=L"The player could not complete that action."; }
        if(self->commandsOutstanding) --self->commandsOutstanding;
        if(self->commandSerial==serial) {
            self->commandOperation=nullptr; self->commandFlight=false;
            if(self->alive) { self->view.busy=false; self->signal->post(contentDirty|playbackDirty); }
        } else if(self->alive && !self->commandFlight) {
            self->view.busy=self->commandsOutstanding>=2;self->signal->post(contentDirty);
        }
    }
};
MediaService::MediaService()=default;
MediaService::~MediaService() { shutdown(); }
void MediaService::initialize(HWND owner,UINT message) {
    shutdown(); impl_=std::make_shared<Impl>(); impl_->signal->owner=owner; impl_->signal->message=message;
    Impl::start(impl_);
}
void MediaService::shutdown() { if(impl_) { impl_->stop(); impl_.reset(); } }
const MediaSnapshot& MediaService::snapshot() const { static const MediaSnapshot empty; return impl_?impl_->view:empty; }
void MediaService::process() {
    if(!impl_ || !impl_->alive) return;
    const auto bits=impl_->signal->take();
    if(bits&(listDirty|currentDirty)) impl_->refreshSessions();
    else if(bits&playbackDirty) impl_->selectPlayback();
    if(bits&timelineDirty) impl_->readTimeline();
    if(bits&metadataDirty) impl_->requestMetadata();
}
void MediaService::nextSource() {
    if(!impl_ || impl_->sessions.empty()) return;
    const auto index=(impl_->view.sourceIndex+1)%impl_->tracked.size();
    impl_->selection.manual(impl_->tracked[index].id);
    impl_->selectPlayback(); impl_->signal->post(contentDirty);
}
bool MediaService::command(MediaCommand command,double fraction) {
    if(!impl_ || !impl_->current || impl_->commandFlight || impl_->commandsOutstanding>=2) return false;
    auto self=impl_; const auto& view=self->view;
    try {
        IAsyncOperation<bool> operation{nullptr};
        switch(command) {
        case MediaCommand::Toggle:
            if(view.canToggle) operation=self->current.TryTogglePlayPauseAsync();
            else if(view.playing && view.canPause) operation=self->current.TryPauseAsync();
            else if(!view.playing && view.canPlay) operation=self->current.TryPlayAsync();
            break;
        case MediaCommand::Previous: if(view.canPrevious) operation=self->current.TrySkipPreviousAsync(); break;
        case MediaCommand::Next: if(view.canNext) operation=self->current.TrySkipNextAsync(); break;
        case MediaCommand::Seek:
            if(view.timeline.canSeek() && std::isfinite(fraction)) {
                operation=self->current.TryChangePlaybackPositionAsync(mediaTicks(view.timeline.seekPosition(fraction)));
            }
            break;
        }
        if(!operation) return false;
        ++self->commandsOutstanding;self->commandFlight=true; self->view.busy=true; self->commandOperation=operation;
        Impl::finishCommand(self,operation,self->binding,++self->commandSerial); self->signal->post(contentDirty); return true;
    } catch(...) { self->view.status=L"The player is unavailable."; self->signal->post(contentDirty); return false; }
}
}
