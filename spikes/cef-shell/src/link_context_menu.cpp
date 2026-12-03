#include "link_context_menu.h"

#include "liquid_material.h"
#include "liquid_paint.h"
#include "liquid_tokens.h"
#include "profiles.h"
#include "vector_icons.h"

#include <windowsx.h>

#include <algorithm>
#include <string>
#include <vector>

// M0085 · MONOCHROME · Liquid Glass context menu.
//
// Replaces the native TrackPopupMenu with an owner-drawn glass popup that shares
// the main menu's material, geometry and type. It stays modal and pumps CEF on
// a timer (the same reentrancy contract the native menu had), keeps full
// keyboard navigation, Escape and click-outside dismissal, and clamps to the
// monitor work area. No new engine: static D2D gradients on demand.

namespace {

using namespace nort::liquid;

constexpr wchar_t kClass[] = L"NortGlassLinkMenu";
constexpr UINT_PTR kPumpTimer = 0x4E31;
constexpr UINT kPumpIntervalMs = 16;

struct Item {
  int id = 0;
  nort::Glyph glyph = nort::Glyph::More;
  std::wstring label;
  bool enabled = true;
  bool section = false;
  bool separator = false;
};

struct Popup {
  HWND window = nullptr;
  HWND owner = nullptr;
  UINT dpi = 96;
  bool dark = true;
  bool running = true;
  bool keyboard = false;
  int active = -1;
  int pressed = -1;
  std::vector<Item> items;
  std::vector<RECT> bounds;
  std::vector<int> selectable;
  HFONT body = nullptr;
  HFONT caption = nullptr;
  int width = 0;
  int height = 0;
  int content_top = 0;
  int content_bottom = 0;

  ~Popup() {
    if (body) DeleteObject(body);
    if (caption) DeleteObject(caption);
  }

  int Px(int value) const { return MulDiv(value, static_cast<int>(dpi), 96); }
};

Popup* Data(HWND window) {
  return reinterpret_cast<Popup*>(GetWindowLongPtrW(window, GWLP_USERDATA));
}

void Text(HDC dc, const std::wstring& text, RECT bounds, COLORREF color, HFONT font,
          UINT flags = DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS) {
  if (font) SelectObject(dc, font);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, color);
  DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &bounds, flags | DT_NOPREFIX);
}

void Layout(Popup& p) {
  const int margin = p.Px(10);
  const int row_h = p.Px(40);
  const int sec_h = p.Px(26);
  const int sep_h = p.Px(9);
  p.width = p.Px(300);
  p.content_top = p.Px(10);
  int y = p.content_top;
  p.bounds.clear();
  p.selectable.clear();
  for (const auto& item : p.items) {
    int h = row_h;
    if (item.separator) h = sep_h;
    else if (item.section) h = sec_h;
    else p.selectable.push_back(static_cast<int>(&item - p.items.data()));
    p.bounds.push_back({margin, y, p.width - margin, y + h});
    y += h;
  }
  p.content_bottom = y + p.Px(8);
  p.height = p.content_bottom;
}

