#include "QuickAppsService.hpp"
#include <shellapi.h>
#include <shlobj.h>

namespace island {
namespace {
struct FileHandle {
    HANDLE value=INVALID_HANDLE_VALUE;
    ~FileHandle() { if(value!=INVALID_HANDLE_VALUE) CloseHandle(value); }
};
HICON extractIcon(const Pin& pin) {
    if(isWebTarget(pin.target)) {
        SHSTOCKICONINFO info{sizeof(info)};
        if(SUCCEEDED(SHGetStockIconInfo(SIID_WORLD,SHGSI_ICON|SHGSI_LARGEICON,&info))) return info.hIcon;
        return nullptr;
    }
    SHFILEINFOW info{};
    if(SHGetFileInfoW(wide(pin.target).c_str(),0,&info,sizeof(info),SHGFI_ICON|SHGFI_LARGEICON)) return info.hIcon;
    return nullptr;
}
}
QuickAppsService::~QuickAppsService() { releaseIcons(); }
void QuickAppsService::releaseIcons() { for(auto icon:icons_) if(icon) DestroyIcon(icon); icons_.clear(); }
void QuickAppsService::initialize(std::wstring directory) {
    if(directory.empty()) { error_=L"The app folder is unavailable."; return; }
    path_=std::move(directory)+L"\\pins.json";
    const DWORD attributes=GetFileAttributesW(path_.c_str());
    if(attributes==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND) {
        wchar_t system[MAX_PATH]{};
        if(GetWindowsDirectoryW(system,MAX_PATH)) {
            const std::u16string base=utf16(system);
            // CREATE_NEW avoids overwriting a config created concurrently by an editor.
            const auto bytes=serializePins({{u"Files",base+u"\\explorer.exe"},{u"Notepad",base+u"\\System32\\notepad.exe"}});
            FileHandle file{CreateFileW(path_.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)};
            if(file.value!=INVALID_HANDLE_VALUE) {
                DWORD written=0;
                if(!WriteFile(file.value,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr) || written!=bytes.size())
                    error_=L"The default pins could not be saved.";
            }
        }
    }
    reload();
}
bool QuickAppsService::reload() {
    if(path_.empty()) return false;
    try {
        FileHandle file{CreateFileW(path_.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
            nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)};
        if(file.value==INVALID_HANDLE_VALUE) throw std::runtime_error("open");
        LARGE_INTEGER size{};
        if(!GetFileSizeEx(file.value,&size) || size.QuadPart<0 || size.QuadPart>static_cast<LONGLONG>(maxPinsBytes)) throw std::runtime_error("size");
        std::string bytes(static_cast<std::size_t>(size.QuadPart),'\0'); DWORD read=0;
        if(!ReadFile(file.value,bytes.data(),static_cast<DWORD>(bytes.size()),&read,nullptr) || read!=bytes.size()) throw std::runtime_error("read");
        auto next=PinsParser(bytes).parse();
        std::vector<HICON> nextIcons;
        nextIcons.reserve(next.size());
        for(const auto& pin:next) nextIcons.push_back(extractIcon(pin));
        releaseIcons(); pins_.swap(next); icons_.swap(nextIcons); error_.clear(); return true;
    } catch(const std::exception&) {
        error_=L"Could not load pins.json. Check its format; your last loaded pins are kept.";
        return false;
    }
}
bool QuickAppsService::save(const std::vector<Pin>& pins) {
    if(path_.empty()) return false;
    try {
        const auto bytes=serializePins(pins); const auto temporary=path_+L".tmp";
        {
            FileHandle file{CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr)};
            if(file.value==INVALID_HANDLE_VALUE) return false;
            DWORD written=0;
            if(!WriteFile(file.value,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr) || written!=bytes.size() || !FlushFileBuffers(file.value)) return false;
        }
        if(!MoveFileExW(temporary.c_str(),path_.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) { DeleteFileW(temporary.c_str()); return false; }
        return reload();
    } catch(const std::exception&) { return false; }
}
bool QuickAppsService::launch(std::size_t index,HWND owner) const {
    if(index>=pins_.size()) return false;
    const auto target=wide(pins_[index].target);
    if(!isWebTarget(pins_[index].target) && GetFileAttributesW(target.c_str())==INVALID_FILE_ATTRIBUTES) return false;
    return reinterpret_cast<INT_PTR>(ShellExecuteW(owner,L"open",target.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32;
}
void QuickAppsService::edit(HWND owner) const {
    if(path_.empty()) return;
    const auto parameters=L"\""+path_+L"\"";
    ShellExecuteW(owner,L"open",L"notepad.exe",parameters.c_str(),nullptr,SW_SHOWNORMAL);
}
}
