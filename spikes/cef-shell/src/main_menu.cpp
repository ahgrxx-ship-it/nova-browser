#include "main_menu.h"

#include "liquid_material.h"
#include "liquid_paint.h"
#include "liquid_tokens.h"
#include "menu_layout.h"
#include "profiles.h"
#include "vector_icons.h"

#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

// NORT Liquid command panel.
//
// Replaces the flat resource dialog with a floating glass panel that is
// positioned inside the monitor work area, follows DPI, and is driven by the
// keyboard as well as the pointer. The panel is a popup so DWM can apply the
// Acrylic material behind it; only static gradients are painted on top.

namespace {

using namespace nort::liquid;

// Diagnostic trace, enabled only when NORT_LIQUID_TRACE names a file. Keeps
// the shipping path free of logging while making flyout failures observable.
void Trace(const char* stage) {
  wchar_t path[MAX_PATH]{};
  if (GetEnvironmentVariableW(L"NORT_LIQUID_TRACE", path, MAX_PATH) == 0) return;
  const auto file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                                OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return;
  char line[160]{};
  const int length = wsprintfA(line, "%s err=%lu\r\n", stage, GetLastError());
  DWORD written = 0;
  WriteFile(file, line, static_cast<DWORD>(length), &written, nullptr);
  CloseHandle(file);
}

constexpr wchar_t kClass[] = L"NortLiquidMenu";
// Mirrors TabManager::kWorkspaceLimit and extensions::kFolderLimit. The menu
// only lists stored names; the managers still own the limits.
constexpr std::size_t kWorkspaceRows = 8;
constexpr std::size_t kExtensionRows = 8;

// A stored path is shown by its leaf name so rows stay readable; the full path
// is still what the confirmation dialog and the loader use.
std::wstring LeafName(const std::wstring& path) {
  const auto leaf = std::filesystem::path(path).filename().wstring();
  return leaf.empty() ? path : leaf;
}

struct Row {
  enum class Kind { Section, Action } kind = Kind::Action;
  int id = 0;
  nort::Glyph glyph = nort::Glyph::Menu;
  std::wstring label;
  std::wstring hint;
  bool enabled = true;
};

struct Panel {
  HWND window = nullptr;
  HWND owner = nullptr;
  UINT dpi = 96;
  bool dark = true;
  bool running = true;
  bool keyboard = false;
  int active = -1;
  int pressed = -1;
  std::vector<Row> rows;
  std::vector<RECT> row_bounds;
  std::vector<int> selectable;
  RECT header{};
  RECT footer{};
  HFONT body = nullptr;
  HFONT heading = nullptr;
  HFONT caption = nullptr;
  HBRUSH canvas = nullptr;
  int width = 0;
  int height = 0;
  int max_height = 0;
  int scroll = 0;
  int scroll_max = 0;
  int content_top = 0;
  int content_bottom = 0;

  ~Panel() {
    if (body) DeleteObject(body);
    if (heading) DeleteObject(heading);
    if (caption) DeleteObject(caption);
    if (canvas) DeleteObject(canvas);
  }

  int Px(int value) const { return MulDiv(value, static_cast<int>(dpi), 96); }
};

Panel* Data(HWND window) {
  return reinterpret_cast<Panel*>(GetWindowLongPtrW(window, GWLP_USERDATA));
}

void Text(HDC dc, const std::wstring& text, RECT bounds, COLORREF color, HFONT font,
          UINT flags = DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS) {
  if (font) SelectObject(dc, font);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, color);
  DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &bounds, flags | DT_NOPREFIX);
}