void Paint(Popup& p) {
  PAINTSTRUCT paint{};
  const auto dc = BeginPaint(p.window, &paint);
  const auto saved = SaveDC(dc);
  RECT client{};
  GetClientRect(p.window, &client);

  if (p.dark) {
    PaintSurface(dc, client, PanelSurface(static_cast<float>(p.Px(16))));
  } else {
    FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
  }

  POINT cursor{};
  GetCursorPos(&cursor);
  ScreenToClient(p.window, &cursor);

  for (std::size_t i = 0; i < p.items.size(); ++i) {
    const auto& item = p.items[i];
    const auto& b = p.bounds[i];
    if (item.separator) {
      RECT line{b.left + p.Px(8), (b.top + b.bottom) / 2, b.right - p.Px(8),
                (b.top + b.bottom) / 2 + 1};
      PaintDivider(dc, line, p.dark ? kHairline : D2D1::ColorF(0, 0, 0, 0.08f));
      continue;
    }
    if (item.section) {
      RECT label = b;
      label.left += p.Px(6);
      label.top += p.Px(6);
      Text(dc, item.label, label, p.dark ? RGB(132, 132, 140) : RGB(120, 120, 130),
           p.caption, DT_SINGLELINE | DT_TOP | DT_LEFT);
      continue;
    }
    const bool hot = p.active == static_cast<int>(i);
    const bool hovered = PtInRect(&b, cursor) != FALSE;
    if (hot || hovered) {
      RECT pill = b;
      InflateRect(&pill, -p.Px(2), -p.Px(1));
      const auto radius = static_cast<float>(p.Px(11));
      SurfaceStyle style = hot ? AccentSurface(radius) : CrystalSurface(radius);
      if (hot) {
        PaintShadow(dc, pill, radius, p.Px(3), p.dark ? 0.50f : 0.20f);
        style.sheen = Alpha(kText, 0.20f);
        style.border = Alpha(kText, 0.28f);
      }
      if (!p.dark) {
        style.top = FromColorRef(RGB(244, 244, 246));
        style.bottom = FromColorRef(RGB(230, 230, 234));
        style.border = FromColorRef(RGB(198, 198, 204));
      }
      PaintSurface(dc, pill, style);
      RECT rail{pill.left + p.Px(3), pill.top + p.Px(9), pill.left + p.Px(5),
                pill.bottom - p.Px(9)};
      const auto previous = SetDCBrushColor(dc, p.dark ? kTextRef : RGB(30, 30, 34));
      FillRect(dc, &rail, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
      SetDCBrushColor(dc, previous);
      if (hot && p.keyboard) {
        RECT ring = pill;
        InflateRect(&ring, -1, -1);
        const auto pen = SelectObject(dc, GetStockObject(DC_PEN));
        const auto brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        SetDCPenColor(dc, p.dark ? kTextRef : RGB(30, 30, 34));
        RoundRect(dc, ring.left, ring.top, ring.right, ring.bottom, radius, radius);
        SelectObject(dc, brush);
        SelectObject(dc, pen);
      }
    }
    const COLORREF ink = !item.enabled
                             ? (p.dark ? RGB(96, 99, 112) : RGB(150, 152, 164))
                             : (p.dark ? kTextRef : RGB(24, 26, 34));
    RECT glyph{b.left + p.Px(10), (b.top + b.bottom) / 2 - p.Px(9),
               b.left + p.Px(10) + p.Px(18), (b.top + b.bottom) / 2 + p.Px(9)};
    nort::DrawGlyphEx(dc, glyph, item.glyph, ink, 1.5f);
    RECT text{b.left + p.Px(38), b.top, b.right - p.Px(10), b.bottom};
    Text(dc, item.label, text, ink, p.body);
  }

  RestoreDC(dc, saved);
  EndPaint(p.window, &paint);
}

int RowAt(Popup& p, POINT point) {
  for (std::size_t i = 0; i < p.items.size(); ++i) {
    if (p.items[i].section || p.items[i].separator) continue;
    if (PtInRect(&p.bounds[i], point)) return static_cast<int>(i);
  }
  return -1;
}

void Select(Popup& p, int row) {
  if (row < 0 || row >= static_cast<int>(p.items.size())) return;
  if (p.items[row].section || p.items[row].separator || !p.items[row].enabled) return;
  if (p.active == row) return;
  p.active = row;
  InvalidateRect(p.window, nullptr, FALSE);
}

void Move(Popup& p, int direction) {
  if (p.selectable.empty()) return;
  int index = -1;
  for (std::size_t i = 0; i < p.selectable.size(); ++i) {
    if (p.selectable[i] == p.active) { index = static_cast<int>(i); break; }
  }
  for (std::size_t step = 0; step < p.selectable.size(); ++step) {
    index = (index + direction + static_cast<int>(p.selectable.size())) %
            static_cast<int>(p.selectable.size());
    const int candidate = p.selectable[static_cast<std::size_t>(index)];
    if (p.items[candidate].enabled) { Select(p, candidate); return; }
  }
}

void Choose(Popup& p, int row) {
  if (row < 0 || row >= static_cast<int>(p.items.size())) return;
  if (p.items[row].section || p.items[row].separator || !p.items[row].enabled) return;
  p.active = row;
  p.running = false;
}

void Hide(Popup& p) {
  p.running = false;
  if (IsWindow(p.window)) ShowWindow(p.window, SW_HIDE);
}

void CALLBACK PumpTick(HWND, UINT, UINT_PTR id, DWORD) {
  if (id != kPumpTimer) return;
  CefDoMessageLoopWork();
}

LRESULT CALLBACK Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  auto* p = Data(window);
  if (message == WM_NCCREATE) {
    const auto* creation = reinterpret_cast<CREATESTRUCTW*>(lparam);
    auto* incoming = static_cast<Popup*>(creation->lpCreateParams);
    incoming->window = window;
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(incoming));
    return TRUE;
  }
  if (!p) return DefWindowProcW(window, message, wparam, lparam);
  switch (message) {
    case WM_CREATE:
      ApplyFlyout(window);
      return 0;
    case WM_ERASEBKGND:
      return 1;
    case WM_PAINT:
      Paint(*p);
      return 0;
    case WM_MOUSEMOVE: {
      if (!p->keyboard) Select(*p, RowAt(*p, {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)}));
      TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, window, 0};
      TrackMouseEvent(&track);
      return 0;
    }
    case WM_MOUSELEAVE:
      if (!p->keyboard) { p->active = -1; InvalidateRect(window, nullptr, FALSE); }
      return 0;
    case WM_LBUTTONDOWN:
      p->pressed = RowAt(*p, {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)});
      return 0;
    case WM_LBUTTONUP: {
      const int row = RowAt(*p, {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)});
      if (row >= 0 && row == p->pressed) Choose(*p, row);
      p->pressed = -1;
      return 0;
    }
    case WM_RBUTTONDOWN:
      Hide(*p);
      return 0;
    case WM_KEYDOWN: {
      p->keyboard = true;
      switch (wparam) {
        case VK_ESCAPE: Hide(*p); return 0;
        case VK_UP: Move(*p, -1); return 0;
        case VK_DOWN: Move(*p, 1); return 0;
        case VK_HOME: if (!p->selectable.empty()) Select(*p, p->selectable.front()); return 0;
        case VK_END: if (!p->selectable.empty()) Select(*p, p->selectable.back()); return 0;
        case VK_TAB: Move(*p, (GetKeyState(VK_SHIFT) < 0) ? -1 : 1); return 0;
        case VK_RETURN:
        case VK_SPACE:
          if (p->active < 0) Move(*p, 1);
          Choose(*p, p->active);
          return 0;
      }
      break;
    }
    case WM_KILLFOCUS:
      Hide(*p);
      return 0;
    case WM_DPICHANGED: {
      p->dpi = HIWORD(wparam);
      Layout(*p);
      SetWindowPos(window, nullptr, 0, 0, p->width, p->height,
                   SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
      InvalidateRect(window, nullptr, FALSE);
      return 0;
    }
    case WM_SETTINGCHANGE:
    case WM_DWMCOMPOSITIONCHANGED:
      p->dark = !HighContrast();
      ApplyFlyout(window);
      InvalidateRect(window, nullptr, FALSE);
      return 0;
    case WM_CLOSE:
      Hide(*p);
      return 0;
  }
  return DefWindowProcW(window, message, wparam, lparam);
}

