#pragma once
#include <windows.h>
#include <string>
#include "modules/ClipboardHistory.hpp"

namespace island {
enum class ClipboardCapture { Ignored, Busy, Added };
class ClipboardService {
public:
    ~ClipboardService();
    bool enable(HWND owner, bool value);
    bool enabled() const { return enabled_; }
    ClipboardCapture capture();
    bool copy(std::size_t index);
    void clear() { history_.clear(); }
    const ClipboardHistory& history() const { return history_; }
    static std::wstring wide(const std::u16string& value);
private:
    HWND owner_ = nullptr;
    bool enabled_ = false;
    DWORD ownSequence_ = 0;
    ClipboardHistory history_;
};
}