void Layout(Panel& panel) {
  const int margin = panel.Px(12);
  const int row_height = panel.Px(46);
  const int section_height = panel.Px(34);
  const int footer_height = panel.Px(40);
  panel.width = panel.Px(380);
  // The panel can grow taller than the work area on short screens, so rows are
  // measured once, then windowed: only max_height is shown and the rest is
  // reachable by wheel, keyboard and the scrollbar.
  panel.header = {0, 0, panel.width, panel.Px(82)};
  panel.selectable.clear();
  int rows_height = 0;
  for (std::size_t i = 0; i < panel.rows.size(); ++i) {
    const auto& row = panel.rows[i];
    if (row.kind == Row::Kind::Action) panel.selectable.push_back(static_cast<int>(i));
    rows_height += row.kind == Row::Kind::Section ? section_height : row_height;
  }
  const auto metrics = nort::menu::Measure(panel.header.bottom, footer_height, panel.Px(6),
                                           rows_height, panel.max_height, panel.scroll);
  panel.height = metrics.height;
  panel.footer = {0, metrics.content_bottom, panel.width, panel.height};
  panel.content_top = metrics.content_top;
  panel.content_bottom = metrics.content_bottom;
  panel.scroll_max = metrics.scroll_max;
  panel.scroll = metrics.scroll;
  panel.row_bounds.clear();
  panel.row_bounds.reserve(panel.rows.size());
  int y = panel.content_top - panel.scroll;
  for (const auto& row : panel.rows) {
    const int height = row.kind == Row::Kind::Section ? section_height : row_height;
    panel.row_bounds.push_back({margin, y, panel.width - margin, y + height});
    y += height;
  }
}

void ScrollBy(Panel& panel, int delta) {
  const int next = std::clamp(panel.scroll + delta, 0, panel.scroll_max);
  if (next == panel.scroll) return;
  panel.scroll = next;
  Layout(panel);
  InvalidateRect(panel.window, nullptr, FALSE);
}

void EnsureVisible(Panel& panel, int row) {
  if (row < 0 || row >= static_cast<int>(panel.row_bounds.size())) return;
  const auto& bounds = panel.row_bounds[static_cast<std::size_t>(row)];
  if (bounds.bottom > panel.content_bottom) {
    ScrollBy(panel, bounds.bottom - panel.content_bottom + panel.Px(4));
  } else if (bounds.top < panel.content_top) {
    ScrollBy(panel, bounds.top - panel.content_top - panel.Px(4));
  }
}

