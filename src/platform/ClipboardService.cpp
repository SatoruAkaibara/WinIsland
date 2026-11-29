#include "ClipboardService.hpp"
#include <cstring>

namespace island {
namespace {
struct CloseClipboardScope { ~CloseClipboardScope() { CloseClipboard(); } };
}
ClipboardService::~ClipboardService() { if (enabled_) RemoveClipboardFormatListener(owner_); }
bool ClipboardService::enable(HWND owner, bool value) {
    if (enabled_ == value) return true;
    if (value) {
        if (!AddClipboardFormatListener(owner)) return false;
        owner_ = owner; enabled_ = true;
    } else {
        RemoveClipboardFormatListener(owner_); enabled_ = false; history_.clear();
    }
    return true;
}
std::wstring ClipboardService::wide(const std::u16string& value) {
    std::wstring result; result.reserve(value.size());
    for (char16_t ch : value) result.push_back(static_cast<wchar_t>(ch));
    return result;
}
ClipboardCapture ClipboardService::capture() {
    if (!enabled_ || GetClipboardSequenceNumber() == ownSequence_ || !IsClipboardFormatAvailable(CF_UNICODETEXT)) return ClipboardCapture::Ignored;
    if (!OpenClipboard(owner_)) return ClipboardCapture::Busy;
    CloseClipboardScope close;
    auto data = GetClipboardData(CF_UNICODETEXT);
    if (!data) return ClipboardCapture::Ignored;
    const auto capacity = GlobalSize(data) / sizeof(wchar_t);
    if (capacity == 0) return ClipboardCapture::Ignored;
    const auto* text = static_cast<const wchar_t*>(GlobalLock(data));
    if (!text) return ClipboardCapture::Ignored;
    // Bound both scan and allocation; skip oversized content rather than truncate a later paste.
    const std::size_t limit = (std::min)(capacity, ClipboardHistory::maxUtf16Units + 1);
    std::size_t length = 0;
    while (length < limit && text[length]) ++length;
    std::u16string copy;
    if (length < limit && length <= ClipboardHistory::maxUtf16Units) {
        copy.reserve(length);
        for (std::size_t i = 0; i < length; ++i) copy.push_back(static_cast<char16_t>(text[i]));
    }
    GlobalUnlock(data);
    return history_.add(std::move(copy))?ClipboardCapture::Added:ClipboardCapture::Ignored;
}
bool ClipboardService::copy(std::size_t index) {
    if (index >= history_.size()) return false;
    const auto text = wide(history_.at(index));
    const auto bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!memory) return false;
    void* destination = GlobalLock(memory);
    if (!destination) { GlobalFree(memory); return false; }
    std::memcpy(destination, text.c_str(), bytes); GlobalUnlock(memory);
    if (!OpenClipboard(owner_)) { GlobalFree(memory); return false; }
    bool success = false;
    if (EmptyClipboard()) success = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
    if (!success) GlobalFree(memory); // The OS owns successful transfers only.
    CloseClipboard();
    if (success) ownSequence_ = GetClipboardSequenceNumber();
    return success;
}
}
