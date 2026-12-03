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

// One card: a raised surface with a hairline and a generous radius. Used for
// summaries, empty states and grouped settings, never as a decorative frame.
inline void Card(HDC dc, const RECT& bounds, const Palette& palette, int dpi,
                 bool raised = false) {
  const int radius = MulDiv(Radius::kCard, dpi, 96);
  Rounded(dc, bounds, raised ? palette.raised : palette.surface, palette.line, radius);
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
  Label(dc, label, text, palette.inkMuted, fonts.caption,
        DT_SINGLELINE | DT_BOTTOM | DT_LEFT);
  if (!trailing.empty()) {
    Label(dc, trailing, text, palette.inkMuted, fonts.caption,
          DT_SINGLELINE | DT_BOTTOM | DT_RIGHT);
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
  Rounded(dc, tile, palette.sunken, palette.line, MulDiv(Radius::kRow, dpi, 96));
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
};

// The single list row used by history, favorites, privacy sites, downloads and
// settings. Two lines of text, an optional monogram, an optional trailing
// badge, a selected rail and a focus rectangle that does not depend on hover.
inline void ListRow(HDC dc, const RECT& bounds, const RowState& state,
                    const std::wstring& title, const std::wstring& detail,
                    const std::wstring& badge, Tone tone, const std::wstring& host,
                    const Palette& palette, const Fonts& fonts, int dpi) {
  RECT row = bounds;
  InflateRect(&row, 0, 0);
  const int radius = MulDiv(Radius::kRow, dpi, 96);
  COLORREF fill = palette.surface;
  if (state.selected) fill = palette.selected;
  else if (state.hovered) fill = palette.hover;
  if (palette.contrast) {
    fill = GetSysColor(state.selected ? COLOR_HIGHLIGHT : COLOR_WINDOW);
  }
  Rounded(dc, row, fill, state.selected && !palette.contrast ? palette.line : fill, radius);
  if (state.selected && !palette.contrast) {
    const int rail = MulDiv(3, dpi, 96);
    RECT bar{row.left + MulDiv(Space::k1, dpi, 96),
             row.top + MulDiv(Space::k1 + 2, dpi, 96), row.left + MulDiv(Space::k1, dpi, 96) + rail,
             row.bottom - MulDiv(Space::k1 + 2, dpi, 96)};
    Rounded(dc, bar, palette.accent, palette.accent, rail);
  }
  RECT text = row;
  text.left += MulDiv(Space::k3, dpi, 96);
  text.right -= MulDiv(Space::k3, dpi, 96);
  if (!host.empty()) {
    const int left = text.left;
    Monogram(dc, text, host, palette, fonts, dpi);
    text.left = left + MulDiv(32 + Space::k3, dpi, 96);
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
  const COLORREF block = MixColor(palette.surface, palette.smoke, 0.45f);
  const COLORREF fine = MixColor(palette.surface, palette.smoke, 0.25f);
  for (int i = 0; i < rows; ++i) {
    row.bottom = row.top + height - MulDiv(Space::k1, dpi, 96);
    if (row.bottom > bounds.bottom) break;
    Rounded(dc, row, MixColor(palette.surface, palette.hover, 0.55f), palette.line, radius);
    RECT title{row.left + MulDiv(Space::k3, dpi, 96), row.top + MulDiv(11, dpi, 96),
               row.left + MulDiv(Space::k3, dpi, 96) + MulDiv(150, dpi, 96),
               row.top + MulDiv(19, dpi, 96)};
    Fill(dc, title, block);
    RECT detail{title.left, title.bottom + MulDiv(5, dpi, 96),
                title.left + MulDiv(88, dpi, 96), title.bottom + MulDiv(11, dpi, 96)};
    Fill(dc, detail, fine);
    RECT badge{row.right - MulDiv(58, dpi, 96), row.top + MulDiv(15, dpi, 96),
               row.right - MulDiv(Space::k3, dpi, 96), row.top + MulDiv(23, dpi, 96)};
    Fill(dc, badge, fine);
    row.top += height;
  }
}

// A quiet empty state: a mark, a title, one sentence and (optionally) the next
// action. It is painted only where there is room; the caller keeps the real
// controls visible below it.
inline void EmptyState(HDC dc, const RECT& bounds, const std::wstring& title,
                       const std::wstring& hint, const Palette& palette,
                       const Fonts& fonts, int dpi) {
  RECT area = bounds;
  const int mark = MulDiv(34, dpi, 96);
  RECT tile{area.left + (area.right - area.left - mark) / 2, area.top, 0, 0};
  tile.right = tile.left + mark;
  tile.bottom = tile.top + mark;
  Rounded(dc, tile, palette.dark ? palette.sunken : palette.sunken, palette.line,
          MulDiv(Radius::kCard, dpi, 96));
  // A single vertical hairline inside the tile: a page waiting to be written.
  RECT stroke{tile.left + mark / 2, tile.top + MulDiv(10, dpi, 96),
              tile.left + mark / 2 + MulDiv(1, dpi, 96),
              tile.bottom - MulDiv(10, dpi, 96)};
  Fill(dc, stroke, palette.inkMuted);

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

// A progress track for an active download. Determinate only: progress is drawn
// from the bytes the transfer reports, never from a timer.
inline void Progress(HDC dc, const RECT& bounds, int permille, const Palette& palette,
                     int dpi) {
  const int height = MulDiv(3, dpi, 96);
  RECT track{bounds.left, bounds.bottom - height, bounds.right, bounds.bottom};
  Rounded(dc, track, palette.smoke, palette.smoke, height);
  if (permille <= 0) return;
  RECT fill = track;
  fill.right = track.left + (track.right - track.left) * std::clamp(permille, 0, 1000) / 1000;
  if (fill.right - fill.left < height) fill.right = fill.left + height;
  Rounded(dc, fill, palette.accent, palette.accent, height);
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
