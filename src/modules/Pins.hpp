#pragma once
#include "core/Text.hpp"
#include <vector>
#include <string>
#include <stdexcept>

namespace island {
struct Pin { std::u16string name, target; bool operator==(const Pin&) const = default; };
inline constexpr std::size_t maxPins=12, maxPinsBytes=65536;
inline bool isWebTarget(std::u16string_view target) {
    std::u16string prefix;
    for(auto c:target.substr(0,8)) prefix.push_back(c>=u'A' && c<=u'Z'?c+32:c);
    const std::size_t start=prefix.starts_with(u"https://")?8:prefix.starts_with(u"http://")?7:0;
    if(!start || target.size()<=start || target[start]==u'/' || target[start]==u'?' || target[start]==u'#') return false;
    for(char16_t c:target) if(c<=32 || c==u'"' || c==u'\\') return false;
    return true;
}
inline void validatePin(const Pin& pin) {
    if(pin.name.empty() || pin.name.size()>48 || pin.target.empty() || pin.target.size()>2048) throw std::invalid_argument("Pin name/target length is invalid");
    for(char16_t c:pin.name) if(c<32) throw std::invalid_argument("Pin name contains a control character");
    (void)toUtf8(pin.name); (void)toUtf8(pin.target);
    if(!isWebTarget(pin.target) && !validPath(pin.target)) throw std::invalid_argument("Use an absolute file path or an http/https URL for a pin");
}
// Deliberately small schema parser: no recursive values, comments, implicit coercions or dependencies.
// Reject unknown/duplicate keys so a mistyped setting is not silently ignored.
class PinsParser {
public:
    explicit PinsParser(std::string_view bytes) {
        if(bytes.size()>maxPinsBytes) fail();
        if(bytes.starts_with("\xEF\xBB\xBF")) bytes.remove_prefix(3);
        text_=fromUtf8(bytes);
    }
    std::vector<Pin> parse() {
        std::vector<Pin> result;
        expect(u'{'); bool version=false,pins=false;
        if(take(u'}')) fail();
        do {
            const auto key=string(); expect(u':');
            if(key==u"version" && !version) { version=true; expect(u'1'); }
            else if(key==u"pins" && !pins) {
                pins=true; expect(u'[');
                if(!take(u']')) {
                    do { if(result.size()==maxPins) fail(); result.push_back(pin()); } while(take(u','));
                    expect(u']');
                }
            } else fail();
        } while(take(u','));
        expect(u'}'); whitespace();
        if(!version || !pins || pos_!=text_.size()) fail();
        return result;
    }
private:
    std::u16string text_; std::size_t pos_=0;
    [[noreturn]] static void fail() { throw std::invalid_argument("Invalid pins.json: expected version 1 and a pins array of name/target objects"); }
    void whitespace() { while(pos_<text_.size() && (text_[pos_]==u' ' || text_[pos_]==u'\n' || text_[pos_]==u'\r' || text_[pos_]==u'\t')) ++pos_; }
    bool take(char16_t c) { whitespace(); if(pos_==text_.size() || text_[pos_]!=c) return false; ++pos_; return true; }
    void expect(char16_t c) { if(!take(c)) fail(); }
    char16_t hex() {
        unsigned value=0;
        for(int i=0;i<4;++i) {
            if(pos_==text_.size()) fail();
            const auto c=text_[pos_++]; unsigned n=0;
            if(c>=u'0' && c<=u'9') n=c-u'0'; else if(c>=u'a' && c<=u'f') n=c-u'a'+10;
            else if(c>=u'A' && c<=u'F') n=c-u'A'+10; else fail();
            value=value*16+n;
        }
        return static_cast<char16_t>(value);
    }
    std::u16string string() {
        expect(u'"'); std::u16string out;
        while(pos_<text_.size()) {
            char16_t c=text_[pos_++];
            if(c==u'"') { (void)toUtf8(out); return out; }
            if(c<32) fail();
            if(c==u'\\') {
                if(pos_==text_.size()) fail();
                c=text_[pos_++];
                switch(c) {
                case u'"': case u'\\': case u'/': break;
                case u'b': c=u'\b'; break; case u'f': c=u'\f'; break;
                case u'n': c=u'\n'; break; case u'r': c=u'\r'; break; case u't': c=u'\t'; break;
                case u'u': c=hex(); break; default: fail();
                }
            }
            out.push_back(c);
            if(out.size()>2048) fail();
        }
        fail();
    }
    Pin pin() {
        expect(u'{'); Pin out; bool name=false,target=false;
        do {
            auto key=string(); expect(u':');
            if(key==u"name" && !name) { name=true; out.name=string(); }
            else if(key==u"target" && !target) { target=true; out.target=string(); }
            else fail();
        } while(take(u','));
        expect(u'}'); if(!name || !target) fail(); validatePin(out); return out;
    }
};
inline std::string quotedJson(std::u16string_view text) {
    std::u16string out=u"\"";
    constexpr char16_t digits[]=u"0123456789abcdef";
    for(char16_t c:text) {
        if(c==u'"' || c==u'\\') { out.push_back(u'\\'); out.push_back(c); }
        else if(c<32) { out+=u"\\u00"; out.push_back(digits[(c>>4)&15]); out.push_back(digits[c&15]); }
        else out.push_back(c);
    }
    out.push_back(u'"'); return toUtf8(out);
}
inline std::string serializePins(const std::vector<Pin>& pins) {
    if(pins.size()>maxPins) throw std::invalid_argument("Too many pins");
    std::string result="{\n  \"version\": 1,\n  \"pins\": [";
    bool first=true;
    for(const auto& pin:pins) {
        validatePin(pin);
        result+=(first?"\n":",\n"); first=false;
        result+="    {\"name\": "+quotedJson(pin.name)+", \"target\": "+quotedJson(pin.target)+"}";
    }
    result+="\n  ]\n}\n";
    if(result.size()>maxPinsBytes) throw std::invalid_argument("Pins configuration exceeds the byte limit");
    return result;
}
}