void Paint(Panel& panel) {
  PAINTSTRUCT paint{};
  const auto dc = BeginPaint(panel.window, &paint);
  const auto saved = SaveDC(dc);
  RECT client{};
  GetClientRect(panel.window, &client);

  // Base: if the system refused the Acrylic material (high contrast, battery
  // saver, old build) paint an opaque crystal so text contrast never depends
  // on the desktop wallpaper.
  if (panel.dark) {
    PaintSurface(dc, client, PanelSurface(static_cast<float>(panel.Px(14))));
  } else {
    FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
  }

  // Header: brand tile with the compass mark, title and hint. The tile is a
  // rounded squircle with a soft top sheen so the mark reads as a physical
  // object on the glass, not a flat glyph.
  const int tile = panel.Px(40);
  RECT tile_rect{panel.Px(18), panel.Px(20), panel.Px(18) + tile, panel.Px(20) + tile};
  SurfaceStyle tile_style;
  tile_style.top = panel.dark ? FromColorRef(RGB(58, 58, 63)) : FromColorRef(RGB(250, 250, 251));
  tile_style.bottom = panel.dark ? FromColorRef(RGB(30, 30, 34)) : FromColorRef(RGB(228, 228, 232));
  tile_style.border = panel.dark ? Alpha(kText, 0.14f) : D2D1::ColorF(0, 0, 0, 0.10f);
  tile_style.sheen = Alpha(kText, 0.20f);
  tile_style.radius = static_cast<float>(panel.Px(12));
  PaintSurface(dc, tile_rect, tile_style);
  RECT icon{tile_rect.left + panel.Px(9), tile_rect.top + panel.Px(9),
            tile_rect.right - panel.Px(9), tile_rect.bottom - panel.Px(9)};
  nort::DrawGlyphEx(dc, icon, nort::Glyph::Compass, panel.dark ? kTextRef : RGB(28, 28, 32), 1.7f);
  RECT title{panel.Px(70), panel.Px(20), client.right - panel.Px(18), panel.Px(46)};
  Text(dc, L"NORT", title, panel.dark ? kTextRef : RGB(18, 18, 22), panel.heading);
  RECT subtitle{panel.Px(70), panel.Px(44), client.right - panel.Px(18), panel.Px(64)};
  Text(dc, NortText(L"Command center", L"Centro de mandos"), subtitle,
       panel.dark ? kMutedRef : RGB(96, 96, 104), panel.caption);
  RECT divider{panel.Px(16), panel.Px(72), client.right - panel.Px(16), panel.Px(74)};
  PaintDivider(dc, divider, panel.dark ? kHairline : D2D1::ColorF(0, 0, 0, 0.08f));

  POINT cursor{};
  GetCursorPos(&cursor);
  ScreenToClient(panel.window, &cursor);

  // Rows scroll inside the band between header and footer.
  const auto clip_saved = SaveDC(dc);
  IntersectClipRect(dc, 0, panel.content_top, client.right, panel.content_bottom);
  for (std::size_t i = 0; i < panel.rows.size(); ++i) {
    const auto& row = panel.rows[i];
    const auto& bounds = panel.row_bounds[i];
    if (bounds.bottom <= panel.content_top || bounds.top >= panel.content_bottom) continue;
    if (row.kind == Row::Kind::Section) {
      RECT label = bounds;
      label.left += panel.Px(14);
      label.top += panel.Px(10);
      Text(dc, row.label, label, panel.dark ? RGB(132, 132, 140) : RGB(120, 120, 130),
           panel.caption, DT_SINGLELINE | DT_TOP | DT_LEFT);
      continue;
    }
    const bool hot = panel.active == static_cast<int>(i);
    const bool hovered = PtInRect(&bounds, cursor) != FALSE &&
                         cursor.y >= panel.content_top && cursor.y < panel.content_bottom;
    if (hot || hovered) {
      RECT pill = bounds;
      InflateRect(&pill, -panel.Px(3), -panel.Px(1));
      const auto radius = static_cast<float>(panel.Px(13));
      // Selected: a raised glass pill with a silver edge and a soft outer glow.
      // Hover: a quieter crystal so the two states never read the same.
      SurfaceStyle style = hot ? AccentSurface(radius) : CrystalSurface(radius);
      if (hot) {
        PaintShadow(dc, pill, radius, panel.Px(4), panel.dark ? 0.55f : 0.22f);
        style.sheen = Alpha(kText, 0.22f);
        style.border = Alpha(kText, 0.30f);
      }
      if (!panel.dark) {
        style.top = FromColorRef(RGB(244, 244, 246));
        style.bottom = FromColorRef(RGB(230, 230, 234));
        style.border = FromColorRef(RGB(198, 198, 204));
      }
      PaintSurface(dc, pill, style);
      // Accent rail: a bright silver bar that marks the active row.
      RECT rail{pill.left + panel.Px(4), pill.top + panel.Px(11), pill.left + panel.Px(7),
                pill.bottom - panel.Px(11)};
      const auto previous = SetDCBrushColor(dc, panel.dark ? kTextRef : RGB(30, 30, 34));
      FillRect(dc, &rail, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
      SetDCBrushColor(dc, previous);
      // Keyboard focus ring: a distinct 1px outline, separate from hover, so
      // keyboard users always see where they are (WCAG 2.2 visible focus).
      if (hot && panel.keyboard) {
        RECT ring = pill;
        InflateRect(&ring, -1, -1);
        const auto pen = SelectObject(dc, GetStockObject(DC_PEN));
        const auto brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        SetDCBrushColor(dc, panel.dark ? kTextRef : RGB(30, 30, 34));
        SetDCPenColor(dc, panel.dark ? kTextRef : RGB(30, 30, 34));
        RoundRect(dc, ring.left, ring.top, ring.right, ring.bottom, radius, radius);
        SelectObject(dc, brush);
        SelectObject(dc, pen);
      }
    }
    const COLORREF ink = !row.enabled
                             ? (panel.dark ? RGB(96, 99, 112) : RGB(150, 152, 164))
                             : (panel.dark ? kTextRef : RGB(24, 26, 34));
    RECT glyph{bounds.left + panel.Px(14), (bounds.top + bounds.bottom) / 2 - panel.Px(11),
               bounds.left + panel.Px(14) + panel.Px(22),
               (bounds.top + bounds.bottom) / 2 + panel.Px(11)};
    nort::DrawGlyphEx(dc, glyph, row.glyph, ink, 1.6f);
    RECT text{bounds.left + panel.Px(48), bounds.top, bounds.right - panel.Px(14),
              bounds.bottom};
    if (!row.hint.empty()) {
      RECT hint = text;
      hint.left = hint.right - panel.Px(104);
      Text(dc, row.hint, hint, panel.dark ? RGB(120, 120, 128) : RGB(120, 120, 130),
           panel.caption, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_END_ELLIPSIS);
      text.right = hint.left - panel.Px(10);
    }
    Text(dc, row.label, text, ink, panel.body);
  }
  RestoreDC(dc, clip_saved);

  if (panel.scroll_max > 0) {
    const int x = client.right - panel.Px(6);
    RECT track{x, panel.content_top + panel.Px(6), x + panel.Px(2),
               panel.content_bottom - panel.Px(6)};
    const int track_height = std::max(1, static_cast<int>(track.bottom - track.top));
    const int visible = std::max(1, panel.content_bottom - panel.content_top);
    const int content = visible + panel.scroll_max;
    const int thumb_height = std::max(panel.Px(28), track_height * visible / content);
    const int thumb_top =
        track.top + (track_height - thumb_height) * panel.scroll / panel.scroll_max;
    RECT thumb{track.left, thumb_top, track.right, thumb_top + thumb_height};
    const auto previous =
        SetDCBrushColor(dc, panel.dark ? RGB(110, 114, 130) : RGB(168, 172, 188));
    FillRect(dc, &thumb, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetDCBrushColor(dc, previous);
  }

  // Footer.
  RECT footer_line{panel.Px(14), panel.footer.top, client.right - panel.Px(14),
                   panel.footer.top + panel.Px(2)};
  PaintDivider(dc, footer_line, panel.dark ? kHairline : D2D1::ColorF(0, 0, 0, 0.08f));
  RECT footer_text{panel.Px(18), panel.footer.top + panel.Px(8),
                   client.right - panel.Px(18), panel.footer.bottom - panel.Px(4)};
  Text(dc, NortText(L"Esc closes \u00b7 arrows navigate", L"Esc cierra \u00b7 flechas navegan"),
       footer_text, panel.dark ? RGB(110, 114, 132) : RGB(120, 124, 140), panel.caption);

  RestoreDC(dc, saved);
  EndPaint(panel.window, &paint);
}

int RowAt(Panel& panel, POINT point) {
  if (point.y < panel.content_top || point.y >= panel.content_bottom) return -1;
  for (std::size_t i = 0; i < panel.row_bounds.size(); ++i) {
    if (panel.rows[i].kind != Row::Kind::Action) continue;
    if (PtInRect(&panel.row_bounds[i], point)) return static_cast<int>(i);
  }
  return -1;
}

void Select(Panel& panel, int row) {
  if (row < 0 || row >= static_cast<int>(panel.rows.size())) return;
  if (panel.rows[row].kind != Row::Kind::Action || !panel.rows[row].enabled) return;
  if (panel.active == row) return;
  panel.active = row;
  EnsureVisible(panel, row);
  InvalidateRect(panel.window, nullptr, FALSE);
}

void Move(Panel& panel, int direction) {
  if (panel.selectable.empty()) return;
  int index = -1;
  for (std::size_t i = 0; i < panel.selectable.size(); ++i) {
    if (panel.selectable[i] == panel.active) {
      index = static_cast<int>(i);
      break;
    }
  }
  for (std::size_t step = 0; step < panel.selectable.size(); ++step) {
    index = (index + direction + static_cast<int>(panel.selectable.size())) %
            static_cast<int>(panel.selectable.size());
    const int candidate = panel.selectable[static_cast<std::size_t>(index)];
    if (panel.rows[candidate].enabled) {
      Select(panel, candidate);
      return;
    }
  }
}

void Choose(Panel& panel, int row) {
  if (row < 0 || row >= static_cast<int>(panel.rows.size())) return;
  if (panel.rows[row].kind != Row::Kind::Action || !panel.rows[row].enabled) return;
  panel.active = row;
  panel.running = false;
}

void Hide(Panel& panel) {
  panel.running = false;
  if (IsWindow(panel.window)) ShowWindow(panel.window, SW_HIDE);
}

LRESULT CALLBACK Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  auto* panel = Data(window);
  if (message == WM_NCCREATE) {
    const auto* creation = reinterpret_cast<CREATESTRUCTW*>(lparam);
    auto* incoming = static_cast<Panel*>(creation->lpCreateParams);
    incoming->window = window;
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(incoming));
    return TRUE;
  }
  if (!panel) return DefWindowProcW(window, message, wparam, lparam);
  switch (message) {
    case WM_CREATE:
      ApplyFlyout(window);
      return 0;
    case WM_ERASEBKGND:
      return 1;
    case WM_PAINT:
      Paint(*panel);
      return 0;
    case WM_MOUSEMOVE: {
      if (!panel->keyboard) {
        const int row = RowAt(*panel, {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)});
        Select(*panel, row);
      }
      TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, window, 0};
      TrackMouseEvent(&track);
      return 0;
    }
    case WM_MOUSELEAVE:
      if (!panel->keyboard) {
        panel->active = -1;
        InvalidateRect(window, nullptr, FALSE);
      }
      return 0;
    case WM_MOUSEWHEEL: {
      const int steps = GET_WHEEL_DELTA_WPARAM(wparam) / WHEEL_DELTA;
      if (steps) ScrollBy(*panel, -steps * panel->Px(42) * 2);
      return 0;
    }
    case WM_LBUTTONDOWN: {
      const int row = RowAt(*panel, {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)});
      panel->pressed = row;
      return 0;
    }
    case WM_LBUTTONUP: {
      const int row = RowAt(*panel, {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)});
      if (row >= 0 && row == panel->pressed) Choose(*panel, row);
      panel->pressed = -1;
      return 0;
    }
    case WM_RBUTTONDOWN:
      Hide(*panel);
      return 0;
    case WM_KEYDOWN: {
      panel->keyboard = true;
      switch (wparam) {
        case VK_ESCAPE:
          Hide(*panel);
          return 0;
        case VK_UP:
          Move(*panel, -1);
          return 0;
        case VK_DOWN:
          Move(*panel, 1);
          return 0;
        case VK_HOME:
          if (!panel->selectable.empty()) Select(*panel, panel->selectable.front());
          return 0;
        case VK_END:
          if (!panel->selectable.empty()) Select(*panel, panel->selectable.back());
          return 0;
        case VK_TAB:
          Move(*panel, (GetKeyState(VK_SHIFT) < 0) ? -1 : 1);
          return 0;
        case VK_RETURN:
        case VK_SPACE:
          if (panel->active < 0) Move(*panel, 1);
          Choose(*panel, panel->active);
          return 0;
      }
      break;
    }
    case WM_KILLFOCUS:
      Hide(*panel);
      return 0;
    case WM_DPICHANGED: {
      panel->dpi = HIWORD(wparam);
      MONITORINFO monitor{sizeof(monitor)};
      if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) {
        panel->max_height =
            std::max(320, static_cast<int>(monitor.rcWork.bottom - monitor.rcWork.top) -
                              panel->Px(24));
      }
      Layout(*panel);
      SetWindowPos(window, nullptr, 0, 0, panel->width, panel->height,
                   SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
      InvalidateRect(window, nullptr, FALSE);
      return 0;
    }
    case WM_SETTINGCHANGE:
    case WM_DWMCOMPOSITIONCHANGED:
      panel->dark = !HighContrast();
      ApplyFlyout(window);
      InvalidateRect(window, nullptr, FALSE);
      return 0;
    case WM_CLOSE:
      Hide(*panel);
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

