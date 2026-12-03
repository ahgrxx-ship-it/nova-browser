#pragma once

// NORT Liquid design tokens (M0020 Liquid Revolution).
//
// One source of truth for the graphical shell. Values follow the NORT Liquid
// direction: obsidian, carbon, graphite, smoke, silver, text, muted.
// No blue accent. Static gradients, system backdrop only. Repaint on demand.
//
// Rules:
//  * Windows high-contrast colours always win over these tokens.
//  * The compass stays the product mark; these tokens never replace it.
//  * Effects are static gradients and one system backdrop. Repaint on demand.

#include <d2d1.h>
#include <windows.h>

namespace nort::liquid {

// ---------------------------------------------------------------------------
// MONOCHROME palette (M0084). Founder art direction: pearl white, silver,
// smoke grey, graphite, obsidian, deep black. No blue, no neon.
//   Deep black  #08090A · Obsidian #101113 · Graphite #252525
//   Smoke grey  #A0A0A0 · Silver   #D8D8D8 · Pearl    #F7F7F7
// The historical Liquid names are kept as aliases so every existing call site
// keeps compiling while the whole shell shifts to the MONOCHROME hues.
// ---------------------------------------------------------------------------
inline constexpr D2D1_COLOR_F kDeepBlack{0.031373f, 0.035294f, 0.039216f, 1.0f};  // #08090A
inline constexpr D2D1_COLOR_F kObsidian{0.062745f, 0.066667f, 0.074510f, 1.0f};   // #101113
inline constexpr D2D1_COLOR_F kCarbon{0.090196f, 0.094118f, 0.101961f, 1.0f};     // #17181A (derived)
inline constexpr D2D1_COLOR_F kGraphite{0.145098f, 0.145098f, 0.145098f, 1.0f};   // #252525
inline constexpr D2D1_COLOR_F kSmoke{0.172549f, 0.172549f, 0.180392f, 1.0f};      // #2C2C2E (elevated)
inline constexpr D2D1_COLOR_F kSilver{0.847059f, 0.847059f, 0.847059f, 1.0f};     // #D8D8D8
inline constexpr D2D1_COLOR_F kText{0.968627f, 0.968627f, 0.968627f, 1.0f};       // #F7F7F7
inline constexpr D2D1_COLOR_F kMuted{0.627451f, 0.627451f, 0.627451f, 1.0f};      // #A0A0A0

// Aliases for backward compatibility with existing code paths.
inline constexpr D2D1_COLOR_F kCanvas = kDeepBlack;
inline constexpr D2D1_COLOR_F kSurface = kObsidian;
inline constexpr D2D1_COLOR_F kCrystal = kGraphite;

// Derived material layers.
inline constexpr D2D1_COLOR_F kHairline{1.0f, 1.0f, 1.0f, 0.07f};
inline constexpr D2D1_COLOR_F kHairlineSoft{1.0f, 1.0f, 1.0f, 0.04f};
inline constexpr D2D1_COLOR_F kSheen{1.0f, 1.0f, 1.0f, 0.08f};
inline constexpr D2D1_COLOR_F kSheenSoft{1.0f, 1.0f, 1.0f, 0.03f};
inline constexpr D2D1_COLOR_F kAccentSoft{0.839216f, 0.839216f, 0.847059f, 0.18f}; // Silver tint
inline constexpr D2D1_COLOR_F kAccentGlow{0.839216f, 0.839216f, 0.847059f, 0.10f}; // Silver tint
inline constexpr D2D1_COLOR_F kDanger{0.937255f, 0.360784f, 0.400000f, 1.0f};
inline constexpr D2D1_COLOR_F kSuccess{0.309804f, 0.831373f, 0.603922f, 1.0f};

// GDI mirrors used by the existing owner-drawn controls.
inline constexpr COLORREF ToColorRef(const D2D1_COLOR_F& c) {
  return RGB(static_cast<int>(c.r * 255.0f + 0.5f),
             static_cast<int>(c.g * 255.0f + 0.5f),
             static_cast<int>(c.b * 255.0f + 0.5f));
}
inline constexpr COLORREF kObsidianRef = ToColorRef(kObsidian);
inline constexpr COLORREF kCarbonRef = ToColorRef(kCarbon);
inline constexpr COLORREF kGraphiteRef = ToColorRef(kGraphite);
inline constexpr COLORREF kSmokeRef = ToColorRef(kSmoke);
inline constexpr COLORREF kSilverRef = ToColorRef(kSilver);
inline constexpr COLORREF kTextRef = ToColorRef(kText);
inline constexpr COLORREF kMutedRef = ToColorRef(kMuted);
inline constexpr COLORREF kDeepBlackRef = ToColorRef(kDeepBlack);

// Backward compatibility aliases.
inline constexpr COLORREF kCanvasRef = kObsidianRef;
inline constexpr COLORREF kSurfaceRef = kCarbonRef;
inline constexpr COLORREF kCrystalRef = kGraphiteRef;
inline constexpr COLORREF kAccentRef = kSilverRef;

// Inverse of ToColorRef, used when a control supplies a GDI colour.
inline D2D1_COLOR_F FromColorRef(COLORREF color) {
  return D2D1::ColorF(GetRValue(color) / 255.0f, GetGValue(color) / 255.0f,
                      GetBValue(color) / 255.0f, 1.0f);
}

// ---------------------------------------------------------------------------
// Geometry. All values are logical pixels at 96 DPI.
// ---------------------------------------------------------------------------
struct Metrics {
  static constexpr int kTabRow = 40;
  static constexpr int kToolbarRow = 44;
  static constexpr int kToolbar = kTabRow + kToolbarRow;
  static constexpr int kControl = 32;
  static constexpr int kRadiusPill = 10;
  static constexpr int kRadiusCapsule = 16;
  static constexpr int kRadiusPanel = 14;
  static constexpr int kSpacing = 4;
  static constexpr int kGutter = 8;
  // Island metrics
  static constexpr int kIslandHeight = 52;
  static constexpr int kIslandPadding = 12;
  static constexpr int kIslandIconSize = 20;
  static constexpr int kIslandGap = 8;
};

// ---------------------------------------------------------------------------
// MONOCHROME scale (M0084). One coherent rhythm for every agent.
// Spacing 4/8/12/16/24/32 · radii · motion durations · type.
// ---------------------------------------------------------------------------
struct Scale {
  // Spacing (DIP @96): 4, 8, 12, 16, 24, 32.
  static constexpr int kSpace1 = 4;
  static constexpr int kSpace2 = 8;
  static constexpr int kSpace3 = 12;
  static constexpr int kSpace4 = 16;
  static constexpr int kSpace5 = 24;
  static constexpr int kSpace6 = 32;
  // Radii.
  static constexpr int kRadiusControl = 10;
  static constexpr int kRadiusField = 12;
  static constexpr int kRadiusCard = 16;
  static constexpr int kRadiusSheet = 20;
  static constexpr int kRadiusPill = 999;
  // Motion (ms).
  static constexpr int kDurInstant = 80;
  static constexpr int kDurFast = 120;
  static constexpr int kDurBase = 180;
  static constexpr int kDurSlow = 280;
  // Type scale (px @96).
  static constexpr int kTypeCaption = 12;
  static constexpr int kTypeBody = 15;
  static constexpr int kTypeTitle = 20;
  static constexpr int kTypeDisplay = 64;
};

// Windows-native modern type stack preferred by the MONOCHROME direction.
inline constexpr wchar_t kFontFamily[] = L"\"Segoe UI Variable Display\", \"Segoe UI\", system-ui, sans-serif";

// Material switches. A user can force the light material for low-end
// machines with NORT_LIQUID=performance; the default is the full glass look.
enum class Quality { Glass, Performance };

inline Quality MaterialQuality() {
  static const Quality quality = [] {
    wchar_t value[24]{};
    const auto length = GetEnvironmentVariableW(L"NORT_LIQUID", value, 24);
    if (length > 0 && length < 24) {
      if (lstrcmpiW(value, L"performance") == 0 || lstrcmpiW(value, L"off") == 0 ||
          lstrcmpiW(value, L"0") == 0 || lstrcmpiW(value, L"light") == 0) {
        return Quality::Performance;
      }
    }
    return Quality::Glass;
  }();
  return quality;
}

inline bool GlassEnabled() { return MaterialQuality() == Quality::Glass; }

inline float Px(float value, UINT dpi) {
  return value * static_cast<float>(dpi) / 96.0f;
}

inline D2D1_COLOR_F Alpha(const D2D1_COLOR_F& color, float alpha) {
  return D2D1::ColorF(color.r, color.g, color.b, alpha);
}

inline D2D1_COLOR_F Mix(const D2D1_COLOR_F& a, const D2D1_COLOR_F& b, float t) {
  return D2D1::ColorF(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
                      a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t);
}

// The vertical tint used by the chrome and flyouts: a dark graphite surface
// that gets slightly lighter at the top, like light entering a pane of glass.
inline D2D1_COLOR_F GlassTop() { return Mix(kGraphite, kCarbon, 0.15f); }
inline D2D1_COLOR_F GlassBottom() { return Mix(kObsidian, kGraphite, 0.25f); }

}  // namespace nort::liquid