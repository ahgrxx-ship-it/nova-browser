#pragma once

#include "monochrome.h"
#include "liquid_material.h"
#include "slate_tokens.h"
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>

#pragma comment(lib, "uxtheme.lib")

#include <algorithm>
#include <string>

// Shared dialog theme. Every internal surface (history, favorites, privacy,
// downloads, profiles, settings, Feather, import) renders through this struct,
// so a token change lands everywhere at once. The drawing itself lives in
// monochrome.h; this file only adapts Win32 messages and DRAWITEMSTRUCTs to it.
namespace slate {

namespace mono = ::nort::mono;
using mono::Palette;

inline constexpr COLORREF background = nort::slate::kBackground;
inline constexpr COLORREF surface = nort::slate::kSurface;
inline constexpr COLORREF selected = nort::slate::kSelection;
inline constexpr COLORREF ink = nort::slate::kText;
inline constexpr COLORREF secondary = nort::slate::kMuted;
inline constexpr COLORREF border = nort::slate::kBorder;

inline bool Contrast() { return mono::HighContrast(); }
inline int Px(HWND window, int size) { return mono::Px(window, size); }

// Kept for the panels that still name a solid colour directly.
inline HBRUSH Brush(COLORREF color) { return mono::Brush(color); }
inline void Rounded(HDC dc, RECT r, COLORREF fill, COLORREF edge, int radius) {
  mono::Rounded(dc, r, fill, edge, radius);
}
inline void Text(HDC dc, const std::wstring& text, RECT bounds, COLORREF color,
                 UINT flags = DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS) {
  mono::Label(dc, text, bounds, color, nullptr, flags);
}

inline LRESULT CALLBACK TrackButton(HWND window, UINT message, WPARAM wp, LPARAM lp,
                                    UINT_PTR id, DWORD_PTR) {
  if (message == WM_MOUSEMOVE && !GetPropW(window, L"NortSlateHover")) {
    TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, window, 0};
    if (TrackMouseEvent(&track)) SetPropW(window, L"NortSlateHover", reinterpret_cast<HANDLE>(1));
    InvalidateRect(window, nullptr, FALSE);
  }
  if (message == WM_MOUSELEAVE || message == WM_NCDESTROY) {
    RemovePropW(window, L"NortSlateHover");
    if (message == WM_NCDESTROY) RemoveWindowSubclass(window, TrackButton, id);
    else InvalidateRect(window, nullptr, FALSE);
  }
  return DefSubclassProc(window, message, wp, lp);
}

// Retain the native non-client layout (including scroll bars); recolor only the frame.
inline LRESULT CALLBACK FieldFrame(HWND window, UINT msg, WPARAM wp, LPARAM lp,
                                   UINT_PTR id, DWORD_PTR) {
  if (msg == WM_NCDESTROY) RemoveWindowSubclass(window, FieldFrame, id);
  const auto result = DefSubclassProc(window, msg, wp, lp);
  if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS) {
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME);
  } else if (msg == WM_NCPAINT) {
    RECT bounds{};
    if (!GetWindowRect(window, &bounds)) return result;
    OffsetRect(&bounds, -bounds.left, -bounds.top);
    const auto dc = GetWindowDC(window);
    if (!dc) return result;
    const auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
    // Resolve per paint so the field frame follows the scheme instead of the
    // compile-time Obsidian mirror.
    const auto palette = mono::Resolve();
    SetDCBrushColor(dc, GetFocus() == window ? palette.focus : palette.line);
    const bool inset = (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_CLIENTEDGE) != 0;
    const int thickness = GetSystemMetricsForDpi(inset ? SM_CXEDGE : SM_CXBORDER, GetDpiForWindow(window));
    for (int i = 0; i < thickness; ++i) {
      FrameRect(dc, &bounds, brush);
      InflateRect(&bounds, -1, -1);
    }
    ReleaseDC(window, dc);
  }
  return result;
}

// Hover state for owner-drawn rows that are painted by their parent (not by a
// list box), e.g. the summary cards in the privacy panel.
inline bool Hot(HWND window) { return GetPropW(window, L"NortSlateHover") != nullptr; }

struct Theme {
  bool contrast = false;
  bool dark = true;
  Palette palette = mono::Obsidian();
  mono::Fonts fonts;
  HFONT heading = nullptr;

  // Re-reads the system scheme. Cheap enough to run from WM_SETTINGCHANGE.
  void Refresh(HWND dialog, int heading_id) {
    contrast = mono::HighContrast();
    palette = mono::Resolve();
    dark = palette.dark;
    const BOOL immersive = dark ? TRUE : FALSE;
    DwmSetWindowAttribute(dialog, DWMWA_USE_IMMERSIVE_DARK_MODE, &immersive, sizeof(immersive));
    if (!contrast) {
      DwmSetWindowAttribute(dialog, DWMWA_CAPTION_COLOR, &palette.canvas, sizeof(palette.canvas));
      DwmSetWindowAttribute(dialog, DWMWA_TEXT_COLOR, &palette.ink, sizeof(palette.ink));
      // Rounded window and a hairline border that matches the panels. Numeric
      // attributes keep this compiling on SDKs that predate the enums.
      const DWORD corner = 2;  // DWMWCP_ROUND
      DwmSetWindowAttribute(dialog, 33, &corner, sizeof(corner));
      COLORREF border = palette.line;
      DwmSetWindowAttribute(dialog, 34, &border, sizeof(border));
      if (dark) nort::liquid::ApplyMainWindow(dialog);
    }
  }

