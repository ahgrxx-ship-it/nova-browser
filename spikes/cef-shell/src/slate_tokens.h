#pragma once
#include <windows.h>

namespace nort::slate {
inline constexpr COLORREF kBackground = RGB(9, 9, 9);
inline constexpr COLORREF kSurface = RGB(21, 21, 21);
inline constexpr COLORREF kElevated = RGB(36, 36, 36);
inline constexpr COLORREF kAccent = RGB(224, 224, 224);
inline constexpr COLORREF kSelection = RGB(48, 48, 48);
inline constexpr COLORREF kText = RGB(245, 245, 245);
inline constexpr COLORREF kMuted = RGB(160, 160, 160);
inline constexpr COLORREF kBorder = RGB(58, 58, 58);
inline constexpr wchar_t kTypeface[] = L"Segoe UI Variable Text";
}
