#pragma once

#include "slate_tokens.h"
#include "liquid_material.h"
#include "liquid_paint.h"
#include "liquid_tokens.h"
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>

#include <algorithm>
#include <string>

namespace slate {
inline constexpr COLORREF background = nort::slate::kBackground;
inline constexpr COLORREF surface = nort::slate::kSurface;
inline constexpr COLORREF selected = nort::slate::kSelection;
inline constexpr COLORREF ink = nort::slate::kText;
inline constexpr COLORREF secondary = nort::slate::kMuted;
inline constexpr COLORREF border = nort::slate::kBorder;

inline bool Contrast() {
  HIGHCONTRASTW contrast{sizeof(HIGHCONTRASTW), 0, nullptr};
  return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
         (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
}
inline int Px(HWND window, int size) { return MulDiv(size, GetDpiForWindow(window), 96); }

inline HBRUSH Brush(COLORREF color) {
  // Only these four solid brushes are shared across dialogs, on the UI thread.
  struct Brushes {
    HBRUSH canvas = CreateSolidBrush(background);
    HBRUSH panel = CreateSolidBrush(surface);
    HBRUSH active = CreateSolidBrush(selected);
    HBRUSH line = CreateSolidBrush(border);
    ~Brushes() {
      DeleteObject(canvas); DeleteObject(panel); DeleteObject(active); DeleteObject(line);
    }
  };
  static Brushes brushes;
  if (color == selected) return brushes.active;
  if (color == surface) return brushes.panel;
  if (color == border) return brushes.line;
  return brushes.canvas;
}

inline void Rounded(HDC dc, RECT r, COLORREF fill, COLORREF edge, int radius) {
  const auto old_pen = SelectObject(dc, GetStockObject(DC_PEN));
  const auto old_brush = SelectObject(dc, GetStockObject(DC_BRUSH));
  SetDCPenColor(dc, edge);
  SetDCBrushColor(dc, fill);
  RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
  SelectObject(dc, old_brush);
  SelectObject(dc, old_pen);
}
inline void Text(HDC dc, const std::wstring& text, RECT bounds, COLORREF color,
                 UINT flags = DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS) {
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, color);
  DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &bounds, flags | DT_NOPREFIX);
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
    SetDCBrushColor(dc, GetFocus() == window ? secondary : border);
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

struct Theme {
  bool contrast = false;
  HFONT heading = nullptr;
  ~Theme() { if (heading) DeleteObject(heading); }
  void Init(HWND dialog, int heading_id) {
    contrast = Contrast();
    const BOOL dark = !contrast;
    DwmSetWindowAttribute(dialog, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    if (!contrast) {
      DwmSetWindowAttribute(dialog, DWMWA_CAPTION_COLOR, &background, sizeof(background));
      DwmSetWindowAttribute(dialog, DWMWA_TEXT_COLOR, &ink, sizeof(ink));
      nort::liquid::ApplyMainWindow(dialog);
    }
    const HICON icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
        MAKEINTRESOURCEW(32512), IMAGE_ICON, 0, 0, LR_SHARED | LR_DEFAULTSIZE));
    if (icon) {
      SendMessageW(dialog, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
      SendMessageW(dialog, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
    }
    heading = CreateFontW(-Px(dialog, 25), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH, L"Segoe UI Variable Display");
    if (heading) SendDlgItemMessageW(dialog, heading_id, WM_SETFONT, reinterpret_cast<WPARAM>(heading), TRUE);
    for (auto child = GetWindow(dialog, GW_CHILD); child; child = GetWindow(child,GW_HWNDNEXT)) {
      wchar_t cls[32]{};
      GetClassNameW(child, cls, 32);
      if (lstrcmpiW(cls,L"Button")==0)
        SetWindowSubclass(child, TrackButton, 1, 0);
      else if (!contrast && (lstrcmpiW(cls,L"Edit")==0 || lstrcmpiW(cls,L"ListBox")==0) &&
               ((GetWindowLongPtrW(child,GWL_EXSTYLE) & WS_EX_CLIENTEDGE) ||
                (GetWindowLongPtrW(child,GWL_STYLE) & WS_BORDER)))
        SetWindowSubclass(child, FieldFrame, 1, 0);
    }
  }

  INT_PTR Colors(UINT message, WPARAM wp, LPARAM lp, int heading_id, int brand_id = 0) const {
    if (contrast) return FALSE;
    if (message == WM_CTLCOLORDLG) return reinterpret_cast<INT_PTR>(Brush(background));
    if (message != WM_CTLCOLORSTATIC && message != WM_CTLCOLOREDIT && message != WM_CTLCOLORLISTBOX) return FALSE;
    const auto dc = reinterpret_cast<HDC>(wp);
    const bool field = message != WM_CTLCOLORSTATIC;
    const int id = GetDlgCtrlID(reinterpret_cast<HWND>(lp));
    const COLORREF bg = field ? surface : background;
    SetBkColor(dc,bg);
    SetTextColor(dc, field || id==heading_id || id==brand_id ? ink : secondary);
    return reinterpret_cast<INT_PTR>(Brush(bg));
  }

  void Button(const DRAWITEMSTRUCT& draw, UINT primary = IDOK) const {
    const auto w = draw.hwndItem;
    RECT r = draw.rcItem;
    const bool action = draw.CtlID == primary;
    const bool enabled = (draw.itemState & ODS_DISABLED) == 0;
    const bool focused = (draw.itemState & ODS_FOCUS) != 0;
    const bool hot = GetPropW(w,L"NortSlateHover") || (draw.itemState & ODS_SELECTED);
    const auto bg = contrast ? GetSysColor(COLOR_BTNFACE) : background;
    const auto fill = contrast ? GetSysColor(hot ? COLOR_HIGHLIGHT : COLOR_BTNFACE) :
        (action && enabled ? (hot ? ink : nort::slate::kAccent) : (hot ? selected : surface));
    const auto fg = contrast ? GetSysColor(enabled ? (hot ? COLOR_HIGHLIGHTTEXT : COLOR_BTNTEXT) : COLOR_GRAYTEXT) :
        (enabled ? (action ? nort::slate::kBackground : ink) : secondary);
    auto dc = draw.hDC;
    const auto saved = SaveDC(dc);
    SetDCBrushColor(dc,bg);
    FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    const float radius = static_cast<float>(Px(w, 14));
    if (!contrast && enabled) {
      // Raised glass: a soft drop shadow plus a vertical gradient fill so the
      // control reads as a physical key, not a flat rectangle.
      nort::liquid::PaintShadow(dc, r, radius, Px(w, 3), action ? 0.42f : 0.26f);
      nort::liquid::SurfaceStyle style;
      COLORREF top_ref = surface;
      COLORREF bottom_ref = background;
      if (action) { top_ref = hot ? ink : nort::slate::kAccent; bottom_ref = nort::liquid::kSilverRef; }
      else if (hot) { top_ref = selected; bottom_ref = surface; }
      const auto top = nort::liquid::FromColorRef(top_ref);
      const auto bottom = nort::liquid::FromColorRef(bottom_ref);
      style.top = top;
      style.bottom = nort::liquid::Mix(top, bottom, 0.55f);
      style.border = nort::liquid::Alpha(nort::liquid::kText, action ? 0.30f : 0.10f);
      style.sheen = nort::liquid::Alpha(nort::liquid::kText, 0.18f);
      style.radius = radius;
      nort::liquid::PaintSurface(dc, r, style);
    } else {
      Rounded(dc,r,fill,contrast ? fg : (focused ? nort::slate::kAccent : (action ? fill : border)),Px(w,14));
    }
    wchar_t caption[120]{};
    GetWindowTextW(w,caption,120);
    Text(dc,caption,r,fg,DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    if (focused) {
      // Visible focus ring distinct from hover: a solid 1px outline in the
      // contrasting ink, drawn just inside the rounded fill (WCAG 2.2).
      RECT ring = r;
      InflateRect(&ring, -Px(w, 3), -Px(w, 3));
      Rounded(dc, ring, fill, contrast ? fg : (action ? nort::slate::kBackground : nort::slate::kText), Px(w, 11));
      if (!contrast) nort::liquid::PaintFocusGlow(dc, ring, static_cast<float>(Px(w, 11)), 0.30f);
    }
    RestoreDC(dc,saved);
  }

  void Row(const DRAWITEMSTRUCT& draw, const std::wstring& label,
           const std::wstring& detail = {}, bool avatar = false) const {
    auto dc = draw.hDC;
    const auto saved = SaveDC(dc);
    RECT r = draw.rcItem;
    const auto w = draw.hwndItem;
    const bool chosen = (draw.itemState & ODS_SELECTED) != 0;
    const auto fill = contrast ? GetSysColor(chosen ? COLOR_HIGHLIGHT : COLOR_WINDOW) :
                                 (chosen ? selected : surface);
    auto fg = contrast ? GetSysColor(chosen ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT) : ink;
    SetDCBrushColor(dc,contrast ? GetSysColor(COLOR_WINDOW) : surface);
    FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    InflateRect(&r,-Px(w,2),-Px(w,2));
    const float radius = static_cast<float>(Px(w, 11));
    if (chosen && !contrast) {
      // Selected row: a raised glass tile with a silver indicator rail.
      nort::liquid::PaintShadow(dc, r, radius, Px(w, 3), 0.30f);
      nort::liquid::SurfaceStyle style;
      style.top = nort::liquid::FromColorRef(selected);
      style.bottom = nort::liquid::FromColorRef(surface);
      style.border = nort::liquid::Alpha(nort::liquid::kText, 0.16f);
      style.sheen = nort::liquid::Alpha(nort::liquid::kText, 0.10f);
      style.radius = radius;
      nort::liquid::PaintSurface(dc, r, style);
    } else {
      Rounded(dc,r,fill,contrast ? fill : (chosen ? border : fill),Px(w,11));
    }
    if(chosen) {
      RECT indicator{r.left+Px(w,1),r.top+Px(w,8),r.left+Px(w,4),r.bottom-Px(w,8)};
      SetDCBrushColor(dc,contrast ? fg : (nort::slate::kText));
      FillRect(dc,&indicator,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    RECT text = r;
    text.left += Px(w,10); text.right -= Px(w,10);
    if (avatar) {
      const int size = Px(w,28);
      const int top = (r.top+r.bottom-size)/2;
      RECT tile{text.left,top,text.left+size,top+size};
      Rounded(dc,tile,contrast ? fill : background,contrast ? fg : border,Px(w,12));
      const auto initial = !label.empty() && !IS_HIGH_SURROGATE(label.front()) ? label.substr(0,1) : L"N";
      Text(dc,initial,tile,fg,DT_CENTER | DT_SINGLELINE | DT_VCENTER);
      text.left = tile.right + Px(w,10);
    }
    if (!detail.empty()) {
      RECT upper=text,lower=text;
      upper.bottom=(text.top+text.bottom)/2;
      lower.top=upper.bottom;
      Text(dc,label,upper,fg);
      Text(dc,detail,lower,contrast ? fg : secondary);
    } else Text(dc,label,text,fg);
    if (draw.itemState & ODS_FOCUS) {
      RECT ring = r;
      InflateRect(&ring, -Px(w, 2), -Px(w, 2));
      Rounded(dc, ring, fill, contrast ? fg : nort::slate::kText, radius);
      if (!contrast) nort::liquid::PaintFocusGlow(dc, ring, radius, 0.28f);
    }
    RestoreDC(dc,saved);
  }
};

inline std::wstring RowText(HWND list, UINT index) {
  if (index == static_cast<UINT>(-1)) return {};
  const auto count = SendMessageW(list,LB_GETTEXTLEN,index,0);
  if (count == LB_ERR) return {};
  std::wstring value(static_cast<size_t>(count)+1,L'\0');
  const auto copied=SendMessageW(list,LB_GETTEXT,index,reinterpret_cast<LPARAM>(value.data()));
  if (copied==LB_ERR) return {};
  value.resize(static_cast<size_t>(copied));
  return value;
}
}  // namespace slate
