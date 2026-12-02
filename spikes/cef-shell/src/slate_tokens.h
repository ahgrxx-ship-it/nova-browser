#pragma once
#include <windows.h>

namespace nort::slate {
// Liquid Signature palette (MISSION-018). These mirrors keep the existing
// dialogs and panels on the same surfaces, accent and type scale as the native
// chrome, without duplicating colour values across files.
inline constexpr COLORREF kBackground = RGB(9, 10, 13);
inline constexpr COLORREF kSurface = RGB(21, 22, 29);
inline constexpr COLORREF kElevated = RGB(32, 35, 46);
inline constexpr COLORREF kAccent = RGB(82, 104, 217);
inline constexpr COLORREF kSelection = RGB(40, 45, 64);
inline constexpr COLORREF kText = RGB(245, 246, 250);
inline constexpr COLORREF kMuted = RGB(150, 153, 173);
inline constexpr COLORREF kBorder = RGB(52, 57, 74);
inline constexpr wchar_t kTypeface[] = L"Segoe UI Variable Text";
}
