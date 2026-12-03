#pragma once

// NORT Monochrome Spaces design system (M0086).
//
// One source of truth for the internal surfaces: history, favorites, privacy,
// downloads, profiles, settings, Feather, the import wizard and the command
// panel. The direction is pearl white, silver, smoke, graphite and obsidian:
// no hue in the chrome, no gradient noise, one accent (ink itself) and space
// that carries the hierarchy.
//
// Rules:
//  * Windows high-contrast colours always win over these tokens.
//  * Every measurement is a logical pixel; callers scale with Px().
//  * Colour never carries meaning alone: a badge also has a word, a state also
//    has a shape, a selection also has a rail.
//  * Animation is optional and disabled when the system asks for reduced
//    motion. Nothing here runs a timer or animates forever.
//  * These are the official tokens. Do not add a second palette.

#include "monochrome_tokens.h"

#include <windows.h>
#include <commctrl.h>

#include <algorithm>
#include <string>
#include <vector>

#ifndef SPI_GETCLIENTAREAANIMATION
#define SPI_GETCLIENTAREAANIMATION 0x1042
#endif

namespace nort::mono {

// ---------------------------------------------------------------------------
// Tokens
// ---------------------------------------------------------------------------

enum class Scheme { Light, Dark };

// Pearl (light) and Obsidian (dark). Both are full, independent schemes: a
// surface never borrows a colour from the other scheme.
struct Palette {
  bool dark = true;
  bool contrast = false;

  COLORREF canvas;    // window background
  COLORREF surface;   // card / list body
  COLORREF raised;    // hovered or elevated card
  COLORREF sunken;    // inset fields, empty states
  COLORREF smoke;     // mid greys (images, rails)
  COLORREF line;      // hairline separators
  COLORREF ink;       // primary text, and the accent
  COLORREF inkSoft;   // secondary text
  COLORREF inkMuted;  // tertiary text, labels
  COLORREF accent;    // selection rail, primary fill
  COLORREF onAccent;  // text on the accent fill
  COLORREF hover;
  COLORREF selected;
  COLORREF focus;
  COLORREF success;   // muted semantic tones, never a saturated signal
  COLORREF warn;
  COLORREF danger;
  COLORREF successSoft;
  COLORREF warnSoft;
  COLORREF dangerSoft;
};

// The official token values. Both schemes are declared here once; the palette
// builders and the compile-time mirrors in slate_tokens.h read from this block.
namespace tokens {
// COLORREF mirrors of the single source in monochrome_tokens.h.
inline constexpr COLORREF kPearlCanvas = ColorRef(ink::kPearlCanvas);
inline constexpr COLORREF kPearlSurface = ColorRef(ink::kPearlSurface);
inline constexpr COLORREF kPearlRaised = ColorRef(ink::kPearlRaised);
inline constexpr COLORREF kPearlSunken = ColorRef(ink::kPearlSunken);
inline constexpr COLORREF kPearlSmoke = ColorRef(ink::kPearlSmoke);
inline constexpr COLORREF kPearlLine = ColorRef(ink::kPearlLine);
inline constexpr COLORREF kPearlInk = ColorRef(ink::kPearlInk);
inline constexpr COLORREF kPearlInkSoft = ColorRef(ink::kPearlInkSoft);
inline constexpr COLORREF kPearlInkMuted = ColorRef(ink::kPearlInkMuted);
inline constexpr COLORREF kPearlAccent = ColorRef(ink::kPearlAccent);
inline constexpr COLORREF kPearlOnAccent = ColorRef(ink::kPearlOnAccent);
inline constexpr COLORREF kPearlHover = ColorRef(ink::kPearlHover);
inline constexpr COLORREF kPearlSelected = ColorRef(ink::kPearlSelected);
inline constexpr COLORREF kPearlFocus = ColorRef(ink::kPearlFocus);
inline constexpr COLORREF kPearlSuccess = ColorRef(ink::kPearlSuccess);
inline constexpr COLORREF kPearlWarn = ColorRef(ink::kPearlWarn);
inline constexpr COLORREF kPearlDanger = ColorRef(ink::kPearlDanger);
inline constexpr COLORREF kPearlSuccessSoft = ColorRef(ink::kPearlSuccessSoft);
inline constexpr COLORREF kPearlWarnSoft = ColorRef(ink::kPearlWarnSoft);
inline constexpr COLORREF kPearlDangerSoft = ColorRef(ink::kPearlDangerSoft);
inline constexpr COLORREF kObsidianCanvas = ColorRef(ink::kObsidianCanvas);
inline constexpr COLORREF kObsidianSurface = ColorRef(ink::kObsidianSurface);
inline constexpr COLORREF kObsidianRaised = ColorRef(ink::kObsidianRaised);
inline constexpr COLORREF kObsidianSunken = ColorRef(ink::kObsidianSunken);
inline constexpr COLORREF kObsidianSmoke = ColorRef(ink::kObsidianSmoke);
inline constexpr COLORREF kObsidianLine = ColorRef(ink::kObsidianLine);
inline constexpr COLORREF kObsidianInk = ColorRef(ink::kObsidianInk);
inline constexpr COLORREF kObsidianInkSoft = ColorRef(ink::kObsidianInkSoft);
inline constexpr COLORREF kObsidianInkMuted = ColorRef(ink::kObsidianInkMuted);
inline constexpr COLORREF kObsidianAccent = ColorRef(ink::kObsidianAccent);
inline constexpr COLORREF kObsidianOnAccent = ColorRef(ink::kObsidianOnAccent);
inline constexpr COLORREF kObsidianHover = ColorRef(ink::kObsidianHover);
inline constexpr COLORREF kObsidianSelected = ColorRef(ink::kObsidianSelected);
inline constexpr COLORREF kObsidianFocus = ColorRef(ink::kObsidianFocus);
inline constexpr COLORREF kObsidianSuccess = ColorRef(ink::kObsidianSuccess);
inline constexpr COLORREF kObsidianWarn = ColorRef(ink::kObsidianWarn);
inline constexpr COLORREF kObsidianDanger = ColorRef(ink::kObsidianDanger);
inline constexpr COLORREF kObsidianSuccessSoft = ColorRef(ink::kObsidianSuccessSoft);
inline constexpr COLORREF kObsidianWarnSoft = ColorRef(ink::kObsidianWarnSoft);
inline constexpr COLORREF kObsidianDangerSoft = ColorRef(ink::kObsidianDangerSoft);
}  // namespace tokens

inline Palette Pearl() {
  Palette p;
  p.dark = false;
  p.canvas = tokens::kPearlCanvas;
  p.surface = tokens::kPearlSurface;
  p.raised = tokens::kPearlRaised;
  p.sunken = tokens::kPearlSunken;
  p.smoke = tokens::kPearlSmoke;
  p.line = tokens::kPearlLine;
  p.ink = tokens::kPearlInk;
  p.inkSoft = tokens::kPearlInkSoft;
  p.inkMuted = tokens::kPearlInkMuted;
  p.accent = tokens::kPearlAccent;
  p.onAccent = tokens::kPearlOnAccent;
  p.hover = tokens::kPearlHover;
  p.selected = tokens::kPearlSelected;
  p.focus = tokens::kPearlFocus;
  p.success = tokens::kPearlSuccess;
  p.warn = tokens::kPearlWarn;
  p.danger = tokens::kPearlDanger;
  p.successSoft = tokens::kPearlSuccessSoft;
  p.warnSoft = tokens::kPearlWarnSoft;
  p.dangerSoft = tokens::kPearlDangerSoft;
  return p;
}

inline Palette Obsidian() {
  Palette p;
  p.dark = true;
  p.canvas = tokens::kObsidianCanvas;
  p.surface = tokens::kObsidianSurface;
  p.raised = tokens::kObsidianRaised;
  p.sunken = tokens::kObsidianSunken;
  p.smoke = tokens::kObsidianSmoke;
  p.line = tokens::kObsidianLine;
  p.ink = tokens::kObsidianInk;
  p.inkSoft = tokens::kObsidianInkSoft;
  p.inkMuted = tokens::kObsidianInkMuted;
  p.accent = tokens::kObsidianAccent;
  p.onAccent = tokens::kObsidianOnAccent;
  p.hover = tokens::kObsidianHover;
  p.selected = tokens::kObsidianSelected;
  p.focus = tokens::kObsidianFocus;
  p.success = tokens::kObsidianSuccess;
  p.warn = tokens::kObsidianWarn;
  p.danger = tokens::kObsidianDanger;
  p.successSoft = tokens::kObsidianSuccessSoft;
  p.warnSoft = tokens::kObsidianWarnSoft;
  p.dangerSoft = tokens::kObsidianDangerSoft;
  return p;
}

inline bool HighContrast() {
  HIGHCONTRASTW contrast{sizeof(HIGHCONTRASTW), 0, nullptr};
  return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
         (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
}

// The Windows "Choose your default app mode" preference, read once per call so
// a settings change is picked up on the next repaint. NORT_MONO=light|dark
// lets QA pin a scheme without touching the profile.
inline Scheme SystemScheme() {
  wchar_t forced[16]{};
  const auto forced_length = GetEnvironmentVariableW(L"NORT_MONO", forced, 16);
  if (forced_length > 0 && forced_length < 16) {
    if (lstrcmpiW(forced, L"light") == 0) return Scheme::Light;
    if (lstrcmpiW(forced, L"dark") == 0) return Scheme::Dark;
  }
  DWORD light = 0;
  DWORD bytes = sizeof(light);
  if (RegGetValueW(HKEY_CURRENT_USER,
                   L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                   L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &bytes) ==
          ERROR_SUCCESS &&
      light == 1) {
    return Scheme::Light;
  }
  return Scheme::Dark;
}

inline Palette Resolve() {
  if (HighContrast()) {
    Palette p = SystemScheme() == Scheme::Light ? Pearl() : Obsidian();
    p.contrast = true;
    return p;
  }
  return SystemScheme() == Scheme::Light ? Pearl() : Obsidian();
}

// Respects "Show animations in Windows" and high contrast.
inline bool MotionAllowed() {
  if (HighContrast()) return false;
  BOOL animations = TRUE;
  if (!SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0)) return true;
  return animations != FALSE;
}

inline int Px(HWND window, int logical) {
  UINT dpi = window ? GetDpiForWindow(window) : 96;
  if (!dpi) dpi = 96;
  return MulDiv(logical, static_cast<int>(dpi), 96);
}

inline COLORREF MixColor(COLORREF a, COLORREF b, float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  const auto mix = [t](int x, int y) {
    return static_cast<unsigned>(static_cast<float>(x) +
                                 (static_cast<float>(y) - static_cast<float>(x)) * t + 0.5f);
  };
  return RGB(mix(GetRValue(a), GetRValue(b)), mix(GetGValue(a), GetGValue(b)),
             mix(GetBValue(a), GetBValue(b)));
}

// ---------------------------------------------------------------------------
// Type and space
// ---------------------------------------------------------------------------

struct Type {
  static constexpr int kDisplay = 26;
  static constexpr int kTitle = 17;
  static constexpr int kBody = 13;
  static constexpr int kCaption = 11;
  static constexpr int kMono = 12;
};

struct Space {
  static constexpr int k1 = 4;
  static constexpr int k2 = 8;
  static constexpr int k3 = 12;
  static constexpr int k4 = 16;
  static constexpr int k5 = 24;
  static constexpr int k6 = 32;
};

struct Radius {
  static constexpr int kRow = 8;
  static constexpr int kCard = 12;
  static constexpr int kPanel = 16;
  static constexpr int kPill = 999;
};

struct Row_ {
  static constexpr int kSingle = 40;
  static constexpr int kDouble = 48;
  static constexpr int kGroup = 26;
};

inline HFONT MakeFont(HWND window, int logical, int weight, const wchar_t* face) {
  return CreateFontW(-Px(window, logical), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                     CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
}

// Owned by the dialog that creates it: one instance per dialog, deleted in its
// destructor. Segoe UI Variable is the Windows 11 face; Windows 10 falls back.
struct Fonts {
  HFONT display = nullptr;
  HFONT title = nullptr;
  HFONT body = nullptr;
  HFONT caption = nullptr;
  HFONT mono = nullptr;

  void Init(HWND window) {
    Destroy();
    display = MakeFont(window, Type::kDisplay, FW_SEMIBOLD, L"Segoe UI Variable Display");
    title = MakeFont(window, Type::kTitle, FW_SEMIBOLD, L"Segoe UI Variable Display");
    body = MakeFont(window, Type::kBody, FW_NORMAL, L"Segoe UI Variable Text");
    caption = MakeFont(window, Type::kCaption, FW_MEDIUM, L"Segoe UI Variable Text");
    mono = MakeFont(window, Type::kMono, FW_NORMAL, L"Cascadia Mono");
    if (!mono) mono = MakeFont(window, Type::kMono, FW_NORMAL, L"Consolas");
  }
  void Destroy() {
    for (HFONT* font : {&display, &title, &body, &caption, &mono}) {
      if (*font) DeleteObject(*font);
      *font = nullptr;
    }
  }
  ~Fonts() { Destroy(); }
};

// ---------------------------------------------------------------------------
// Primitives
// ---------------------------------------------------------------------------

inline void Fill(HDC dc, const RECT& bounds, COLORREF color) {
  const auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
  const auto previous = SetDCBrushColor(dc, color);
  FillRect(dc, &bounds, brush);
  SetDCBrushColor(dc, previous);
}

inline void Rounded(HDC dc, const RECT& bounds, COLORREF fill, COLORREF edge, int radius) {
  const auto old_pen = SelectObject(dc, GetStockObject(DC_PEN));
  const auto old_brush = SelectObject(dc, GetStockObject(DC_BRUSH));
  SetDCPenColor(dc, edge);
  SetDCBrushColor(dc, fill);
  RoundRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom, radius, radius);
  SelectObject(dc, old_brush);
  SelectObject(dc, old_pen);
}

inline void Label(HDC dc, const std::wstring& text, RECT bounds, COLORREF color,
                  HFONT font, UINT flags = DT_SINGLELINE | DT_VCENTER | DT_LEFT) {
  if (font) SelectObject(dc, font);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, color);
  DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &bounds,
            flags | DT_NOPREFIX);
}