// Places the panel next to the menu button, then clamps it to the work area of
// the monitor that owns the browser window so it can never leave the screen.
POINT Anchor(HWND owner, int width, int height) {
  RECT window{};
  GetWindowRect(owner, &window);
  MONITORINFO monitor{sizeof(monitor)};
  GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor);
  const auto& work = monitor.rcWork;
  int x = window.right - width - 16;
  int y = window.top + 96;
  if (y + height > work.bottom) y = std::max<LONG>(work.top + 8, work.bottom - height - 8);
  if (x + width > work.right) x = work.right - width - 8;
  if (x < work.left) x = work.left + 8;
  if (y < work.top) y = work.top + 8;
  return {x, y};
}

}  // namespace

int ShowNortMenu(HWND owner, bool previous_restored, bool restore_at_start, bool chrome_lab,
                 bool can_reopen, bool tab_pinned, bool tab_muted,
                 const std::vector<std::wstring>& workspaces,
                 bool can_restore_workspace,
                 const std::vector<std::wstring>& extension_folders) {
  Trace("enter");
  if (!owner) { Trace("no-owner"); return 0; }
  if (!Register()) { Trace("register-failed"); return 0; }
  Trace("registered");
  Panel panel;
  panel.owner = owner;
  panel.dpi = GetDpiForWindow(owner);
  if (!panel.dpi) panel.dpi = 96;
  panel.dark = !HighContrast();
  MONITORINFO monitor{sizeof(monitor)};
  if (GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor)) {
    panel.max_height = std::max(
        320, static_cast<int>(monitor.rcWork.bottom - monitor.rcWork.top) - panel.Px(24));
  }

  const auto add = [&panel](int id, nort::Glyph glyph, const std::wstring& label,
                            const std::wstring& hint = {}, bool enabled = true) {
    Row row;
    row.kind = Row::Kind::Action;
    row.id = id;
    row.glyph = glyph;
    row.label = label;
    row.hint = hint;
    row.enabled = enabled;
    panel.rows.push_back(std::move(row));
  };
  const auto section = [&panel](const std::wstring& label) {
    Row row;
    row.kind = Row::Kind::Section;
    row.label = label;
    panel.rows.push_back(std::move(row));
  };

  // Every row maps to a handler in CefHost::OpenLibrary; sections only group
  // functions that already exist, so nothing here is decorative.
  section(NortText(L"NAVIGATION", L"NAVEGACI\u00d3N"));
  add(50, nort::Glyph::Plus, NortText(L"New tab", L"Nueva pesta\u00f1a"), L"Ctrl+T");
  add(51, nort::Glyph::Plus, NortText(L"New window", L"Nueva ventana"), L"Ctrl+N");
  add(18, nort::Glyph::Home, NortText(L"Home", L"Inicio"), L"Alt+Home");
  add(1, nort::Glyph::Star, NortText(L"Favorites", L"Favoritos"));
  add(2, nort::Glyph::History, NortText(L"History", L"Historial"));
  add(8, nort::Glyph::Download, NortText(L"Downloads", L"Descargas"), L"Ctrl+J");
  add(3, nort::Glyph::Restore, NortText(L"Restore session", L"Restaurar sesi\u00f3n"),
      previous_restored ? NortText(L"Saved", L"Guardada") : std::wstring(), !previous_restored);
  section(NortText(L"TABS", L"PESTA\u00d1AS"));
  add(10, nort::Glyph::Restore, NortText(L"Reopen closed tab", L"Reabrir pesta\u00f1a cerrada"),
      L"Ctrl+Shift+T", can_reopen);
  add(11, nort::Glyph::Plus, NortText(L"Duplicate tab", L"Duplicar pesta\u00f1a"));
  add(12, nort::Glyph::Star,
      tab_pinned ? NortText(L"Unpin tab", L"Desfijar pesta\u00f1a")
                 : NortText(L"Pin tab", L"Fijar pesta\u00f1a"));
  add(13, nort::Glyph::Info,
      tab_muted ? NortText(L"Unmute tab", L"Activar sonido")
                : NortText(L"Mute tab", L"Silenciar pesta\u00f1a"));
  add(15, nort::Glyph::Search, NortText(L"Search tabs", L"Buscar pesta\u00f1as"),
      L"Ctrl+Shift+A");
  add(16, nort::Glyph::Menu, NortText(L"Command center", L"Centro de mandos"),
      L"Ctrl+K");
  add(14, nort::Glyph::Import, NortText(L"Save workspace", L"Guardar espacio"));
  section(NortText(L"ZOOM", L"ZOOM"));
  add(30, nort::Glyph::ZoomIn, NortText(L"Zoom in", L"Acercar"), L"Ctrl++");
  add(31, nort::Glyph::ZoomOut, NortText(L"Zoom out", L"Alejar"), L"Ctrl+-");
  add(32, nort::Glyph::ZoomReset, NortText(L"Reset zoom", L"Restablecer zoom"), L"Ctrl+0");
  if (!workspaces.empty() || can_restore_workspace) {
    section(NortText(L"WORKSPACES", L"ESPACIOS"));
    std::size_t shown = 0;
    for (const auto& name : workspaces) {
      if (shown++ == kWorkspaceRows) break;
      add(20 + static_cast<int>(shown) - 1, nort::Glyph::Globe, name,
          NortText(L"Open", L"Abrir"));
    }
    if (can_restore_workspace) {
      add(28, nort::Glyph::Restore,
          NortText(L"Restore deleted workspace", L"Restaurar espacio borrado"));
    }
  }
  section(NortText(L"PERFORMANCE", L"RENDIMIENTO"));
  add(40, nort::Glyph::Info, NortText(L"Feather panel", L"Panel Feather"),
      NortText(L"Tabs and memory", L"Pesta\u00f1as y memoria"));
  section(NortText(L"ACCOUNT", L"CUENTA"));
  add(5, nort::Glyph::Profile, NortText(L"Profiles", L"Perfiles"));
  add(6, nort::Glyph::Import, NortText(L"Import favorites (HTML)", L"Importar favoritos (HTML)"));
  if (chrome_lab) {
    add(9, nort::Glyph::Extensions,
        NortText(L"Extensions \u00b7 Chrome lab", L"Extensiones \u00b7 Chrome lab"));
    add(60, nort::Glyph::Plus,
        NortText(L"Add extension folder", L"A\u00f1adir carpeta de extensi\u00f3n"),
        NortText(L"Restart", L"Reiniciar"));
    std::size_t shown = 0;
    for (const auto& folder : extension_folders) {
      if (shown == kExtensionRows) break;
      add(61 + static_cast<int>(shown), nort::Glyph::Close, LeafName(folder),
          NortText(L"Remove", L"Quitar"));
      ++shown;
    }
  }
  section(NortText(L"SYSTEM", L"SISTEMA"));
  add(4, nort::Glyph::Power,
      restore_at_start ? NortText(L"Startup: restore tabs", L"Inicio: restaurar pesta\u00f1as")
                       : NortText(L"Startup: NORT Home", L"Inicio: NORT Home"),
      NortText(L"Change", L"Cambiar"));
  add(41, nort::Glyph::Info, NortText(L"Privacy and storage", L"Privacidad y almacenamiento"),
      NortText(L"Permissions, backup", L"Permisos, copia"));
  add(7, nort::Glyph::Settings, NortText(L"Settings", L"Ajustes"));
  add(52, nort::Glyph::Power, NortText(L"Exit", L"Salir"), L"Alt+F4");
  section(NortText(L"HELP", L"AYUDA"));
  add(19, nort::Glyph::Info, NortText(L"About NORT", L"Acerca de NORT"));

  panel.body = CreateFontW(-panel.Px(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Variable Text");
  panel.heading = CreateFontW(-panel.Px(24), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Variable Display");
  panel.caption = CreateFontW(-panel.Px(11), 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Variable Text");
  Layout(panel);
  const auto at = Anchor(owner, panel.width, panel.height);

  panel.window = CreateWindowExW(WS_EX_TOOLWINDOW, kClass, L"NORT",
                                 WS_POPUP | WS_CLIPCHILDREN, at.x, at.y, panel.width,
                                 panel.height, owner, nullptr, GetModuleHandleW(nullptr),
                                 &panel);
  if (!panel.window) { Trace("create-failed"); return 0; }
  Trace("created");

  // Keyboard first: preselect the first enabled row so Enter always works.
  panel.keyboard = true;
  if (!panel.selectable.empty()) panel.active = panel.selectable.front();

  // Open transition (Liquid Glass): a short scale + fade on the popup, driven by
  // a layered-window alpha ramp and a window-size ease around the anchor. This
  // is compositor/DWM friendly (no per-frame blur, no animation engine) and it
  // degrades to an instant show when the system asks for reduced motion.
  const bool reduced = [] {
    BOOL value = FALSE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &value, 0) && !value;
  }();
  if (reduced) {
    ShowWindow(panel.window, SW_SHOW);
  } else {
    constexpr int kSteps = 8;
    constexpr int kStepMs = 22;
    const int full_w = panel.width;
    const int full_h = panel.height;
    for (int step = 1; step <= kSteps; ++step) {
      const float t = static_cast<float>(step) / static_cast<float>(kSteps);
      const float ease = 1.0f - (1.0f - t) * (1.0f - t);  // ease-out
      const float scale = 0.94f + 0.06f * ease;
      const int w = static_cast<int>(full_w * scale);
      const int h = static_cast<int>(full_h * scale);
      const int x = at.x + (full_w - w) / 2;
      const int y = at.y + (full_h - h) * 2 / 3;  // grow upward from the button
      SetWindowPos(panel.window, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
      SetLayeredWindowAttributes(panel.window, 0,
                                 static_cast<BYTE>(40 + 215 * static_cast<int>(ease)),
                                 LWA_ALPHA);
      if (step == 1) ShowWindow(panel.window, SW_SHOW);
      Sleep(kStepMs);
      MSG pump{};
      while (PeekMessageW(&pump, nullptr, 0, 0, PM_REMOVE)) {
        if (pump.message == WM_QUIT) { panel.running = false; break; }
        TranslateMessage(&pump);
        DispatchMessageW(&pump);
      }
      if (!panel.running) break;
    }
    SetWindowPos(panel.window, nullptr, at.x, at.y, full_w, full_h,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    SetLayeredWindowAttributes(panel.window, 0, 255, LWA_ALPHA);
  }
  SetForegroundWindow(panel.window);
  SetFocus(panel.window);
  SetCapture(panel.window);

  MSG message{};
  while (panel.running && GetMessageW(&message, nullptr, 0, 0) > 0) {
    if (!IsWindow(panel.window)) break;
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
  if (GetCapture() == panel.window) ReleaseCapture();
  DestroyWindow(panel.window);
  const int chosen = (panel.running || panel.active < 0)
                         ? 0
                         : panel.rows[static_cast<std::size_t>(panel.active)].id;
  Trace("exit");
  return chosen;
}
