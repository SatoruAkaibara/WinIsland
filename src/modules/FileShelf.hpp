#pragma once
#include "core/Text.hpp"
#include <algorithm>
#include <cstddef>
#include <span>
#include <vector>

namespace island {
class FileShelf {
public:
    static constexpr std::size_t capacity=8, maxPayload=600000;
    const std::vector<std::u16string>& paths() const { return paths_; }
    bool addBatch(const std::vector<std::u16string>& incoming) {
        if(incoming.empty() || incoming.size()>capacity) return false;
        auto next=paths_;
        for(const auto& path:incoming) {
            if(!validPath(path)) return false;
            if(std::find(next.begin(),next.end(),path)==next.end()) next.push_back(path);
            if(next.size()>capacity) return false;
        }
        paths_.swap(next); return true;
    }
    void remove(std::size_t index) { if(index<paths_.size()) paths_.erase(paths_.begin()+static_cast<std::ptrdiff_t>(index)); }
    void clear() { paths_.clear(); }
private:
    std::vector<std::u16string> paths_;
};
// Windows DROPFILES header is 20 bytes; read explicit little-endian fields without unaligned casts.
inline std::vector<std::u16string> decodeFileDrop(std::span<const std::byte> bytes) {
    auto fail=[]() -> void { throw std::invalid_argument("Invalid or oversized Unicode file drop"); };
    if(bytes.size()<24 || bytes.size()>FileShelf::maxPayload) fail();
    auto word=[&](std::size_t at) { return std::to_integer<std::uint32_t>(bytes[at]) | (std::to_integer<std::uint32_t>(bytes[at+1])<<8); };
    auto dword=[&](std::size_t at) { return word(at) | (word(at+2)<<16); };
    const auto offset=dword(0);
    if(offset<20 || offset%2 || offset>bytes.size()-4 || dword(16)==0 || (bytes.size()-offset)%2) fail();
    std::vector<std::u16string> paths;
    std::u16string path;
    for(std::size_t pos=offset;pos+1<bytes.size();pos+=2) {
        const auto c=static_cast<char16_t>(word(pos));
        if(c==0) {
            if(path.empty()) { if(paths.empty()) fail(); return paths; }
            if(!validPath(path) || paths.size()==FileShelf::capacity) fail();
            paths.push_back(std::move(path)); path.clear();
        } else { path.push_back(c); if(path.size()>32767) fail(); }
    }
    fail(); return {};
}
inline std::vector<std::byte> encodeFileDrop(const std::vector<std::u16string>& paths) {
    if(paths.empty() || paths.size()>FileShelf::capacity) throw std::invalid_argument("Invalid file count");
    std::vector<std::byte> bytes(20,std::byte{0}); bytes[0]=std::byte{20}; bytes[16]=std::byte{1};
    auto append=[&](char16_t c) { bytes.push_back(static_cast<std::byte>(c&255)); bytes.push_back(static_cast<std::byte>(c>>8)); };
    for(const auto& path:paths) {
        if(!validPath(path)) throw std::invalid_argument("Invalid shelf path");
        for(char16_t c:path) append(c);
        append(0);
    }
    append(0);
    if(bytes.size()>FileShelf::maxPayload) throw std::invalid_argument("File drop exceeds memory bound");
    return bytes;
}
}
