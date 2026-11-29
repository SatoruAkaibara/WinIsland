#pragma once
#include <array>
#include <cstdint>
namespace island {
struct Theme { const wchar_t* name; std::uint32_t surface, raised, text, muted, accent, border; };
inline constexpr std::array<Theme, 5> themes{{
    {L"Obsidian", 0x000000, 0x1C1C1E, 0xFFFFFF, 0x8E8E93, 0xFFFFFF, 0x1C1C1E},
    {L"Graphite", 0x18181B, 0x29292E, 0xF5F5F7, 0xA1A1AA, 0xDBE2ED, 0x3F3F46},
    {L"Slate", 0x1E293B, 0x334155, 0xF8FAFC, 0xA9BCD0, 0xBAE6FD, 0x475569},
    {L"Nord", 0x2E3440, 0x3B4252, 0xECEFF4, 0xB7C2D3, 0x88C0D0, 0x4C566A},
    {L"Porcelain", 0xF8FAFC, 0xE8EDF3, 0x18181B, 0x61616D, 0x334155, 0xCDD4DE}
}};
}