inline int Measure(HDC dc, const std::wstring& text, HFONT font) {
  if (font) SelectObject(dc, font);
  SIZE size{};
  GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &size);
  return size.cx;
}

inline void Divider(HDC dc, const RECT& row, COLORREF line) {
  RECT hairline{row.left, (row.top + row.bottom) / 2, row.right, (row.top + row.bottom) / 2 + 1};
  Fill(dc, hairline, line);
}

inline void FocusRing(HDC dc, const RECT& bounds, int radius, const Palette& palette) {
  const auto old_pen = SelectObject(dc, GetStockObject(DC_PEN));
  const auto old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
  SetDCPenColor(dc, palette.focus);
  RoundRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom, radius, radius);
  SelectObject(dc, old_brush);
  SelectObject(dc, old_pen);
}

// ---------------------------------------------------------------------------
// Nocturne primitives (M0086.2)
//
// Depth without per-pixel blur: a vertical gradient, one light line on the top
// edge and two very quiet shadow rings. Every fill is a band, so a full repaint
// costs tens of GDI calls and no extra surface or timer. Window-level material
// still comes from DWM (liquid::ApplyMainWindow).
// ---------------------------------------------------------------------------

inline void Outline(HDC dc, const RECT& bounds, COLORREF edge, int radius) {
  const auto old_pen = SelectObject(dc, GetStockObject(DC_PEN));
  const auto old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
  SetDCPenColor(dc, edge);
  RoundRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom, radius, radius);
  SelectObject(dc, old_brush);
  SelectObject(dc, old_pen);
}