  void Init(HWND dialog, int heading_id) {
    Refresh(dialog, heading_id);
    const HICON icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
        MAKEINTRESOURCEW(32512), IMAGE_ICON, 0, 0, LR_SHARED | LR_DEFAULTSIZE));
    if (icon) {
      SendMessageW(dialog, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
      SendMessageW(dialog, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
    }
    fonts.Init(dialog);
    heading = fonts.display;
    if (heading) SendDlgItemMessageW(dialog, heading_id, WM_SETFONT, reinterpret_cast<WPARAM>(heading), TRUE);
    // The body copy of every surface follows the 13px token, not the shell default.
    for (auto child = GetWindow(dialog, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
      wchar_t cls[32]{};
      GetClassNameW(child, cls, 32);
      if (lstrcmpiW(cls, L"Button") == 0) {
        SetWindowSubclass(child, TrackButton, 1, 0);
      } else {
        // Slim themed scrollbars instead of the classic 3D gutter. Unknown
        // theme names fall back to the system look on their own.
        if (lstrcmpiW(cls, L"ListBox") == 0 || lstrcmpiW(cls, L"Edit") == 0) {
          // Slim scrollbars: the dark explorer theme in Obsidian, the light
          // explorer theme in Pearl. No custom scrollbar window, no timer.
          SetWindowTheme(child, dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
        }
        if (fonts.body) SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(fonts.body), TRUE);
        if (!contrast && (lstrcmpiW(cls, L"Edit") == 0 || lstrcmpiW(cls, L"ListBox") == 0) &&
            ((GetWindowLongPtrW(child, GWL_EXSTYLE) & WS_EX_CLIENTEDGE) ||
             (GetWindowLongPtrW(child, GWL_STYLE) & WS_BORDER))) {
          SetWindowSubclass(child, FieldFrame, 1, 0);
        }
      }
    }
  }

  INT_PTR Colors(UINT message, WPARAM wp, LPARAM lp, int heading_id, int brand_id = 0) const {
    if (message == WM_CTLCOLORDLG) return reinterpret_cast<INT_PTR>(mono::Brush(palette.canvas));
    if (message == WM_CTLCOLORBTN) return reinterpret_cast<INT_PTR>(mono::Brush(palette.canvas));
    if (message != WM_CTLCOLORSTATIC && message != WM_CTLCOLOREDIT &&
        message != WM_CTLCOLORLISTBOX) {
      return FALSE;
    }
    const auto dc = reinterpret_cast<HDC>(wp);
    const bool field = message != WM_CTLCOLORSTATIC;
    const int id = GetDlgCtrlID(reinterpret_cast<HWND>(lp));
    const COLORREF bg = field ? palette.surface : palette.canvas;
    const bool strong = field || id == heading_id || id == brand_id;
    SetBkColor(dc, bg);
    SetTextColor(dc, strong ? palette.ink : palette.inkSoft);
    return reinterpret_cast<INT_PTR>(mono::Brush(bg));
  }

  // Primary: one solid ink control per view. Secondary: hairline on canvas.
  void Button(const DRAWITEMSTRUCT& draw, UINT primary = IDOK) const {
    const auto w = draw.hwndItem;
    RECT r = draw.rcItem;
    const bool action = draw.CtlID == primary;
    const bool enabled = (draw.itemState & ODS_DISABLED) == 0;
    const bool focused = (draw.itemState & ODS_FOCUS) != 0;
    const bool hot = Hot(w) || (draw.itemState & ODS_SELECTED);
    const int dpi = static_cast<int>(GetDpiForWindow(w));
    auto dc = draw.hDC;
    const auto saved = SaveDC(dc);

    COLORREF fill, edge, text;
    if (contrast) {
      fill = GetSysColor(hot ? COLOR_HIGHLIGHT : COLOR_BTNFACE);
      edge = GetSysColor(COLOR_WINDOWTEXT);
      text = GetSysColor(enabled ? (hot ? COLOR_HIGHLIGHTTEXT : COLOR_BTNTEXT) : COLOR_GRAYTEXT);
    } else if (!enabled) {
      fill = palette.canvas;
      edge = palette.line;
      text = palette.inkMuted;
    } else if (action) {
      fill = hot ? mono::MixColor(palette.accent, palette.inkSoft, 0.25f) : palette.accent;
      edge = fill;
      text = palette.onAccent;
    } else {
      fill = hot ? palette.hover : palette.canvas;
      edge = hot ? palette.smoke : palette.line;
      text = palette.ink;
    }
    mono::Fill(dc, r, palette.contrast ? GetSysColor(COLOR_BTNFACE) : palette.canvas);
    const int radius = Px(w, 11);
    if (!contrast && action && enabled) {
      // Ink with a soft vertical ramp and one light edge: the primary action
      // reads as a raised object without a bitmap or a shadow bitmap.
      mono::GradientRound(dc, r, mono::MixColor(fill, RGB(255, 255, 255), 0.14f),
                          mono::MixColor(fill, RGB(0, 0, 0), 0.18f), edge, radius, 12);
      mono::TopLight(dc, r, radius, mono::MixColor(fill, RGB(255, 255, 255), 0.42f),
                     fill, static_cast<int>(GetDpiForWindow(w)));
    } else if (!contrast && !enabled) {
      mono::Rounded(dc, r, fill, edge, radius);
    } else if (!contrast) {
      mono::GradientRound(dc, r, palette.raised, palette.surface, edge, radius, 10);
      mono::TopLight(dc, r, radius, mono::HighlightColor(palette), palette.surface,
                     static_cast<int>(GetDpiForWindow(w)));
    } else {
      mono::Rounded(dc, r, fill, edge, radius);
    }
    wchar_t caption[160]{};
    GetWindowTextW(w, caption, 160);
    RECT label = r;
    label.left += Px(w, 12);
    label.right -= Px(w, 12);
    mono::Label(dc, caption, label, text, fonts.caption,
                DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    if (focused) {
      RECT ring = r;
      InflateRect(&ring, -Px(w, 3), -Px(w, 3));
      mono::FocusRing(dc, ring, radius - Px(w, 3), palette);
    }
    RestoreDC(dc, saved);
    (void)dpi;
  }

  // Two-line list row with an optional monogram. Kept for the panels that draw
  // their own list box items.
  void Row(const DRAWITEMSTRUCT& draw, const std::wstring& label,
           const std::wstring& detail = {}, bool avatar = false) const {
    RECT r = draw.rcItem;
    mono::RowState state;
    state.selected = (draw.itemState & ODS_SELECTED) != 0;
    state.hovered = Hot(draw.hwndItem);
    state.focused = (draw.itemState & ODS_FOCUS) != 0;
    state.disabled = (draw.itemState & ODS_DISABLED) != 0;
    mono::Fill(draw.hDC, r, palette.contrast ? GetSysColor(COLOR_WINDOW) : palette.surface);
    InflateRect(&r, -Px(draw.hwndItem, 2), -Px(draw.hwndItem, 2));
    mono::ListRow(draw.hDC, r, state, label, detail, {}, mono::Tone::Neutral,
                  avatar ? label : std::wstring(), palette, fonts,
                  static_cast<int>(GetDpiForWindow(draw.hwndItem)));
  }

  // Navigation row for the welcome rail and the settings index. Selected state
  // uses the same rail as the list rows so the shell reads as one material.
  void NavRow(const DRAWITEMSTRUCT& draw, const std::wstring& label,
              mono::Icon icon) const {
    const auto w = draw.hwndItem;
    RECT r = draw.rcItem;
    mono::Fill(draw.hDC, r, palette.contrast ? GetSysColor(COLOR_WINDOW) : palette.surface);
    InflateRect(&r, -Px(w, 6), -Px(w, 1));
    const bool selected = (draw.itemState & ODS_SELECTED) != 0;
    mono::NavRow(draw.hDC, r, label, icon, selected, Hot(w), palette, fonts,
                 static_cast<int>(GetDpiForWindow(w)));
  }

  // Group label used between rows ("Today", "This week", "Permissions").
  void Group(HDC dc, RECT bounds, const std::wstring& label,
             const std::wstring& trailing = {}) const {
    mono::SectionHeader(dc, bounds, label, trailing, palette, fonts,
                        static_cast<int>(GetDpiForWindow(WindowFromDC(dc))));
  }

  void Empty(HDC dc, RECT bounds, const std::wstring& title,
             const std::wstring& hint, mono::Icon icon = mono::Icon::None) const {
    mono::EmptyState(dc, bounds, title, hint, palette, fonts,
                     static_cast<int>(GetDpiForWindow(WindowFromDC(dc))), icon);
  }
};

inline std::wstring RowText(HWND list, UINT index) {
  if (index == static_cast<UINT>(-1)) return {};
  const auto count = SendMessageW(list, LB_GETTEXTLEN, index, 0);
  if (count == LB_ERR) return {};
  std::wstring value(static_cast<size_t>(count) + 1, L'\0');
  const auto copied = SendMessageW(list, LB_GETTEXT, index, reinterpret_cast<LPARAM>(value.data()));
  if (copied == LB_ERR) return {};
  value.resize(static_cast<size_t>(copied));
  return value;
}
}  // namespace slate
