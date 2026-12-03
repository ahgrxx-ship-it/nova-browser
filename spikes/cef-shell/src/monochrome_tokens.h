#pragma once

// Monochrome Spaces token values, free of Windows headers so the palette can be
// verified on any host. monochrome.h converts these to COLORREF; the contrast
// test in tests/monochrome_tokens_test.cpp reads them directly.
//
// Direction: pearl white, silver, smoke, graphite and obsidian. No hue in the
// chrome. The only accent is ink itself. Semantic tones are muted so a badge
// never reads as an alarm.

#include <algorithm>
#include <cmath>

namespace nort::mono {

struct Ink {
  unsigned char r;
  unsigned char g;
  unsigned char b;
};

// COLORREF layout is 0x00BBGGRR.
constexpr unsigned long ColorRef(Ink value) {
  return static_cast<unsigned long>(value.r) |
         (static_cast<unsigned long>(value.g) << 8) |
         (static_cast<unsigned long>(value.b) << 16);
}

namespace ink {

// Pearl (light scheme)
inline constexpr Ink kPearlCanvas{246, 246, 244};    // #F6F6F4
inline constexpr Ink kPearlSurface{255, 255, 255};
inline constexpr Ink kPearlRaised{251, 251, 250};
inline constexpr Ink kPearlSunken{239, 239, 236};
inline constexpr Ink kPearlSmoke{220, 220, 214};
inline constexpr Ink kPearlLine{230, 230, 225};
inline constexpr Ink kPearlInk{20, 20, 22};          // #141416
inline constexpr Ink kPearlInkSoft{90, 90, 95};      // graphite
inline constexpr Ink kPearlInkMuted{108, 108, 114};  // smoke, still AA on pearl
inline constexpr Ink kPearlAccent{28, 28, 31};
inline constexpr Ink kPearlOnAccent{250, 250, 248};
inline constexpr Ink kPearlHover{240, 240, 237};
inline constexpr Ink kPearlSelected{231, 231, 226};
inline constexpr Ink kPearlFocus{110, 110, 115};
inline constexpr Ink kPearlSuccess{61, 107, 82};
inline constexpr Ink kPearlWarn{122, 90, 40};
inline constexpr Ink kPearlDanger{140, 48, 51};
inline constexpr Ink kPearlSuccessSoft{235, 241, 236};
inline constexpr Ink kPearlWarnSoft{245, 240, 231};
inline constexpr Ink kPearlDangerSoft{245, 235, 235};

// Obsidian (dark scheme)
inline constexpr Ink kObsidianCanvas{10, 10, 11};      // #0A0A0B
inline constexpr Ink kObsidianSurface{17, 17, 18};     // #111112
inline constexpr Ink kObsidianRaised{23, 23, 26};
inline constexpr Ink kObsidianSunken{13, 13, 15};
inline constexpr Ink kObsidianSmoke{42, 42, 46};
inline constexpr Ink kObsidianLine{38, 38, 42};
inline constexpr Ink kObsidianInk{244, 244, 242};      // #F4F4F2
inline constexpr Ink kObsidianInkSoft{168, 168, 172};
inline constexpr Ink kObsidianInkMuted{140, 140, 146};
inline constexpr Ink kObsidianAccent{216, 216, 214};   // silver
inline constexpr Ink kObsidianOnAccent{11, 11, 12};
inline constexpr Ink kObsidianHover{27, 27, 30};
inline constexpr Ink kObsidianSelected{35, 35, 39};
inline constexpr Ink kObsidianFocus{216, 216, 214};
inline constexpr Ink kObsidianSuccess{142, 186, 158};
inline constexpr Ink kObsidianWarn{196, 168, 118};
inline constexpr Ink kObsidianDanger{214, 138, 140};
inline constexpr Ink kObsidianSuccessSoft{24, 32, 27};
inline constexpr Ink kObsidianWarnSoft{33, 29, 22};
inline constexpr Ink kObsidianDangerSoft{36, 24, 25};

}  // namespace ink

// WCAG 2.1 relative luminance and contrast ratio. Used by the design-system test
// so a palette change cannot quietly drop a text pair below AA.
inline double Channel(unsigned char value) {
  const double srgb = static_cast<double>(value) / 255.0;
  return srgb <= 0.03928 ? srgb / 12.92 : std::pow((srgb + 0.055) / 1.055, 2.4);
}

inline double Luminance(Ink color) {
  return 0.2126 * Channel(color.r) + 0.7152 * Channel(color.g) + 0.0722 * Channel(color.b);
}

inline double Contrast(Ink a, Ink b) {
  const double first = Luminance(a);
  const double second = Luminance(b);
  const double lighter = std::max(first, second);
  const double darker = std::min(first, second);
  return (lighter + 0.05) / (darker + 0.05);
}

}  // namespace nort::mono
