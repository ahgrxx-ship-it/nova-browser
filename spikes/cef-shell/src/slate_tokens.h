#pragma once
#include <windows.h>

namespace nort::slate {
// MONOCHROME palette (M0085). One neutral ramp from obsidian to pearl, no hue.
// These mirrors keep every dialog and panel on the same surfaces, accent and
// type scale as the native chrome, without duplicating colour values across
// files. The accent is silver, never blue: selection and focus read as light,
// not as a foreign colour.
inline constexpr COLORREF kBackground = RGB(12, 12, 14);   // obsidian
inline constexpr COLORREF kSurface = RGB(24, 24, 27);      // graphite
inline constexpr COLORREF kElevated = RGB(38, 38, 42);     // smoke
inline constexpr COLORREF kAccent = RGB(214, 214, 216);    // silver
inline constexpr COLORREF kSelection = RGB(48, 48, 52);    // graphite light
inline constexpr COLORREF kText = RGB(245, 245, 245);      // pearl
inline constexpr COLORREF kMuted = RGB(167, 167, 171);     // silver muted
inline constexpr COLORREF kBorder = RGB(58, 58, 62);       // graphite edge
inline constexpr wchar_t kTypeface[] = L"Segoe UI Variable Text";
}
