#pragma once
#include <windows.h>

#include "monochrome.h"

namespace nort::slate {
// MONOCHROME palette. One neutral ramp from obsidian to pearl, no hue: the
// accent is silver, never blue, so selection and focus read as light.
//
// The values come from nort::mono::tokens (M0086), so the chrome and the
// internal surfaces share one source of truth; M0085's literals were the same
// ramp written by hand, and two hand-kept ramps drift. Prefer mono::Resolve()
// in anything drawn per dialog.
inline constexpr COLORREF kBackground = mono::tokens::kObsidianCanvas;
inline constexpr COLORREF kSurface = mono::tokens::kObsidianSurface;
inline constexpr COLORREF kElevated = mono::tokens::kObsidianRaised;
inline constexpr COLORREF kSelection = mono::tokens::kObsidianSelected;
inline constexpr COLORREF kText = mono::tokens::kObsidianInk;
inline constexpr COLORREF kMuted = mono::tokens::kObsidianInkSoft;
inline constexpr COLORREF kBorder = mono::tokens::kObsidianLine;
inline constexpr COLORREF kAccent = mono::tokens::kObsidianAccent;
inline constexpr wchar_t kTypeface[] = L"Segoe UI Variable Text";
}  // namespace nort::slate