bool Register() {
  WNDCLASSEXW cls{};
  cls.cbSize = sizeof(cls);
  cls.style = CS_DROPSHADOW;
  cls.lpfnWndProc = Proc;
  cls.hInstance = GetModuleHandleW(nullptr);
  cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  cls.lpszClassName = kClass;
  return RegisterClassExW(&cls) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

nort::Glyph GlyphFor(const std::wstring& label) {
  // Map by the English row text BuildLinkMenu produces; unknown rows get More.
  if (label.find(L"Open link") != std::wstring::npos) return nort::Glyph::External;
  if (label.find(L"new tab") != std::wstring::npos) return nort::Glyph::Plus;
  if (label.find(L"Copy") != std::wstring::npos) return nort::Glyph::Import;
  if (label.find(L"Save") != std::wstring::npos) return nort::Glyph::Download;
  if (label.find(L"image") != std::wstring::npos) return nort::Glyph::More;
  return nort::Glyph::More;
}

}  // namespace

int LinkMenu::Show(HWND owner, POINT screen,
                   const std::vector<nort::links::LinkMenuRow>& rows, Pump pump) {
  if (rows.empty()) return 0;
  if (!Register()) return 0;

  Popup p;
  p.owner = owner;
  p.dpi = owner ? GetDpiForWindow(owner) : 96;
  if (!p.dpi) p.dpi = 96;
  p.dark = !HighContrast();
  for (const auto& row : rows) {
    Item item;
    if (row.kind == nort::links::LinkMenuRow::Kind::Separator) {
      item.separator = true;
    } else if (row.kind == nort::links::LinkMenuRow::Kind::Section) {
      item.section = true;
      item.label = NortText(row.english, row.spanish);
    } else {
      item.id = row.id;
      item.label = NortText(row.english, row.spanish);
      item.enabled = row.enabled;
      item.glyph = GlyphFor(row.english);
    }
    p.items.push_back(std::move(item));
  }
  p.body = CreateFontW(-p.Px(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH, L"Segoe UI Variable Text");
  p.caption = CreateFontW(-p.Px(10), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Variable Text");
  Layout(p);

  // Clamp to the monitor work area so a right click near the task bar never
  // pushes the last row off screen.
  MONITORINFO monitor{sizeof(monitor)};
  if (GetMonitorInfoW(MonitorFromPoint(screen, MONITOR_DEFAULTTONEAREST), &monitor)) {
    const auto& work = monitor.rcWork;
    if (screen.x + p.width > work.right) screen.x = std::max<LONG>(work.left, work.right - p.width - 4);
    if (screen.y + p.height > work.bottom) screen.y = std::max<LONG>(work.top, work.bottom - p.height - 4);
    if (screen.x < work.left) screen.x = work.left;
    if (screen.y < work.top) screen.y = work.top;
  }

  p.window = CreateWindowExW(WS_EX_TOOLWINDOW, kClass, L"NORT",
                             WS_POPUP | WS_CLIPCHILDREN, screen.x, screen.y, p.width,
                             p.height, owner, nullptr, GetModuleHandleW(nullptr), &p);
  if (!p.window) return 0;

  p.keyboard = true;
  if (!p.selectable.empty()) p.active = p.selectable.front();
  ShowWindow(p.window, SW_SHOW);
  SetForegroundWindow(p.window);
  SetFocus(p.window);
  SetCapture(p.window);
  if (pump) SetTimer(nullptr, kPumpTimer, kPumpIntervalMs, PumpTick);

  MSG message{};
  while (p.running && GetMessageW(&message, nullptr, 0, 0) > 0) {
    if (!IsWindow(p.window)) break;
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
  if (pump) KillTimer(nullptr, kPumpTimer);
  if (GetCapture() == p.window) ReleaseCapture();
  DestroyWindow(p.window);
  const int chosen = (p.running || p.active < 0)
                         ? 0
                         : p.items[static_cast<std::size_t>(p.active)].id;
  return chosen;
}