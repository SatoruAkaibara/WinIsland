#pragma once
#include <windows.h>
#include <oleidl.h>
#include <functional>
#include "modules/FileShelf.hpp"

namespace island {
class FileDropService {
public:
    ~FileDropService();
    void initialize(HWND owner,std::function<void(bool)> hover,std::function<bool(const std::vector<std::u16string>&)> drop);
    void shutdown();
    bool dragOut(const std::u16string& path);
private:
    HWND owner_=nullptr;
    IDropTarget* target_=nullptr;
};
}
