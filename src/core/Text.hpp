#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

namespace island {
inline bool highSurrogate(char16_t c) { return c >= 0xD800 && c <= 0xDBFF; }
inline bool lowSurrogate(char16_t c) { return c >= 0xDC00 && c <= 0xDFFF; }
inline void appendScalar(std::u16string& out, std::uint32_t code) {
    if (code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) throw std::invalid_argument("Invalid Unicode scalar");
    if (code < 0x10000) out.push_back(static_cast<char16_t>(code));
    else { code -= 0x10000; out.push_back(static_cast<char16_t>(0xD800+(code>>10))); out.push_back(static_cast<char16_t>(0xDC00+(code&1023))); }
}
inline std::u16string fromUtf8(std::string_view text) {
    std::u16string out;
    for (std::size_t i=0;i<text.size();) {
        auto first=static_cast<unsigned char>(text[i++]);
        std::uint32_t code=0, minimum=0; unsigned following=0;
        if (first<0x80) code=first;
        else if (first>=0xC2 && first<=0xDF) { code=first&31; following=1; minimum=0x80; }
        else if (first>=0xE0 && first<=0xEF) { code=first&15; following=2; minimum=0x800; }
        else if (first>=0xF0 && first<=0xF4) { code=first&7; following=3; minimum=0x10000; }
        else throw std::invalid_argument("Invalid UTF-8 lead byte");
        if (text.size()-i<following) throw std::invalid_argument("Truncated UTF-8");
        for(unsigned n=0;n<following;++n) {
            auto c=static_cast<unsigned char>(text[i++]);
            if ((c&0xC0)!=0x80) throw std::invalid_argument("Invalid UTF-8 continuation");
            code=(code<<6)|(c&63);
        }
        if (code<minimum) throw std::invalid_argument("Overlong UTF-8");
        appendScalar(out,code);
    }
    return out;
}
inline std::string toUtf8(std::u16string_view text) {
    std::string out;
    for(std::size_t i=0;i<text.size();++i) {
        std::uint32_t c=text[i];
        if (highSurrogate(text[i])) {
            if (i+1==text.size() || !lowSurrogate(text[i+1])) throw std::invalid_argument("Unpaired UTF-16 surrogate");
            c=0x10000+((c-0xD800)<<10)+(text[++i]-0xDC00);
        } else if (lowSurrogate(text[i])) throw std::invalid_argument("Unpaired UTF-16 surrogate");
        if (c<0x80) out.push_back(static_cast<char>(c));
        else if(c<0x800) { out.push_back(static_cast<char>(0xC0|(c>>6))); out.push_back(static_cast<char>(0x80|(c&63))); }
        else if(c<0x10000) { out.push_back(static_cast<char>(0xE0|(c>>12))); out.push_back(static_cast<char>(0x80|((c>>6)&63))); out.push_back(static_cast<char>(0x80|(c&63))); }
        else { out.push_back(static_cast<char>(0xF0|(c>>18))); out.push_back(static_cast<char>(0x80|((c>>12)&63))); out.push_back(static_cast<char>(0x80|((c>>6)&63))); out.push_back(static_cast<char>(0x80|(c&63))); }
    }
    return out;
}
inline bool localPath(std::u16string_view path) {
    if (path.size()<3) return false;
    const auto letter=path[0];
    if (((letter>=u'A' && letter<=u'Z') || (letter>=u'a' && letter<=u'z')) && path[1]==u':' && (path[2]==u'\\' || path[2]==u'/')) return true;
    // Accept normal UNC paths, not device namespaces such as \\.\ or \\?\.
    if(path.size()>4 && path[0]==u'\\' && path[1]==u'\\' && path[2]!=u'.' && path[2]!=u'?') {
        const auto share=path.find(u'\\',2);
        return share!=std::u16string_view::npos && share>2 && share+1<path.size() && path[share+1]!=u'\\';
    }
    return false;
}
inline bool validPath(std::u16string_view path) {
    if (!localPath(path) || path.size()>32767) return false;
    for(char16_t c:path) if(c<32 || c==u'"' || c==u'|' || c==u'<' || c==u'>' || c==u'*' || c==u'?') return false;
    try { (void)toUtf8(path); } catch(const std::invalid_argument&) { return false; }
    return true;
}
}
