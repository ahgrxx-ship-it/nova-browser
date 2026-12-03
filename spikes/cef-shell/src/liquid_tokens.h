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
// Palette (Obsidian #09090B, Carbon #111113, Graphite #1B1B1E, Smoke #303034,
//          Silver #D6D6D8, Text #F5F5F5, Muted #A7A7AB)
// ---------------------------------------------------------------------------
inline constexpr D2D1_COLOR_F kObsidian{0.035294f, 0.035294f, 0.043137f, 1.0f};   // #09090B
inline constexpr D2D1_COLOR_F kCarbon{0.066667f, 0.066667f, 0.074510f, 1.0f};     // #111113
inline constexpr D2D1_COLOR_F kGraphite{0.105882f, 0.105882f, 0.117647f, 1.0f};   // #1B1B1E
inline constexpr D2D1_COLOR_F kSmoke{0.188235f, 0.188235f, 0.203922f, 1.0f};      // #303034
inline constexpr D2D1_COLOR_F kSilver{0.839216f, 0.839216f, 0.847059f, 1.0f};     // #D6D6D8
inline constexpr D2D1_COLOR_F kText{0.960784f, 0.960784f, 0.960784f, 1.0f};       // #F5F5F5
inline constexpr D2D1_COLOR_F kMuted{0.654902f, 0.654902f, 0.670588f, 1.0f};      // #A7A7AB

// Aliases for backward compatibility with existing code paths.
inline constexpr D2D1_COLOR_F kCanvas = kObsidian;
inline constexpr D2D1_COLOR_F kSurface = kCarbon;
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

// Backward compatibility aliases.
inline constexpr COLORREF kCanvasRef = kObsidianRef;
inline constexpr COLORREF kSurfaceRef = kCarbonRef;
// M0088: the address field is dark glass on either canvas, so the edit control's
// background must be the field's own lower stop — not the graphite of the chrome
// behind it, which left the text sitting on a lighter rectangle.
inline constexpr COLORREF kFieldRef = RGB(16, 16, 20);
// M0088: the tab strip's band. Slightly darker than the toolbar below it, so the
// strip reads as a recessed shelf and the active plate as the one raised object.
inline constexpr COLORREF kStripRef = RGB(10, 10, 13);
inline constexpr COLORREF kHairlineRef = RGB(30, 30, 36);
inline constexpr COLORREF kCrystalRef = kFieldRef;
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
  // M0088: the chrome breathes. 44 gives the strip a full 32 px row with 6 px
  // above and below, which is what a plate needs to read as raised rather than
  // squeezed; 46 gives the toolbar room for a 34 px field.
  static constexpr int kTabRow = 44;
  static constexpr int kToolbarRow = 46;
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