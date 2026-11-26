#pragma once
#include <windows.h>

namespace nort::slate {
inline constexpr COLORREF kBackground = RGB(16, 17, 24);
inline constexpr COLORREF kSurface = RGB(30, 33, 48);
inline constexpr COLORREF kElevated = RGB(48, 52, 69);
inline constexpr COLORREF kText = RGB(245, 246, 250);
inline constexpr COLORREF kMuted = RGB(154, 158, 175);
inline constexpr COLORREF kBorder = RGB(54, 58, 76);
inline constexpr wchar_t kTypeface[] = L"Segoe UI Variable Text";
}