// A vertical gradient in a few bands. 24 steps is indistinguishable from a
// smooth ramp at card size and far cheaper than a DIB or D2D target per card.
inline void GradientV(HDC dc, const RECT& bounds, COLORREF top, COLORREF bottom,
                      int steps = 24) {
  const int height = bounds.bottom - bounds.top;
  if (height <= 0) return;
  steps = std::clamp(steps, 2, height);
  for (int i = 0; i < steps; ++i) {
    RECT band{bounds.left, bounds.top + height * i / steps, bounds.right,
              bounds.top + height * (i + 1) / steps};
    Fill(dc, band, MixColor(top, bottom, static_cast<float>(i) / (steps - 1)));
  }
}

// Gradient clipped to a rounded rectangle, then a hairline outline.
inline void GradientRound(HDC dc, const RECT& bounds, COLORREF top, COLORREF bottom,
                          COLORREF edge, int radius, int steps = 24) {
  const int saved = SaveDC(dc);
  const auto region = CreateRoundRectRgn(bounds.left, bounds.top, bounds.right + 1,
                                         bounds.bottom + 1, radius, radius);
  if (region) {
    SelectClipRgn(dc, region);
    GradientV(dc, bounds, top, bottom, steps);
    SelectClipRgn(dc, nullptr);
    DeleteObject(region);
  }
  RestoreDC(dc, saved);
  Outline(dc, bounds, edge, radius);
}

// A light line along the top edge, fading at both ends: the "edge of light"
// that gives the material its thickness.
inline void TopLight(HDC dc, const RECT& bounds, int radius, COLORREF color,
                     COLORREF end, int dpi) {
  const int inset = radius / 2 + MulDiv(1, dpi, 96);
  const RECT area{bounds.left + inset, bounds.top, bounds.right - inset,
                  bounds.top + std::max(1, MulDiv(1, dpi, 96))};
  if (area.right <= area.left) return;
  const int third = (area.right - area.left) / 3;
  RECT left{area.left, area.top, area.left + third, area.bottom};
  RECT middle{left.right, area.top, area.right - third, area.bottom};
  RECT right{middle.right, area.top, area.right, area.bottom};
  Fill(dc, left, MixColor(color, end, 0.65f));
  Fill(dc, middle, color);
  Fill(dc, right, MixColor(color, end, 0.65f));
}

[[nodiscard]] inline COLORREF HighlightColor(const Palette& p) {
  return p.dark ? MixColor(p.line, RGB(255, 255, 255), 0.42f)
                : MixColor(RGB(255, 255, 255), p.line, 0.25f);
}

[[nodiscard]] inline COLORREF ShadowColor(const Palette& p) {
  return p.dark ? MixColor(p.canvas, RGB(0, 0, 0), 0.55f)
                : MixColor(p.canvas, p.ink, 0.12f);
}

// Vector icon set. One 24-unit grid, 1.4 px stroke, drawn with GDI primitives
// so the panels do not ship a font, a bitmap atlas or an icon DLL. Size comes
// from the target rectangle; colour from the palette.
enum class Icon { None, History, Star, Download, Shield, Settings, Search, Close, Check,
                  Folder, Trash, External, Clock, Arrow, Home, Lock, Info, Alert, Refresh,
                  ChevronRight, User, Palette, Bell, Globe, Sliders, Pin, Spark };

