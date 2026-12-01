#pragma once

// NORT Liquid design tokens (MISSION-018).
//
// One source of truth for the graphical shell. Values follow the NORT Liquid
// direction: deep black-blue surfaces, translucent crystal, a single blue
// accent and a restrained, static material. No animated or recomputed blur is
// introduced here; the heavy material is delegated to the system compositor.
//
// Rules kept from NORT-DESIGN-SYSTEM.md and AGENTS.md:
//  * Windows high-contrast colours always win over these tokens.
//  * The compass stays the product mark; these tokens never replace it.
//  * Effects are static gradients and one system backdrop. Repaint on demand.

#include <d2d1.h>
#include <windows.h>

namespace nort::liquid {

// ---------------------------------------------------------------------------
// Palette (#090A0D, #15161D, #20232E, #10184D, #5268D9, #F5F6FA, #9699AD)
// ---------------------------------------------------------------------------
inline constexpr D2D1_COLOR_F kCanvas{0.035294f, 0.039216f, 0.050980f, 1.0f};
inline constexpr D2D1_COLOR_F kSurface{0.082353f, 0.086275f, 0.113725f, 1.0f};
inline constexpr D2D1_COLOR_F kCrystal{0.125490f, 0.137255f, 0.180392f, 1.0f};
inline constexpr D2D1_COLOR_F kDeepBlue{0.062745f, 0.094118f, 0.301961f, 1.0f};
inline constexpr D2D1_COLOR_F kAccent{0.321569f, 0.407843f, 0.850980f, 1.0f};
inline constexpr D2D1_COLOR_F kText{0.960784f, 0.964706f, 0.980392f, 1.0f};
inline constexpr D2D1_COLOR_F kMuted{0.588235f, 0.600000f, 0.678431f, 1.0f};

// Derived material layers.
inline constexpr D2D1_COLOR_F kHairline{1.0f, 1.0f, 1.0f, 0.075f};
inline constexpr D2D1_COLOR_F kHairlineSoft{1.0f, 1.0f, 1.0f, 0.045f};
inline constexpr D2D1_COLOR_F kSheen{1.0f, 1.0f, 1.0f, 0.10f};
inline constexpr D2D1_COLOR_F kSheenSoft{1.0f, 1.0f, 1.0f, 0.04f};
inline constexpr D2D1_COLOR_F kAccentSoft{0.321569f, 0.407843f, 0.850980f, 0.22f};
inline constexpr D2D1_COLOR_F kAccentGlow{0.321569f, 0.407843f, 0.850980f, 0.12f};
inline constexpr D2D1_COLOR_F kDanger{0.937255f, 0.360784f, 0.400000f, 1.0f};
inline constexpr D2D1_COLOR_F kSuccess{0.309804f, 0.831373f, 0.603922f, 1.0f};

// GDI mirrors used by the existing owner-drawn controls.
inline constexpr COLORREF ToColorRef(const D2D1_COLOR_F& c) {
  return RGB(static_cast<int>(c.r * 255.0f + 0.5f),
             static_cast<int>(c.g * 255.0f + 0.5f),
             static_cast<int>(c.b * 255.0f + 0.5f));
}
inline constexpr COLORREF kCanvasRef = ToColorRef(kCanvas);
inline constexpr COLORREF kSurfaceRef = ToColorRef(kSurface);
inline constexpr COLORREF kCrystalRef = ToColorRef(kCrystal);
inline constexpr COLORREF kAccentRef = ToColorRef(kAccent);
inline constexpr COLORREF kTextRef = ToColorRef(kText);
inline constexpr COLORREF kMutedRef = ToColorRef(kMuted);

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

// The vertical tint used by the chrome and flyouts: a dark crystal that gets
// slightly lighter at the top, like light entering a pane of glass.
inline D2D1_COLOR_F GlassTop() { return Mix(kCrystal, kDeepBlue, 0.18f); }
inline D2D1_COLOR_F GlassBottom() { return Mix(kCanvas, kCrystal, 0.35f); }

}  // namespace nort::liquid
