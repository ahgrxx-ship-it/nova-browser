#pragma once
#include <windows.h>

namespace nort::slate {
inline constexpr COLORREF kBackground = RGB(9, 10, 13);
inline constexpr COLORREF kSurface = RGB(21, 22, 29);
inline constexpr COLORREF kElevated = RGB(32, 35, 46);
inline constexpr COLORREF kAccent = RGB(82, 104, 217);
inline constexpr COLORREF kSelection = RGB(29, 37, 64);
inline constexpr COLORREF kText = RGB(245, 246, 250);
inline constexpr COLORREF kMuted = RGB(150, 153, 173);
inline constexpr COLORREF kBorder = RGB(43, 47, 61);
inline constexpr wchar_t kTypeface[] = L"Segoe UI Variable Text";
}
