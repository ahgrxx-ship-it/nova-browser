#pragma once
#include <windows.h>

#include "monochrome.h"

namespace nort::slate {
// Compile-time mirrors of the Monochrome Spaces (M0086) Obsidian scheme, for
// code that cannot resolve a palette at runtime. The values come from
// nort::mono::tokens, so the chrome and the internal surfaces share one source
// of truth. Prefer mono::Resolve() in anything that is drawn per dialog.
inline constexpr COLORREF kBackground = mono::tokens::kObsidianCanvas;
inline constexpr COLORREF kSurface = mono::tokens::kObsidianSurface;
inline constexpr COLORREF kElevated = mono::tokens::kObsidianRaised;
inline constexpr COLORREF kSelection = mono::tokens::kObsidianSelected;
inline constexpr COLORREF kText = mono::tokens::kObsidianInk;
inline constexpr COLORREF kMuted = mono::tokens::kObsidianInkSoft;
inline constexpr COLORREF kBorder = mono::tokens::kObsidianLine;
// Silver is the only accent. The old blue is gone.
inline constexpr COLORREF kAccent = mono::tokens::kObsidianAccent;
inline constexpr wchar_t kTypeface[] = L"Segoe UI Variable Text";
}  // namespace nort::slate
