#include "modules/Pins.hpp"
#include "modules/FileShelf.hpp"
#include <iostream>
#include <random>
#include <functional>

namespace {
int checks=0;
void require(bool ok,const char* message) { ++checks; if(!ok) throw std::runtime_error(message); }
void rejects(const std::function<void()>& action) {
    bool failed=false;
    try { action(); } catch(const std::invalid_argument&) { failed=true; }
    require(failed,"invalid input was accepted");
}
void unicode() {
    using namespace island;
    require(fromUtf8("\xF0\x9F\x98\x80")==u"\U0001F600","UTF-8 supplementary scalar decode");
    require(toUtf8(u"\u65E5\u672C\U0001F600")=="\xE6\x97\xA5\xE6\x9C\xAC\xF0\x9F\x98\x80","UTF-16 encode");
    for(auto bad:{"\xC0\x80","\xED\xA0\x80","\xF4\x90\x80\x80","\xE2\x82","\x80"}) rejects([&]{(void)fromUtf8(bad);});
    rejects([]{(void)toUtf8(std::u16string(1,0xD800));});
    require(validPath(u"C:\\Users\\Pao\\report.pdf"),"absolute Windows path rejected");
    require(validPath(u"\\\\server\\share\\notes.txt"),"UNC path rejected");
    for(auto bad:{u"relative.txt",u"C:relative.txt",u"\\\\.\\device",u"\\\\?\\C:\\device",u"C:\\bad*name",u"\\\\server\\"})
        require(!validPath(bad),"invalid path accepted");
}
void pins() {
    using namespace island;
    const auto source=R"({"pins":[{"target":"C:\\Tools\\Editor.exe","name":"Editor"},{"name":"\uD83D\uDE00","target":"https://example.com/a?x=1"}],"version":1})";
    const auto parsed=PinsParser(source).parse();
    require(parsed.size()==2 && parsed[0].target==u"C:\\Tools\\Editor.exe" && parsed[1].name==u"\U0001F600","pin schema / Unicode decoding");
    require(PinsParser(serializePins(parsed)).parse()==parsed,"pins serialization changed values");
    require(PinsParser("\xEF\xBB\xBF{\"version\":1,\"pins\":[]}").parse().empty(),"UTF-8 BOM / empty config rejected");
    for(const auto* bad:{
        R"({"version":2,"pins":[]})", R"({"version":1.0,"pins":[]})",R"({"version":1,"version":1,"pins":[]})",
        R"({"version":1,"pins":[],"other":0})",R"({"version":1,"pins":[],})",R"({"version":1,"pins":[]}[0])",
        R"json({"version":1,"pins":[{"name":"Bad","target":"javascript:alert(1)"}]})json",
        R"({"version":1,"pins":[{"name":"Bad","target":"cmd.exe /c echo test"}]})",
        R"({"version":1,"pins":[{"name":"Bad","target":"https://"}]})",
        R"({"version":1,"pins":[{"name":"Bad","target":"file:///C:/Windows"}]})",
        R"({"version":1,"pins":[{"name":"\uD800","target":"https://example.com"}]})",
        R"({"version":1,"pins":[{"name":"Bad","target":"https://example.com","target":"https://elsewhere.com"}]})",
        R"({"version":1,"pins":[{"name":"Bad"}]})", R"({"version":1,"pins":[[]]})"
    }) rejects([&]{(void)PinsParser(bad).parse();});
    rejects([]{(void)PinsParser(std::string(maxPinsBytes+1,' '));});
    std::vector<Pin> maximum;
    for(std::size_t n=0;n<maxPins;++n) maximum.push_back({u"App",u"C:\\app.exe"});
    require(PinsParser(serializePins(maximum)).parse().size()==maxPins,"maximum pin count rejected");
    maximum.push_back({u"Overflow",u"C:\\app.exe"});
    rejects([&]{(void)serializePins(maximum);});
    rejects([]{validatePin({std::u16string(49,u'A'),u"C:\\app.exe"});});
    rejects([]{validatePin({u"App",std::u16string(u"https://example.com/")+std::u16string(2048,u'x')});});
}
void shelf() {
    using namespace island;
    FileShelf shelf;
    require(shelf.addBatch({u"C:\\One.txt",u"C:\\Two.txt"}),"valid batch rejected");
    require(shelf.addBatch({u"C:\\One.txt"}) && shelf.paths().size()==2,"duplicate was not idempotent");
    require(!shelf.addBatch({u"C:\\Three.txt",u"relative.txt"}) && shelf.paths().size()==2,"invalid batch partially committed");
    for(char16_t c=u'A';c<=u'F';++c) require(shelf.addBatch({std::u16string(u"D:\\")+c+u".txt"}),"shelf capacity filled early");
    require(!shelf.addBatch({u"E:\\overflow.txt"}) && shelf.paths().size()==8,"capacity overflow changed shelf");
    shelf.remove(99); require(shelf.paths().size()==8,"out of range remove changed shelf");
    shelf.remove(0); require(shelf.paths().front()==u"C:\\Two.txt","shelf remove wrong item");
    shelf.clear(); require(shelf.paths().empty(),"clear shelf failed");

    // Hand-authored external DROPFILES fixture: offset 20, Unicode, C:\a then double NUL.
    const unsigned char fixture[]{20,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 1,0,0,0,
        'C',0,':',0,'\\',0,'a',0,0,0,0,0};
    std::vector<std::byte> bytes;
    for(auto c:fixture) bytes.push_back(static_cast<std::byte>(c));
    require(decodeFileDrop(bytes)==std::vector<std::u16string>{u"C:\\a"},"external DROPFILES fixture failed");
    const std::vector<std::u16string> paths{u"C:\\Users\\Pao\\\U0001F600.txt",u"\\\\server\\share\\file.dat"};
    require(decodeFileDrop(encodeFileDrop(paths))==paths,"file transfer roundtrip changed paths");
    auto invalid=bytes; invalid[0]=std::byte{19}; rejects([&]{(void)decodeFileDrop(invalid);});
    invalid=bytes; invalid[16]=std::byte{0}; rejects([&]{(void)decodeFileDrop(invalid);});
    invalid=bytes; invalid.resize(invalid.size()-2); rejects([&]{(void)decodeFileDrop(invalid);});
    invalid=bytes; invalid[0]=std::byte{255}; rejects([&]{(void)decodeFileDrop(invalid);});
    rejects([]{(void)encodeFileDrop({});});
    rejects([]{(void)decodeFileDrop(std::vector<std::byte>(FileShelf::maxPayload+1));});
}
void malformedCorpus() {
    using namespace island;
    std::mt19937 random(2077);
    const std::string seed=R"({"version":1,"pins":[{"name":"App","target":"C:\\App.exe"}]})";
    for(int n=0;n<5000;++n) {
        std::string input=seed;
        for(int changes=0;changes<1+n%6;++changes) input[random()%input.size()]=static_cast<char>(random()%256);
        try {
            auto data=PinsParser(input).parse();
            require(PinsParser(serializePins(data)).parse()==data,"accepted mutated config was unstable");
        } catch(const std::invalid_argument&) { ++checks; }
        std::vector<std::byte> drop(random()%512);
        for(auto& c:drop) c=static_cast<std::byte>(random()%256);
        try {
            auto paths=decodeFileDrop(drop);
            FileShelf shelf; require(shelf.addBatch(paths),"decoder accepted an unstorable file list");
        } catch(const std::invalid_argument&) { ++checks; }
    }
}
}
int main() {
    try { unicode(); pins(); shelf(); malformedCorpus(); }
    catch(const std::exception& error) { std::cerr<<"FAIL: "<<error.what()<<'\n'; return 1; }
    std::cout<<"PASS: "<<checks<<" checks across Unicode, pins configuration, file shelf and malformed input corpus.\n";
}