inline void DrawIcon(HDC dc, const RECT& bounds, Icon icon, COLORREF color, int dpi) {
  if (icon == Icon::None) return;
  const float side = static_cast<float>(std::min(bounds.right - bounds.left,
                                                 bounds.bottom - bounds.top));
  if (side < 4.0f) return;
  const float x = bounds.left + (bounds.right - bounds.left - side) / 2.0f;
  const float y = bounds.top + (bounds.bottom - bounds.top - side) / 2.0f;
  const auto px = [&](float u) { return static_cast<int>(x + side * u / 24.0f + 0.5f); };
  const auto py = [&](float v) { return static_cast<int>(y + side * v / 24.0f + 0.5f); };
  const int saved = SaveDC(dc);
  const auto pen = CreatePen(PS_SOLID, std::max(1, MulDiv(1, dpi, 96) * 14 / 10), color);
  SelectObject(dc, pen ? pen : GetStockObject(DC_PEN));
  if (!pen) SetDCPenColor(dc, color);
  SelectObject(dc, GetStockObject(NULL_BRUSH));
  const auto line = [&](float x1, float y1, float x2, float y2) {
    MoveToEx(dc, px(x1), py(y1), nullptr);
    LineTo(dc, px(x2), py(y2));
  };
  switch (icon) {
    case Icon::History:
    case Icon::Clock: {
      Ellipse(dc, px(3.8f), py(3.8f), px(20.2f), py(20.2f));
      line(12, 7.6f, 12, 12.2f);
      line(12, 12.2f, 15.2f, 13.8f);
      break;
    }
    case Icon::Search: {
      Ellipse(dc, px(4.3f), py(4.3f), px(16.7f), py(16.7f));
      line(15.4f, 15.4f, 19.6f, 19.6f);
      break;
    }
    case Icon::Close: {
      line(7, 7, 17, 17);
      line(17, 7, 7, 17);
      break;
    }
    case Icon::Download: {
      line(12, 4, 12, 15);
      line(12, 15, 8, 11);
      line(12, 15, 16, 11);
      line(5, 20, 19, 20);
      break;
    }
    case Icon::Check: {
      line(5, 12.5f, 10, 17);
      line(10, 17, 19, 7.5f);
      break;
    }
    case Icon::Arrow: {
      line(4.5f, 12, 19, 12);
      line(19, 12, 13.5f, 6.5f);
      line(19, 12, 13.5f, 17.5f);
      break;
    }
    case Icon::Star: {
      const POINT points[10] = {
          {px(12), py(4)},     {px(14.35f), py(9.1f)}, {px(20), py(9.8f)},
          {px(15.8f), py(13.7f)}, {px(16.9f), py(19.3f)}, {px(12), py(16.6f)},
          {px(7.1f), py(19.3f)},  {px(8.2f), py(13.7f)}, {px(4), py(9.8f)},
          {px(9.65f), py(9.1f)}};
      Polyline(dc, points, 10);
      line(px(12), py(4), px(9.65f), py(9.1f));
      break;
    }
    case Icon::Shield: {
      const POINT points[5] = {{px(12), py(3.6f)}, {px(19), py(6.1f)},
                               {px(19), py(12.2f)}, {px(12), py(20.4f)},
                               {px(5), py(12.2f)}};
      Polyline(dc, points, 5);
      line(5, 6.1f, 12, 3.6f);
      line(9.4f, 12, 11.4f, 14);
      line(11.4f, 14, 14.9f, 9.4f);
      break;
    }
    case Icon::Folder: {
      line(3.8f, 7.2f, 10, 7.2f);
      line(10, 7.2f, 11.6f, 9.2f);
      line(11.6f, 9.2f, 20.2f, 9.2f);
      line(20.2f, 9.2f, 20.2f, 18.6f);
      line(20.2f, 18.6f, 3.8f, 18.6f);
      line(3.8f, 18.6f, 3.8f, 7.2f);
      break;
    }
    case Icon::Trash: {
      line(5.5f, 7, 18.5f, 7);
      line(9.5f, 7, 9.5f, 4.6f);
      line(14.5f, 7, 14.5f, 4.6f);
      line(9.5f, 4.6f, 14.5f, 4.6f);
      line(7, 7, 8, 19.4f);
      line(8, 19.4f, 16, 19.4f);
      line(16, 19.4f, 17, 7);
      break;
    }
    case Icon::External: {
      line(13, 5, 19, 5);
      line(19, 5, 19, 11);
      line(19, 5, 11, 13);
      line(17, 14.5f, 17, 19);
      line(17, 19, 5, 19);
      line(5, 19, 5, 7);
      line(5, 7, 9.5f, 7);
      break;
    }
    case Icon::Settings:
    case Icon::Sliders: {
      Ellipse(dc, px(8.4f), py(8.4f), px(15.6f), py(15.6f));
      line(12, 3.4f, 12, 6.2f);
      line(12, 17.8f, 12, 20.6f);
      line(3.4f, 12, 6.2f, 12);
      line(17.8f, 12, 20.6f, 12);
      break;
    }
    case Icon::Home: {
      line(3.6f, 11, 12, 3.8f);
      line(12, 3.8f, 20.4f, 11);
      line(6.2f, 9.6f, 6.2f, 20.2f);
      line(6.2f, 20.2f, 17.8f, 20.2f);
      line(17.8f, 9.6f, 17.8f, 20.2f);
      line(10.2f, 20.2f, 10.2f, 14.6f);
      line(10.2f, 14.6f, 13.8f, 14.6f);
      line(13.8f, 14.6f, 13.8f, 20.2f);
      break;
    }
    case Icon::Lock: {
      const POINT shackle[7] = {{px(7.8f), py(10)}, {px(7.8f), py(7.2f)},
                                {px(9.2f), py(5.2f)}, {px(12), py(4.4f)},
                                {px(14.8f), py(5.2f)}, {px(16.2f), py(7.2f)},
                                {px(16.2f), py(10)}};
      Polyline(dc, shackle, 7);
      line(5.4f, 10, 18.6f, 10);
      line(5.4f, 10, 5.4f, 20.2f);
      line(18.6f, 10, 18.6f, 20.2f);
      line(5.4f, 20.2f, 18.6f, 20.2f);
      line(12, 14, 12, 16.6f);
      break;
    }
    case Icon::Info: {
      Ellipse(dc, px(3.8f), py(3.8f), px(20.2f), py(20.2f));
      line(12, 8.4f, 12, 8.6f);
      line(12, 12, 12, 16.4f);
      break;
    }
    case Icon::Alert: {
      const POINT points[4] = {{px(12), py(3.6f)}, {px(20.6f), py(19.4f)},
                               {px(3.4f), py(19.4f)}, {px(12), py(3.6f)}};
      Polyline(dc, points, 4);
      line(12, 9.6f, 12, 14);
      line(12, 16.4f, 12, 16.6f);
      break;
    }
    case Icon::Refresh: {
      const POINT arc[9] = {{px(19.4f), py(12)}, {px(19.2f), py(8.4f)},
                            {px(16.8f), py(5.6f)}, {px(13.6f), py(4.6f)},
                            {px(10.4f), py(5.2f)}, {px(7.8f), py(7.4f)},
                            {px(6.4f), py(10.6f)}, {px(6.6f), py(14.2f)},
                            {px(8.8f), py(17)}};
      Polyline(dc, arc, 9);
      line(19.4f, 12, 19.4f, 7.6f);
      line(19.4f, 7.6f, 15.4f, 7.6f);
      break;
    }
    case Icon::ChevronRight: {
      line(9.6f, 6.4f, 15.2f, 12);
      line(15.2f, 12, 9.6f, 17.6f);
      break;
    }
    case Icon::User: {
      Ellipse(dc, px(8.8f), py(4), px(15.2f), py(11));
      const POINT shoulders[7] = {{px(4.6f), py(20.2f)}, {px(5.2f), py(16.6f)},
                                  {px(8), py(14.2f)}, {px(12), py(13.4f)},
                                  {px(16), py(14.2f)}, {px(18.8f), py(16.6f)},
                                  {px(19.4f), py(20.2f)}};
      Polyline(dc, shoulders, 7);
      break;
    }
    case Icon::Palette: {
      Ellipse(dc, px(3.8f), py(3.8f), px(20.2f), py(20.2f));
      Ellipse(dc, px(8.4f), py(8.4f), px(11.2f), py(11.2f));
      line(12.6f, 8.6f, 12.8f, 8.6f);
      line(8.6f, 12.6f, 8.6f, 12.8f);
      break;
    }
    case Icon::Bell: {
      const POINT bell[7] = {{px(5.6f), py(17)}, {px(7.2f), py(15.2f)},
                             {px(7.2f), py(10.4f)}, {px(8.6f), py(6.6f)},
                             {px(12), py(5.4f)}, {px(15.4f), py(6.6f)},
                             {px(16.8f), py(10.4f)}};
      Polyline(dc, bell, 7);
      line(16.8f, 10.4f, 16.8f, 15.2f);
      line(16.8f, 15.2f, 18.4f, 17);
      line(18.4f, 17, 5.6f, 17);
      line(10.4f, 19.6f, 13.6f, 19.6f);
      break;
    }
    case Icon::Globe: {
      Ellipse(dc, px(3.8f), py(3.8f), px(20.2f), py(20.2f));
      line(3.8f, 12, 20.2f, 12);
      const POINT meridian[9] = {{px(12), py(3.8f)}, {px(8.8f), py(7.4f)},
                                 {px(8), py(12)}, {px(8.8f), py(16.6f)},
                                 {px(12), py(20.2f)}, {px(15.2f), py(16.6f)},
                                 {px(16), py(12)}, {px(15.2f), py(7.4f)},
                                 {px(12), py(3.8f)}};
      Polyline(dc, meridian, 9);
      break;
    }
    case Icon::Pin: {
      Ellipse(dc, px(8.6f), py(4.2f), px(15.4f), py(11));
      line(12, 11, 12, 20.4f);
      break;
    }
    case Icon::Spark: {
      line(12, 3.6f, 12, 20.4f);
      line(3.6f, 12, 20.4f, 12);
      line(6.2f, 6.2f, 17.8f, 17.8f);
      line(17.8f, 6.2f, 6.2f, 17.8f);
      break;
    }
    default: break;
  }
  if (pen) DeleteObject(pen);
  RestoreDC(dc, saved);
}

// Defined with the Nocturne 2.0 material below; declared here because the icon
// tile is drawn before them in this header.
[[nodiscard]] inline COLORREF LiftTop(const Palette& p, bool lifted);
inline void Reflection(HDC dc, const RECT& bounds, int radius, COLORREF edge,
                       COLORREF surface, int dpi);

// Icon chip: a small edge-lit tile used for section marks and empty states.
inline void IconTile(HDC dc, const RECT& bounds, Icon icon, const Palette& palette,
                     int dpi, COLORREF glyph = CLR_INVALID) {
  const int radius = MulDiv(8, dpi, 96);
  if (palette.contrast) {
    Rounded(dc, bounds, GetSysColor(COLOR_WINDOW), GetSysColor(COLOR_WINDOWTEXT), 0);
    DrawIcon(dc, bounds, icon, glyph == CLR_INVALID ? GetSysColor(COLOR_WINDOWTEXT) : glyph, dpi);
    return;
  }
  GradientRound(dc, bounds, LiftTop(palette, true), palette.surface, palette.line, radius, 10);
  TopLight(dc, bounds, radius, HighlightColor(palette), palette.surface, dpi);
  Reflection(dc, bounds, radius, HighlightColor(palette), palette.surface, dpi);
  RECT inner = bounds;
  InflateRect(&inner, -MulDiv(6, dpi, 96), -MulDiv(6, dpi, 96));
  DrawIcon(dc, inner, icon, glyph == CLR_INVALID ? palette.inkSoft : glyph, dpi);
}

// ---------------------------------------------------------------------------
// Nocturne 2.0 material (M0091)
//
// One reusable recipe for every raised surface: a contact shadow, an ambient
// shadow, a two-stop body ramp, one light line on the top edge and a faint
// inner reflection below it. Still banded GDI: no blur, no per-card bitmap,
// no DirectComposition target and no timer. A full panel repaint stays in the
// low hundreds of primitives, which is why hover can afford to re-materialise
// a row.
// ---------------------------------------------------------------------------

