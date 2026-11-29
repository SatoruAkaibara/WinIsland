#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <span>
#include <array>
#include <string>
#include <vector>
#include <limits>
#include "modules/MediaSelection.hpp"

namespace island {
inline bool mediaBindingMatches(std::uint64_t binding,std::uint64_t revision,std::uint64_t currentBinding,std::uint64_t currentRevision) {return binding==currentBinding && revision==currentRevision;}
struct MediaTimeline {
    double start=0,end=0,position=0,minSeek=0,maxSeek=0,rate=1,observedAt=0;
    bool playing=false,seekEnabled=false;
    bool valid() const {
        return std::isfinite(start) && std::isfinite(end) && std::isfinite(position) && std::isfinite(observedAt)
            && std::isfinite(rate) && rate>=0 && rate<=16 && end>start && std::isfinite(end-start);
    }
    double positionAt(double now) const {
        if(!valid()) return 0;
        const double elapsed=std::isfinite(now)?std::max(0.0,now-observedAt):0;
        return std::clamp(position+(playing && rate>0?elapsed*rate:0),start,end);
    }
    double progress(double now) const { return valid()?(positionAt(now)-start)/(end-start):0; }
    bool canSeek() const {
        return valid() && seekEnabled && std::isfinite(minSeek) && std::isfinite(maxSeek)
            && std::max(start,minSeek)<std::min(end,maxSeek);
    }
    double seekPosition(double fraction) const {
        if(!canSeek() || !std::isfinite(fraction)) return position;
        return std::clamp(start+std::clamp(fraction,0.0,1.0)*(end-start),std::max(start,minSeek),std::min(end,maxSeek));
    }
};
inline std::wstring mediaTime(double seconds) {
    if(!std::isfinite(seconds) || seconds<0) return L"--:--";
    const auto value=static_cast<unsigned long long>(std::min(seconds,359999.0));
    wchar_t text[24]{};
    if(value>=3600) std::swprintf(text,24,L"%llu:%02llu:%02llu",value/3600,(value/60)%60,value%60);
    else std::swprintf(text,24,L"%llu:%02llu",value/60,value%60);
    return text;
}
struct MediaSnapshot {
    bool anyPlaying=false;
    SelectionMode selectionMode=SelectionMode::Automatic;
    bool ready=false,connecting=false,playing=false,busy=false,canPlay=false,canPause=false,canToggle=false,canPrevious=false,canNext=false;
    std::size_t sourceCount=0,sourceIndex=0;
    std::wstring title,artist,source,status;
    MediaTimeline timeline;
    std::vector<std::uint8_t> art;
    std::uint64_t artRevision=1;
    std::uint64_t binding=0,trackRevision=0;
};
inline std::int64_t mediaTicks(double seconds) {
    if(!std::isfinite(seconds)) return 0;
    // MSVC long double has double precision; step inside the representable int64 bounds.
    const double low=std::nextafter(static_cast<double>(std::numeric_limits<std::int64_t>::min()),0.0);
    const double high=std::nextafter(static_cast<double>(std::numeric_limits<std::int64_t>::max()),0.0);
    return static_cast<std::int64_t>(std::clamp(seconds*10000000.0,low,high));
}
// Quantized mode of nontransparent BGRA pixels. Return the mean of the winning color bin.
// Pixels are premultiplied; unpremultiply before finding the actual accent.
inline unsigned dominantColor(std::span<const std::uint8_t> pixels,unsigned fallback=0xA1A1AA) {
    struct Bucket { unsigned count=0,r=0,g=0,b=0; };
    std::array<Bucket,512> bins{};
    const auto limit=std::min<std::size_t>(pixels.size(),96*96*4);
    for(std::size_t n=0;n+3<limit;n+=4) {
        const unsigned a=pixels[n+3]; if(a<128) continue;
        const unsigned r=std::min(255u,pixels[n+2]*255u/a),g=std::min(255u,pixels[n+1]*255u/a),b=std::min(255u,pixels[n]*255u/a);
        // Avoid black borders and almost-white captions dominating the art's color accent.
        if(std::max({r,g,b})<32 || std::min({r,g,b})>235) continue;
        auto& bucket=bins[(r/32)*64+(g/32)*8+b/32]; ++bucket.count; bucket.r+=r; bucket.g+=g; bucket.b+=b;
    }
    const auto best=std::max_element(bins.begin(),bins.end(),[](const Bucket& a,const Bucket& b){return a.count<b.count;});
    return best->count?((best->r/best->count)<<16)|((best->g/best->count)<<8)|(best->b/best->count):fallback;
}
// Favor a repeated chromatic color over neutral backgrounds or isolated bright pixels.
inline unsigned vibrantColor(std::span<const std::uint8_t> pixels,unsigned fallback=0xA1A1AA) {
    struct Bucket { unsigned count=0,r=0,g=0,b=0; };
    std::array<Bucket,512> bins{};
    const auto limit=std::min<std::size_t>(pixels.size(),96*96*4);
    for(std::size_t n=0;n+3<limit;n+=4) {
        const unsigned a=pixels[n+3]; if(a<128) continue;
        const unsigned r=std::min(255u,pixels[n+2]*255u/a),g=std::min(255u,pixels[n+1]*255u/a),b=std::min(255u,pixels[n]*255u/a);
        const auto hi=std::max({r,g,b}),lo=std::min({r,g,b});
        if(hi<56 || lo>235 || hi-lo<24) continue;
        auto& bucket=bins[(r/32)*64+(g/32)*8+b/32]; ++bucket.count; bucket.r+=r; bucket.g+=g; bucket.b+=b;
    }
    double best=0; unsigned result=fallback;
    for(const auto& bucket:bins) {
        if(!bucket.count) continue;
        const unsigned r=bucket.r/bucket.count,g=bucket.g/bucket.count,b=bucket.b/bucket.count;
        const auto hi=std::max({r,g,b}),lo=std::min({r,g,b});
        const double score=static_cast<double>(hi-lo)/hi*std::sqrt(static_cast<double>(bucket.count));
        if(score>best) { best=score; result=(r<<16)|(g<<8)|b; }
    }
    return result;
}
}
