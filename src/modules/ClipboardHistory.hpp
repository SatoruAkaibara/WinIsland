#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>

namespace island {
class ClipboardHistory {
public:
    static constexpr std::size_t maxItems = 15, maxUtf16Units = 2048;
    bool add(std::u16string text) {
        if (text.empty() || text.size() > maxUtf16Units) return false;
        const auto old = std::find(items_.begin(), items_.end(), text);
        if (old == items_.begin() && old != items_.end()) return false;
        if (old != items_.end()) items_.erase(old);
        items_.push_front(std::move(text));
        if (items_.size() > maxItems) items_.pop_back();
        return true;
    }
    void clear() { items_.clear(); }
    std::size_t size() const { return items_.size(); }
    const std::u16string& at(std::size_t index) const { return items_.at(index); }
private:
    std::deque<std::u16string> items_;
};
}