// A light line just inside the top edge, dimmer than TopLight, which sells the
// glass thickness without a second gradient.
inline void Reflection(HDC dc, const RECT& bounds, int radius, COLORREF edge,
                       COLORREF surface, int dpi) {
  const int inset = radius / 2;
  const RECT area{bounds.left + inset, bounds.top + MulDiv(1, dpi, 96),
                  bounds.right - inset, bounds.top + MulDiv(2, dpi, 96)};
  if (area.right <= area.left) return;
  const int third = (area.right - area.left) / 3;
  RECT left{area.left, area.top, area.left + third, area.bottom};
  RECT middle{left.right, area.top, area.right - third, area.bottom};
  RECT right{middle.right, area.top, area.right, area.bottom};
  Fill(dc, left, MixColor(edge, surface, 0.72f));
  Fill(dc, middle, MixColor(edge, surface, 0.42f));
  Fill(dc, right, MixColor(edge, surface, 0.72f));
}

[[nodiscard]] inline COLORREF LiftTop(const Palette& p, bool lifted) {
  if (lifted) {
    return p.dark ? MixColor(p.raised, RGB(255, 255, 255), 0.055f)
                  : MixColor(p.raised, RGB(255, 255, 255), 0.55f);
  }
  return p.dark ? MixColor(p.surface, p.raised, 0.7f)
                : MixColor(p.surface, p.sunken, 0.45f);
}

// The shared elevated surface. Equivalent to the old Card, with a deeper and
// more natural shadow and a reflection line. `lifted` is for hover and for the
// one card the eye should read first.
inline void Elevated(HDC dc, const RECT& bounds, const Palette& palette, int dpi,
                     bool lifted = false, int radius_logical = Radius::kCard) {
  if (palette.contrast) {
    Rounded(dc, bounds, GetSysColor(COLOR_WINDOW), GetSysColor(COLOR_WINDOWTEXT), 0);
    return;
  }
  const int radius = MulDiv(radius_logical, dpi, 96);
  const COLORREF shadow = ShadowColor(palette);
  // Two rings: the near one is a contact shadow, the far one is ambient. Both
  // fade into the canvas so the edge never looks drawn with a pen.
  for (int ring = 2; ring >= 1; --ring) {
    RECT halo = bounds;
    const int spread = MulDiv(ring, dpi, 96);
    InflateRect(&halo, spread, spread);
    OffsetRect(&halo, 0, spread);
    Outline(dc, halo, MixColor(shadow, palette.canvas, ring == 2 ? 0.9f : 0.8f),
            radius + spread);
  }
  const COLORREF bottom = lifted ? palette.raised : palette.surface;
  GradientRound(dc, bounds, LiftTop(palette, lifted), bottom, palette.line, radius, 20);
  TopLight(dc, bounds, radius, HighlightColor(palette), bottom, dpi);
  Reflection(dc, bounds, radius, HighlightColor(palette), bottom, dpi);
}

// Light glass: the same body, but the ramp is shallower and the reflection is
// stronger. Used once per view at most (summary strips, the welcome stage).
inline void Glass(HDC dc, const RECT& bounds, const Palette& palette, int dpi,
                  bool lifted = false) {
  if (palette.contrast) {
    Rounded(dc, bounds, GetSysColor(COLOR_WINDOW), GetSysColor(COLOR_WINDOWTEXT), 0);
    return;
  }
  const int radius = MulDiv(Radius::kPanel, dpi, 96);
  const COLORREF shadow = ShadowColor(palette);
  RECT halo = bounds;
  InflateRect(&halo, MulDiv(1, dpi, 96), MulDiv(1, dpi, 96));
  OffsetRect(&halo, 0, MulDiv(2, dpi, 96));
  Outline(dc, halo, MixColor(shadow, palette.canvas, 0.88f), radius);
  const COLORREF top = palette.dark ? MixColor(palette.raised, RGB(255, 255, 255), 0.035f)
                                    : MixColor(palette.surface, palette.sunken, 0.25f);
  GradientRound(dc, bounds, top, palette.surface, palette.line, radius, 16);
  TopLight(dc, bounds, radius, MixColor(HighlightColor(palette), palette.surface,
                                        palette.dark ? 0.1f : 0.0f),
           palette.surface, dpi);
  Reflection(dc, bounds, radius, HighlightColor(palette), palette.surface, dpi);
  if (lifted) {
    RECT inner = bounds;
    InflateRect(&inner, -MulDiv(1, dpi, 96), -MulDiv(1, dpi, 96));
    Outline(dc, inner, MixColor(palette.line, palette.surface, 0.3f), radius - 1);
  }
}

// One card: a raised surface with a hairline and a generous radius. Used for
// summaries, empty states and grouped settings, never as a decorative frame.
inline void Card(HDC dc, const RECT& bounds, const Palette& palette, int dpi,
                 bool raised = false) {
  Elevated(dc, bounds, palette, dpi, raised, Radius::kCard);
}

// ---------------------------------------------------------------------------
// Components
// ---------------------------------------------------------------------------

// A quiet uppercase group label with an optional trailing count.
inline void SectionHeader(HDC dc, const RECT& bounds, const std::wstring& label,
                          const std::wstring& trailing, const Palette& palette,
                          const Fonts& fonts, int dpi) {
  RECT text = bounds;
  text.left += MulDiv(Space::k2, dpi, 96);
  const int used = Measure(dc, label, fonts.caption);
  int rule_end = text.right;
  if (!trailing.empty()) {
    Label(dc, trailing, text, palette.inkMuted, fonts.caption,
          DT_SINGLELINE | DT_BOTTOM | DT_RIGHT);
    rule_end = text.right - Measure(dc, trailing, fonts.caption) - MulDiv(Space::k2, dpi, 96);
  }
  Label(dc, label, text, palette.inkMuted, fonts.caption,
        DT_SINGLELINE | DT_BOTTOM | DT_LEFT);
  // A hairline extends the label to the trailing count: editorial, cheap, and
  // it separates groups without another box.
  const int start = text.left + used + MulDiv(Space::k2, dpi, 96);
  const int baseline = bounds.bottom - MulDiv(5, dpi, 96);
  if (!palette.contrast && rule_end - start > MulDiv(8, dpi, 96)) {
    RECT rule{start, baseline, rule_end, baseline + 1};
    Fill(dc, rule, MixColor(palette.line, palette.surface, 0.25f));
  }
}

enum class Tone { Neutral, Success, Warn, Danger, Accent };

inline COLORREF ToneInk(Tone tone, const Palette& palette) {
  switch (tone) {
    case Tone::Success: return palette.success;
    case Tone::Warn: return palette.warn;
    case Tone::Danger: return palette.danger;
    case Tone::Accent: return palette.ink;
    default: return palette.inkSoft;
  }
}

inline COLORREF ToneFill(Tone tone, const Palette& palette) {
  switch (tone) {
    case Tone::Success: return palette.successSoft;
    case Tone::Warn: return palette.warnSoft;
    case Tone::Danger: return palette.dangerSoft;
    default: return palette.sunken;
  }
}

// Measures a pill badge. A badge always pairs its tone with a word.
inline int BadgeWidth(HDC dc, const std::wstring& text, const Fonts& fonts, int dpi) {
  return Measure(dc, text, fonts.caption) + MulDiv(Space::k2 + Space::k1, dpi, 96);
}

