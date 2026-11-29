#pragma once
#include <windows.h>
#include "modules/Pins.hpp"

namespace island {
inline std::wstring wide(std::u16string_view text) { return std::wstring(text.begin(),text.end()); }
inline std::u16string utf16(std::wstring_view text) { return std::u16string(text.begin(),text.end()); }
class QuickAppsService {
public:
    ~QuickAppsService();
    void initialize(std::wstring directory);
    bool reload();
    bool save(const std::vector<Pin>& pins);
    bool launch(std::size_t index,HWND owner) const;
    void edit(HWND owner) const;
    const std::vector<Pin>& pins() const { return pins_; }
    HICON icon(std::size_t index) const { return index<icons_.size()?icons_[index]:nullptr; }
    const std::wstring& error() const { return error_; }
private:
    std::wstring path_,error_;
    std::vector<Pin> pins_;
    std::vector<HICON> icons_;
    void releaseIcons();
};
}