// Draws a badge and returns its width, so callers can lay out right-aligned
// badges before painting the text that must stop before them.
inline int Badge(HDC dc, const RECT& bounds, const std::wstring& text, Tone tone,
                 const Palette& palette, const Fonts& fonts, int dpi) {
  const int height = MulDiv(20, dpi, 96);
  const int width = BadgeWidth(dc, text, fonts, dpi);
  RECT pill{bounds.right - width, (bounds.top + bounds.bottom) / 2 - height / 2,
            bounds.right, (bounds.top + bounds.bottom) / 2 + height / 2};
  if (pill.left < bounds.left) pill.left = bounds.left;
  if (palette.contrast) {
    Rounded(dc, pill, GetSysColor(COLOR_WINDOW), GetSysColor(COLOR_WINDOWTEXT),
            height / 2);
    Label(dc, text, pill, GetSysColor(COLOR_WINDOWTEXT), fonts.caption,
          DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    return pill.right - pill.left;
  }
  Rounded(dc, pill, ToneFill(tone, palette), palette.line, height / 2);
  RECT label = pill;
  label.left += MulDiv(Space::k1, dpi, 96);
  label.right -= MulDiv(Space::k1, dpi, 96);
  Label(dc, text, label, ToneInk(tone, palette), fonts.caption,
        DT_SINGLELINE | DT_VCENTER | DT_CENTER);
  return pill.right - pill.left;
}

// A typographic mark for a site: the first letter of its host on a quiet tile.
// The list does not claim this is the site's favicon.
inline void Monogram(HDC dc, const RECT& bounds, const std::wstring& host,
                     const Palette& palette, const Fonts& fonts, int dpi) {
  const int size = MulDiv(32, dpi, 96);
  RECT tile{bounds.left, (bounds.top + bounds.bottom) / 2 - size / 2, bounds.left + size,
            (bounds.top + bounds.bottom) / 2 + size / 2};
  if (palette.contrast) {
    Rounded(dc, tile, GetSysColor(COLOR_WINDOW), GetSysColor(COLOR_WINDOWTEXT), 0);
  } else {
    Rounded(dc, tile, palette.raised, palette.line, MulDiv(Radius::kRow, dpi, 96));
    TopLight(dc, tile, MulDiv(Radius::kRow, dpi, 96), HighlightColor(palette),
             palette.raised, dpi);
  }
  std::wstring initial = L"N";
  for (const wchar_t c : host) {
    if (c == L'.') continue;
    if (c >= L'a' && c <= L'z') initial.assign(1, static_cast<wchar_t>(c - 32));
    else if ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9')) initial.assign(1, c);
    else if (c >= 0x80) initial.assign(1, c);
    break;
  }
  Label(dc, initial, tile, palette.inkSoft, fonts.title,
        DT_SINGLELINE | DT_VCENTER | DT_CENTER);
}

struct RowState {
  bool selected = false;
  bool hovered = false;
  bool focused = false;
  bool disabled = false;
  bool grouped = false;  // draws the selected rail for a nested row
  bool chevron = false;  // the row opens something: a quiet affordance
};

// The single list row used by history, favorites, privacy sites, downloads and
// settings. Two lines of text, an optional monogram, an optional trailing
// badge, a selected rail and a focus rectangle that does not depend on hover.
inline void ListRow(HDC dc, const RECT& bounds, const RowState& state,
                    const std::wstring& title, const std::wstring& detail,
                    const std::wstring& badge, Tone tone, const std::wstring& host,
                    const Palette& palette, const Fonts& fonts, int dpi,
                    Icon icon = Icon::None) {
  RECT row = bounds;
  const int radius = MulDiv(Radius::kRow, dpi, 96);
  const bool active = state.selected || state.hovered;
  if (palette.contrast) {
    Rounded(dc, row, GetSysColor(state.selected ? COLOR_HIGHLIGHT : COLOR_WINDOW),
            GetSysColor(state.selected ? COLOR_HIGHLIGHT : COLOR_WINDOW), radius);
  } else if (state.selected) {
    // Selected is an object, not a paint bucket: a shallow ramp, a hairline, a
    // light edge and one silver rail. The rail is the meaning, the ramp is depth.
    GradientRound(dc, row, MixColor(palette.selected, palette.raised, 0.7f),
                  palette.selected, MixColor(palette.line, palette.inkMuted, 0.28f),
                  radius, 14);
    TopLight(dc, row, radius, HighlightColor(palette), palette.selected, dpi);
  } else if (state.hovered) {
    GradientRound(dc, row, MixColor(palette.surface, palette.hover, 0.55f), palette.hover,
                  MixColor(palette.line, palette.inkMuted, 0.16f), radius, 10);
    TopLight(dc, row, radius, HighlightColor(palette), palette.hover, dpi);
  } else {
    Rounded(dc, row, palette.surface, palette.surface, radius);
  }
  if (state.selected && !palette.contrast) {
    const int rail = MulDiv(3, dpi, 96);
    RECT bar{row.left + MulDiv(Space::k1, dpi, 96),
             row.top + MulDiv(Space::k1 + 2, dpi, 96),
             row.left + MulDiv(Space::k1, dpi, 96) + rail,
             row.bottom - MulDiv(Space::k1 + 2, dpi, 96)};
    if (bar.bottom > bar.top) {
      const auto region = CreateRoundRectRgn(bar.left, bar.top, bar.right + 1, bar.bottom + 1,
                                             rail, rail);
      const int saved = SaveDC(dc);
      if (region) {
        SelectClipRgn(dc, region);
        GradientV(dc, bar, palette.accent, MixColor(palette.accent, palette.ink, 0.3f), 8);
        DeleteObject(region);
      } else {
        Fill(dc, bar, palette.accent);
      }
      RestoreDC(dc, saved);
    }
  }
  RECT text = row;
  text.left += MulDiv(Space::k3, dpi, 96);
  text.right -= MulDiv(Space::k3, dpi, 96);
  if (!host.empty()) {
    const int left = text.left;
    Monogram(dc, text, host, palette, fonts, dpi);
    text.left = left + MulDiv(32 + Space::k3, dpi, 96);
  } else if (icon != Icon::None) {
    const int left = text.left;
    const int size = MulDiv(30, dpi, 96);
    RECT tile{left, (row.top + row.bottom) / 2 - size / 2, left + size,
              (row.top + row.bottom) / 2 + size / 2};
    IconTile(dc, tile, icon, palette, dpi);
    text.left = left + size + MulDiv(Space::k3, dpi, 96);
  }
  const COLORREF ink = palette.contrast
                           ? GetSysColor(state.selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT)
                           : (state.disabled ? palette.inkMuted : palette.ink);
  const COLORREF soft = palette.contrast
                            ? GetSysColor(state.selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT)
                            : (state.disabled ? palette.inkMuted : palette.inkSoft);
  int badge_width = 0;
  if (!badge.empty()) {
    RECT badge_area = row;
    badge_area.left = badge_area.right - MulDiv(160, dpi, 96);
    badge_area.right -= MulDiv(Space::k3, dpi, 96);
    badge_width = Badge(dc, badge_area, badge, tone, palette, fonts, dpi) +
                  MulDiv(Space::k2, dpi, 96);
  }
  if (state.chevron && !palette.contrast) {
    const int size = MulDiv(15, dpi, 96);
    RECT chevron{row.right - MulDiv(Space::k3, dpi, 96) - size,
                 (row.top + row.bottom) / 2 - size / 2, row.right - MulDiv(Space::k3, dpi, 96),
                 (row.top + row.bottom) / 2 + size / 2};
    DrawIcon(dc, chevron, Icon::ChevronRight, palette.inkMuted, dpi);
    badge_width += size + MulDiv(Space::k2, dpi, 96);
  }
  text.right -= badge_width;
  if (!detail.empty()) {
    RECT upper = text, lower = text;
    upper.bottom = (text.top + text.bottom) / 2 + MulDiv(1, dpi, 96);
    lower.top = upper.bottom - MulDiv(2, dpi, 96);
    Label(dc, title, upper, ink, fonts.body, DT_SINGLELINE | DT_BOTTOM | DT_LEFT | DT_END_ELLIPSIS);
    Label(dc, detail, lower, soft, fonts.caption, DT_SINGLELINE | DT_TOP | DT_LEFT | DT_END_ELLIPSIS);
  } else {
    Label(dc, title, text, ink, fonts.body, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
  }
  if (state.focused) {
    RECT ring = row;
    InflateRect(&ring, -MulDiv(2, dpi, 96), -MulDiv(2, dpi, 96));
    FocusRing(dc, ring, radius, palette);
  }
}

// A sidebar / navigation row: an icon, a label and, when selected, the same
// silver rail the list rows use. The welcome rail and the settings index share
// this so the two never drift apart.
inline void NavRow(HDC dc, const RECT& bounds, const std::wstring& label, Icon icon,
                   bool selected, bool hot, const Palette& palette, const Fonts& fonts,
                   int dpi) {
  const int radius = MulDiv(Radius::kRow, dpi, 96);
  RECT row = bounds;
  if (palette.contrast) {
    Rounded(dc, row, GetSysColor(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW),
            GetSysColor(COLOR_WINDOW), radius);
  } else if (selected) {
    GradientRound(dc, row, MixColor(palette.selected, palette.raised, 0.7f),
                  palette.selected, MixColor(palette.line, palette.inkMuted, 0.26f),
                  radius, 12);
    TopLight(dc, row, radius, HighlightColor(palette), palette.selected, dpi);
  } else if (hot) {
    GradientRound(dc, row, palette.surface, palette.hover, palette.line, radius, 8);
  } else {
    Rounded(dc, row, palette.surface, palette.surface, radius);
  }
  const COLORREF ink = palette.contrast
                           ? GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT)
                           : (selected ? palette.ink : palette.inkSoft);
  if (selected && !palette.contrast) {
    const int rail = MulDiv(2, dpi, 96);
    RECT bar{row.left + MulDiv(Space::k1, dpi, 96), row.top + MulDiv(6, dpi, 96),
             row.left + MulDiv(Space::k1, dpi, 96) + rail, row.bottom - MulDiv(6, dpi, 96)};
    Rounded(dc, bar, palette.accent, palette.accent, rail);
  }
  const int glyph = MulDiv(16, dpi, 96);
  RECT mark{row.left + MulDiv(Space::k4, dpi, 96), (row.top + row.bottom) / 2 - glyph / 2, 0, 0};
  mark.right = mark.left + glyph;
  mark.bottom = mark.top + glyph;
  DrawIcon(dc, mark, icon, ink, dpi);
  RECT text = row;
  text.left = mark.right + MulDiv(Space::k3, dpi, 96);
  text.right -= MulDiv(Space::k3, dpi, 96);
  Label(dc, label, text, ink, fonts.body,
        DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
}

// A permission or preference row: the label, a three-step position strip and a
// worded badge. The strip repeats the state as a shape, the badge as a word, so
// the meaning never depends on colour.
inline void ChoiceRow(HDC dc, const RECT& bounds, const std::wstring& label,
                      const std::wstring& state_text, Tone tone, int steps, int active,
                      bool have, bool enabled, bool hot, bool focused,
                      const Palette& palette, const Fonts& fonts, int dpi) {
  RECT row = bounds;
  const int radius = MulDiv(Radius::kRow, dpi, 96);
  if (palette.contrast) {
    Rounded(dc, row, GetSysColor(hot && enabled ? COLOR_HIGHLIGHT : COLOR_WINDOW),
            GetSysColor(COLOR_WINDOW), radius);
  } else if (hot && enabled) {
    GradientRound(dc, row, MixColor(palette.surface, palette.hover, 0.5f), palette.hover,
                  palette.line, radius, 10);
    TopLight(dc, row, radius, HighlightColor(palette), palette.hover, dpi);
  } else {
    Rounded(dc, row, palette.surface, palette.surface, radius);
  }
  RECT text = row;
  text.left += MulDiv(Space::k3, dpi, 96);
  text.right -= MulDiv(120, dpi, 96);
  Label(dc, label, text,
        palette.contrast ? GetSysColor(enabled ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT)
                         : (enabled ? palette.ink : palette.inkMuted),
        fonts.body, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
  RECT badge_area = row;
  badge_area.right -= MulDiv(Space::k3, dpi, 96);
  badge_area.left = badge_area.right - MulDiv(74, dpi, 96);
  if (have) {
    Badge(dc, badge_area, state_text, tone, palette, fonts, dpi);
    // Position strip, left of the badge: three ticks, the active one wider.
    const int dot = MulDiv(4, dpi, 96);
    int x = badge_area.left - MulDiv(Space::k3, dpi, 96);
    const int y = (row.top + row.bottom) / 2;
    for (int i = steps - 1; i >= 0; --i) {
      const int cell = (i == active) ? dot * 4 : dot;
      RECT tick{x - cell, y - dot / 2, x, y + dot / 2 + dot % 2};
      const bool on = i == active;
      const COLORREF fill = palette.contrast
                                ? GetSysColor(on ? COLOR_HIGHLIGHT : COLOR_GRAYTEXT)
                                : (on ? ToneInk(tone, palette)
                                      : MixColor(palette.smoke, palette.surface, 0.35f));
      Rounded(dc, tick, fill, fill, dot);
      x -= cell + dot * 2;
    }
  } else {
    Label(dc, L"\u2014", badge_area, palette.inkMuted, fonts.caption,
          DT_SINGLELINE | DT_VCENTER | DT_CENTER);
  }
  if (focused) {
    RECT ring = row;
    InflateRect(&ring, -MulDiv(2, dpi, 96), -MulDiv(2, dpi, 96));
    FocusRing(dc, ring, radius, palette);
  }
}

struct Metric {
  std::wstring label;
  std::wstring value;
};

// The summary strip used by privacy and downloads: one glass card, evenly
// divided cells, uppercase labels and large figures. Counts are real numbers
// passed by the caller, never placeholders.
inline void SummaryStrip(HDC dc, const RECT& bounds, const Metric* items, int count,
                         const Palette& palette, const Fonts& fonts, int dpi) {
  if (count <= 0) return;
  Glass(dc, bounds, palette, dpi);
  const int width = (bounds.right - bounds.left) / count;
  for (int i = 0; i < count; ++i) {
    RECT cell{bounds.left + i * width, bounds.top, bounds.left + (i + 1) * width,
              bounds.bottom};
    if (i > 0) {
      RECT line{cell.left, bounds.top + MulDiv(Space::k4, dpi, 96), cell.left + 1,
                bounds.bottom - MulDiv(Space::k4, dpi, 96)};
      Fill(dc, line, palette.line);
    }
    RECT label = cell;
    label.left += MulDiv(Space::k4, dpi, 96);
    label.right -= MulDiv(Space::k2, dpi, 96);
    label.top += MulDiv(Space::k3, dpi, 96);
    label.bottom = label.top + MulDiv(14, dpi, 96);
    Label(dc, items[i].label, label, palette.inkMuted, fonts.caption,
          DT_SINGLELINE | DT_TOP | DT_LEFT | DT_END_ELLIPSIS);
    RECT value = cell;
    value.left = label.left;
    value.right = cell.right - MulDiv(Space::k2, dpi, 96);
    value.top = label.bottom + MulDiv(2, dpi, 96);
    value.bottom = bounds.bottom - MulDiv(Space::k2, dpi, 96);
    Label(dc, items[i].value, value, palette.ink, fonts.title,
          DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
  }
}

// An inline notice: a toned fill, a hairline, a vector mark and one sentence.
// Used for recoverable failures so an error is not a red sentence floating on
// the canvas. The caller keeps the retry action next to it.
inline void Notice(HDC dc, const RECT& bounds, const std::wstring& text, Tone tone,
                   const Palette& palette, const Fonts& fonts, int dpi,
                   Icon icon = Icon::Info) {
  const int radius = MulDiv(Radius::kRow, dpi, 96);
  const COLORREF fill = palette.contrast ? GetSysColor(COLOR_WINDOW) : ToneFill(tone, palette);
  const COLORREF edge = palette.contrast ? GetSysColor(COLOR_WINDOWTEXT)
                                         : MixColor(fill, ToneInk(tone, palette), 0.22f);
  Rounded(dc, bounds, fill, edge, radius);
  const int glyph = MulDiv(15, dpi, 96);
  RECT mark{bounds.left + MulDiv(Space::k3, dpi, 96), (bounds.top + bounds.bottom) / 2 - glyph / 2,
            0, 0};
  mark.right = mark.left + glyph;
  mark.bottom = mark.top + glyph;
  DrawIcon(dc, mark, icon, ToneInk(tone, palette), dpi);
  RECT text_area = bounds;
  text_area.left = mark.right + MulDiv(Space::k2, dpi, 96);
  text_area.right -= MulDiv(Space::k3, dpi, 96);
  Label(dc, text, text_area, ToneInk(tone, palette), fonts.caption,
        DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
}

// Window backdrop for a panel: a barely-there vertical lift from the canvas.
// Three gradient bands would cost more than the effect is worth; one ramp plus
// the DWM material already reads as depth.
inline void Backdrop(HDC dc, const RECT& bounds, const Palette& palette) {
  if (palette.contrast) {
    Fill(dc, bounds, GetSysColor(COLOR_WINDOW));
    return;
  }
  const COLORREF top = palette.dark ? MixColor(palette.canvas, RGB(255, 255, 255), 0.045f)
                                    : MixColor(palette.canvas, palette.ink, 0.02f);
  GradientV(dc, bounds, top, palette.canvas, 48);
}

// Stable placeholders for a query in flight. No animation and no layout jump:
// every skeleton row is the height of a real row, so the list does not move when
// the reply arrives. The caller still sets an accessible "reading" status.
inline void Skeleton(HDC dc, const RECT& bounds, const Palette& palette, int dpi,
                     int rows) {
  const int gutter = MulDiv(Space::k4, dpi, 96);
  const int height = MulDiv(Row_::kDouble, dpi, 96);
  const int radius = MulDiv(Radius::kRow, dpi, 96);
  RECT row{bounds.left + gutter, bounds.top + MulDiv(Space::k3, dpi, 96),
           bounds.right - gutter, 0};
  const COLORREF block = MixColor(palette.surface, palette.smoke, 0.42f);
  const COLORREF fine = MixColor(palette.surface, palette.smoke, 0.22f);
  const auto bar = [&](RECT cell, COLORREF color) { Rounded(dc, cell, color, color, cell.bottom - cell.top); };
  for (int i = 0; i < rows; ++i) {
    row.bottom = row.top + height - MulDiv(Space::k1, dpi, 96);
    if (row.bottom > bounds.bottom) break;
    Rounded(dc, row, MixColor(palette.surface, palette.hover, 0.5f),
            MixColor(palette.line, palette.surface, 0.25f), radius);
    RECT title{row.left + MulDiv(Space::k3, dpi, 96), row.top + MulDiv(10, dpi, 96),
               row.left + MulDiv(Space::k3, dpi, 96) + MulDiv(150, dpi, 96),
               row.top + MulDiv(18, dpi, 96)};
    bar(title, block);
    RECT detail{title.left, title.bottom + MulDiv(6, dpi, 96),
                title.left + MulDiv(88, dpi, 96), title.bottom + MulDiv(12, dpi, 96)};
    bar(detail, fine);
    RECT badge{row.right - MulDiv(58, dpi, 96), row.top + MulDiv(14, dpi, 96),
               row.right - MulDiv(Space::k3, dpi, 96), row.top + MulDiv(24, dpi, 96)};
    bar(badge, fine);
    row.top += height;
  }
}

// A quiet empty state: a mark, a title, one sentence and (optionally) the next
// action. It is painted only where there is room; the caller keeps the real
// controls visible below it.
inline void EmptyState(HDC dc, const RECT& bounds, const std::wstring& title,
                       const std::wstring& hint, const Palette& palette,
                       const Fonts& fonts, int dpi, Icon icon = Icon::None,
                       Tone tone = Tone::Neutral) {
  RECT area = bounds;
  const int mark = MulDiv(38, dpi, 96);
  RECT tile{area.left + (area.right - area.left - mark) / 2, area.top, 0, 0};
  tile.right = tile.left + mark;
  tile.bottom = tile.top + mark;
  const COLORREF glyph = tone == Tone::Danger ? palette.danger
                                             : (tone == Tone::Warn ? palette.warn
                                                                   : palette.inkSoft);
  IconTile(dc, tile, icon, palette, dpi, glyph);

  RECT heading{area.left, tile.bottom + MulDiv(Space::k3, dpi, 96), area.right, 0};
  heading.bottom = heading.top + MulDiv(24, dpi, 96);
  Label(dc, title, heading, palette.ink, fonts.title,
        DT_SINGLELINE | DT_VCENTER | DT_CENTER);
  RECT note{area.left + MulDiv(Space::k5, dpi, 96),
            heading.bottom + MulDiv(Space::k1, dpi, 96),
            area.right - MulDiv(Space::k5, dpi, 96), 0};
  note.bottom = note.top + MulDiv(40, dpi, 96);
  Label(dc, hint, note, palette.inkSoft, fonts.caption,
        DT_WORDBREAK | DT_TOP | DT_CENTER | DT_EDITCONTROL);
}

// A failure with a way out: the same quiet layout, an alert mark and the
// danger tone. `hint` must say what the person can do next, never just "error".
inline void ErrorState(HDC dc, const RECT& bounds, const std::wstring& title,
                       const std::wstring& hint, const Palette& palette,
                       const Fonts& fonts, int dpi) {
  EmptyState(dc, bounds, title, hint, palette, fonts, dpi, Icon::Alert, Tone::Danger);
  RECT rule{bounds.left + MulDiv(Space::k6, dpi, 96), bounds.bottom - 1,
            bounds.right - MulDiv(Space::k6, dpi, 96), bounds.bottom};
  if (!palette.contrast) Fill(dc, rule, palette.dangerSoft);
}

// A progress track for an active download. Determinate only: progress is drawn
// from the bytes the transfer reports, never from a timer.
inline void Progress(HDC dc, const RECT& bounds, int permille, const Palette& palette,
                     int dpi) {
  const int height = MulDiv(4, dpi, 96);
  RECT track{bounds.left, bounds.bottom - height, bounds.right, bounds.bottom};
  Rounded(dc, track, palette.contrast ? GetSysColor(COLOR_BTNFACE)
                                      : MixColor(palette.sunken, palette.smoke, 0.4f),
          palette.line, height);
  if (permille <= 0) return;
  RECT fill = track;
  fill.right = track.left + (track.right - track.left) * std::clamp(permille, 0, 1000) / 1000;
  if (fill.right - fill.left < height) fill.right = fill.left + height;
  const auto region = CreateRoundRectRgn(fill.left, fill.top - 1, fill.right + 1,
                                         fill.bottom + 1, height + 2, height + 2);
  const int saved = SaveDC(dc);
  if (region) {
    SelectClipRgn(dc, region);
    GradientV(dc, fill, MixColor(palette.accent, RGB(255, 255, 255), 0.25f), palette.accent,
              10);
    DeleteObject(region);
  } else {
    Fill(dc, fill, palette.accent);
  }
  RestoreDC(dc, saved);
}

// Fades a panel in or out once. Returns false when the system asks for reduced
// motion or refuses the animation, so the caller can call ShowWindow as usual.
inline bool Fade(HWND window, bool show) {
  if (!MotionAllowed() || !window) return false;
  return AnimateWindow(window, show ? 120 : 90,
                       AW_BLEND | (show ? AW_ACTIVATE : AW_HIDE)) != FALSE;
}

// Converts a palette colour to a brush. Only solid brushes created here are
// cached, keyed by colour, so a theme change does not leak GDI objects.
inline HBRUSH Brush(COLORREF color) {
  struct Entry {
    COLORREF color;
    HBRUSH brush;
  };
  static thread_local std::vector<Entry> entries;
  for (const auto& entry : entries) {
    if (entry.color == color) return entry.brush;
  }
  HBRUSH created = CreateSolidBrush(color);
  if (!created) return static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH));
  if (entries.size() < 48) entries.push_back({color, created});
  return created;
}

}  // namespace nort::mono
