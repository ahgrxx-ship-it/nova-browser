#include "native_shell.h"
#include "browser_data.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>
#include <array>
#include <utility>

namespace {
constexpr wchar_t kWindowClass[] = L"NortCefPrototype";
constexpr wchar_t kWindowTitle[] = L"NORT Browser";
constexpr int kTabRowHeight = 38;
constexpr int kToolbarHeight = kTabRowHeight + 44;
constexpr COLORREF kBackground = RGB(16, 17, 24);
constexpr COLORREF kSurface = RGB(30, 33, 48);
constexpr COLORREF kElevated = RGB(48, 52, 69);
constexpr COLORREF kText = RGB(245, 246, 250);
constexpr COLORREF kMuted = RGB(154, 158, 175);
constexpr COLORREF kBorder = RGB(54, 58, 76);
constexpr WORD kBootstrapIcon = 32512;

void PaintRect(HDC dc, const RECT& bounds, COLORREF color) {
  const auto brush = CreateSolidBrush(color);
  FillRect(dc, &bounds, brush);
  DeleteObject(brush);
}

void PaintRounded(HDC dc, const RECT& bounds, int roundness, COLORREF fill, COLORREF border) {
  const auto brush = CreateSolidBrush(fill);
  const auto pen = CreatePen(PS_SOLID, 1, border);
  const auto old_brush = SelectObject(dc, brush);
  const auto old_pen = SelectObject(dc, pen);
  RoundRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom, roundness, roundness);
  SelectObject(dc, old_pen);
  SelectObject(dc, old_brush);
  DeleteObject(pen);
  DeleteObject(brush);
}

HPEN IconPen(int width, COLORREF ink) {
  const LOGBRUSH brush{BS_SOLID, ink, 0};
  return ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND,
                      width, &brush, 0, nullptr);
}

void Line(HDC dc, int x, int y, int to_x, int to_y) {
  MoveToEx(dc, x, y, nullptr);
  LineTo(dc, to_x, to_y);
}
constexpr int kMaxAddressLength = 4096;
enum ControlId { kBack = 100, kForward, kReload, kAddress, kGo, kTabs, kNewTab,
                 kFavorite, kLibrary };
enum Shortcut { kOpen, kClose, kNext, kPrevious };
constexpr UINT kShortcutMessage = WM_APP + 1;
constexpr UINT kFinishTabCloseMessage = WM_APP + 2;
constexpr UINT kContinueWindowCloseMessage = WM_APP + 3;
constexpr UINT kAddressFocusMessage = WM_APP + 4;
thread_local NativeShell* active_shell = nullptr;
}  // namespace

bool NativeShell::Create(HINSTANCE instance) {
  INITCOMMONCONTROLSEX common_controls{sizeof(common_controls), ICC_TAB_CLASSES};
  if (!InitCommonControlsEx(&common_controls)) return false;
  const auto executable = GetModuleHandleW(nullptr);
  const auto icon = MAKEINTRESOURCEW(kBootstrapIcon);
  WNDCLASSEXW window_class{};
  window_class.cbSize = sizeof(window_class);
  window_class.hInstance = instance;
  window_class.hIcon = LoadIconW(executable, icon);
  window_class.hIconSm = static_cast<HICON>(LoadImageW(executable, icon, IMAGE_ICON,
      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
  window_class.lpszClassName = kWindowClass;
  window_class.lpfnWndProc = WindowProc;
  window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  window_class.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
  if (!RegisterClassExW(&window_class)) {
    return false;
  }
  window_ = CreateWindowExW(0, kWindowClass, kWindowTitle,
                            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                            CW_USEDEFAULT, CW_USEDEFAULT, 1000, 720,
                            nullptr, nullptr, instance, this);
  if (!window_) return false;
  active_shell = this;
  key_hook_ = SetWindowsHookExW(WH_GETMESSAGE, MessageHook, nullptr, GetCurrentThreadId());
  if (!key_hook_) {
    Destroy();
    return false;
  }
  return true;
}

bool NativeShell::CreateControls() {
  const auto add = [this](const wchar_t* style_class, const wchar_t* label,
                          DWORD style, ControlId id, DWORD extended = 0) {
    const auto control = CreateWindowExW(
        extended, style_class, label, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
        0, 0, 0, 0, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window_, GWLP_HINSTANCE)),
        nullptr);
    if (control) {
      SendMessageW(control, WM_SETFONT,
                   reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    }
    return control;
  };
  tabs_ = add(WC_TABCONTROLW, L"Tabs", TCS_FIXEDWIDTH | TCS_FOCUSONBUTTONDOWN | WS_CLIPCHILDREN, kTabs);
  new_tab_ = add(L"BUTTON", L"+", BS_OWNERDRAW, kNewTab);
  back_ = add(L"BUTTON", L"Back", BS_OWNERDRAW, kBack);
  forward_ = add(L"BUTTON", L"Forward", BS_OWNERDRAW, kForward);
  reload_ = add(L"BUTTON", L"Reload", BS_OWNERDRAW, kReload);
  address_ = add(L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL, kAddress);
  go_ = add(L"BUTTON", L"Go", BS_OWNERDRAW, kGo);
  favorite_ = add(L"BUTTON", L"Add favorite", BS_OWNERDRAW, kFavorite);
  library_ = add(L"BUTTON", L"Favorites and history", BS_OWNERDRAW, kLibrary);
  if (!tabs_ || !new_tab_ || !back_ || !forward_ || !reload_ || !address_ || !go_ ||
      !favorite_ || !library_) {
    return false;
  }
  SetWindowLongPtrW(address_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
  original_address_proc_ = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
      address_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(AddressProc)));
  SendMessageW(address_, EM_SETLIMITTEXT, kMaxAddressLength, 0);
  SendMessageW(address_, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(L"Enter an address"));
  for (const auto control : {tabs_, new_tab_, back_, forward_, reload_, go_, favorite_, library_}) {
    if (!SetWindowSubclass(control, SurfaceProc, 1, reinterpret_cast<DWORD_PTR>(this))) {
      return false;
    }
  }
  UpdateTheme();
  UpdateFont();
  SetHistory(false, false);
  Layout();
  return original_address_proc_ != nullptr;
}

RECT NativeShell::ContentBounds() const {
  RECT bounds{};
  GetClientRect(window_, &bounds);
  bounds.top = std::min<LONG>(Px(kToolbarHeight), bounds.bottom);
  return bounds;
}

int NativeShell::Px(int value) const {
  return MulDiv(value, static_cast<int>(dpi_), 96);
}

void NativeShell::UpdateTheme() {
  const HIGHCONTRASTW initial{sizeof(HIGHCONTRASTW), 0, nullptr};
  auto contrast = initial;
  high_contrast_ = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
                   (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
  const BOOL dark = !high_contrast_;
  DwmSetWindowAttribute(window_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
  const COLORREF caption = high_contrast_ ? DWMWA_COLOR_DEFAULT : kBackground;
  const COLORREF ink = high_contrast_ ? DWMWA_COLOR_DEFAULT : kText;
  DwmSetWindowAttribute(window_, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
  DwmSetWindowAttribute(window_, DWMWA_TEXT_COLOR, &ink, sizeof(ink));
  if (!field_brush_) field_brush_ = CreateSolidBrush(kSurface);
  RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void NativeShell::UpdateFont() {
  const auto previous = font_;
  font_ = CreateFontW(-Px(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
      CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
  const auto font = font_ ? reinterpret_cast<HGDIOBJ>(font_) : GetStockObject(DEFAULT_GUI_FONT);
  for (const auto control : {tabs_, new_tab_, back_, forward_, reload_, address_, go_,
                             favorite_, library_}) {
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
  }
  if (previous) DeleteObject(previous);
  SendMessageW(address_, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
               MAKELPARAM(Px(3), Px(3)));
}

void NativeShell::Layout() {
  const RECT bounds = ContentBounds();
  const int go_x = std::max(Px(161), static_cast<int>(bounds.right) - Px(116));
  const int available = std::max(1, static_cast<int>(bounds.right) - Px(60));
  const int count = std::max(1, TabCtrl_GetItemCount(tabs_));
  const int tab_width = std::clamp((available - Px(6)) / count, Px(92), Px(204));
  const int tabs_width = std::min(available, tab_width * count + Px(6));
  const int row = Px(kTabRowHeight);
  MoveWindow(tabs_, Px(10), Px(4), tabs_width, Px(33), TRUE);
  MoveWindow(new_tab_, tabs_width + Px(13), Px(5), Px(32), Px(30), TRUE);
  TabCtrl_SetItemSize(tabs_, tab_width, Px(29));
  MoveWindow(back_, Px(10), row + Px(4), Px(32), Px(34), TRUE);
  MoveWindow(forward_, Px(46), row + Px(4), Px(32), Px(34), TRUE);
  MoveWindow(reload_, Px(82), row + Px(4), Px(32), Px(34), TRUE);
  MoveWindow(address_, Px(131), row + Px(11), std::max(1, go_x - Px(139)), Px(21), TRUE);
  MoveWindow(go_, go_x, row + Px(4), Px(32), Px(34), TRUE);
  MoveWindow(favorite_, go_x + Px(36), row + Px(4), Px(32), Px(34), TRUE);
  MoveWindow(library_, go_x + Px(72), row + Px(4), Px(32), Px(34), TRUE);
  InvalidateRect(window_, nullptr, FALSE);
  browser_.Resize(bounds);
}

void NativeShell::SetFavorite(bool enabled, bool saved) {
  favorite_saved_ = saved;
  SetWindowTextW(favorite_, saved ? L"Remove favorite" : L"Add favorite");
  EnableWindow(favorite_, enabled);
  InvalidateRect(favorite_, nullptr, FALSE);
}

POINT NativeShell::LibraryAnchor() const {
  RECT bounds{};
  GetWindowRect(library_, &bounds);
  return {bounds.right, bounds.bottom};
}

void NativeShell::SetLoading(bool loading) {
  if (loading_ == loading) return;
  loading_ = loading;
  RECT bounds = ContentBounds();
  bounds.bottom = bounds.top;
  bounds.top = std::max<LONG>(0, bounds.top - Px(2));
  InvalidateRect(window_, &bounds, FALSE);
}

void NativeShell::DrawTabs(HWND window) {
  PAINTSTRUCT paint{};
  const auto dc = BeginPaint(window, &paint);
  RECT area{};
  GetClientRect(window, &area);
  PaintRect(dc, area, kBackground);
  SetBkMode(dc, TRANSPARENT);
  if (font_) SelectObject(dc, font_);
  const int selected = TabCtrl_GetCurSel(window);
  POINT cursor{};
  GetCursorPos(&cursor);
  ScreenToClient(window, &cursor);
  for (int index = 0; index < TabCtrl_GetItemCount(window); ++index) {
    RECT tab{};
    if (!TabCtrl_GetItemRect(window, index, &tab)) continue;
    InflateRect(&tab, -Px(2), 0);
    const bool active = index == selected;
    const bool hover = PtInRect(&tab, cursor) != FALSE;
    if (active || hover) PaintRounded(dc, tab, Px(12), active ? kElevated : kSurface, kBorder);
    wchar_t label[128]{};
    TCITEMW item{};
    item.mask = TCIF_TEXT;
    item.pszText = label;
    item.cchTextMax = ARRAYSIZE(label);
    SendMessageW(window, TCM_GETITEMW, index, reinterpret_cast<LPARAM>(&item));
    RECT text{tab.left + Px(12), tab.top, tab.right - Px(33), tab.bottom - Px(2)};
    SetTextColor(dc, active ? kText : kMuted);
    DrawTextW(dc, label, -1, &text, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    const int x = tab.right - Px(15);
    const int y = (tab.top + tab.bottom) / 2;
    const auto pen = IconPen(Px(1), hover && hover_close_ ? kText : kMuted);
    const auto old = SelectObject(dc, pen);
    Line(dc, x - Px(3), y - Px(3), x + Px(4), y + Px(4));
    Line(dc, x + Px(3), y - Px(3), x - Px(4), y + Px(4));
    SelectObject(dc, old);
    DeleteObject(pen);
    if (active && GetFocus() == tabs_) DrawFocusRect(dc, &text);
  }
  EndPaint(window, &paint);
}

void NativeShell::DrawButton(const DRAWITEMSTRUCT& item) {
  POINT cursor{};
  GetCursorPos(&cursor);
  ScreenToClient(item.hwndItem, &cursor);
  const bool hover = PtInRect(&item.rcItem, cursor) != FALSE;
  const bool disabled = (item.itemState & ODS_DISABLED) != 0;
  const auto dc = item.hDC;
  const bool active = (item.itemState & ODS_SELECTED) != 0;
  const COLORREF ink = high_contrast_ ? GetSysColor(disabled ? COLOR_GRAYTEXT :
      active ? COLOR_HIGHLIGHTTEXT : COLOR_BTNTEXT) :
      disabled ? kMuted : kText;
  if (high_contrast_) {
    PaintRect(dc, item.rcItem, GetSysColor(active ? COLOR_HIGHLIGHT : COLOR_BTNFACE));
  } else {
    PaintRect(dc, item.rcItem, kBackground);
    if ((hover || active) && !disabled) {
      PaintRounded(dc, item.rcItem, Px(12), active ? kElevated : kSurface, kBorder);
    }
  }
  const int x = (item.rcItem.left + item.rcItem.right) / 2;
  const int y = (item.rcItem.top + item.rcItem.bottom) / 2;
  const auto pen = IconPen(Px(2), ink);
  const auto previous = SelectObject(dc, pen);
  const int d = Px(5);
  if (item.CtlID == kNewTab) {
    Line(dc, x - d, y, x + d + 1, y);
    Line(dc, x, y - d, x, y + d + 1);
  } else if (item.CtlID == kFavorite) {
    const POINT star[] = {{x, y-Px(7)}, {x+Px(2), y-Px(2)}, {x+Px(7), y-Px(2)},
                          {x+Px(3), y+Px(1)}, {x+Px(4), y+Px(6)}, {x, y+Px(3)},
                          {x-Px(4), y+Px(6)}, {x-Px(3), y+Px(1)}, {x-Px(7), y-Px(2)},
                          {x-Px(2), y-Px(2)}};
    const HBRUSH filled = favorite_saved_ ? CreateSolidBrush(ink) : nullptr;
    const auto old_brush = SelectObject(dc, filled ? filled : GetStockObject(NULL_BRUSH));
    Polygon(dc, star, ARRAYSIZE(star));
    SelectObject(dc, old_brush);
    if (filled) DeleteObject(filled);
  } else if (item.CtlID == kLibrary) {
    for (int row = -1; row <= 1; ++row) {
      const int line_y = y + row * Px(4);
      Line(dc, x-d, line_y, x+d+1, line_y);
    }
  } else if (item.CtlID == kReload) {
    Arc(dc, x - d, y - d, x + d + 1, y + d + 1, x + d, y - d, x + d, y);
    Line(dc, x + d, y - d, x + d, y + 1);
    Line(dc, x + d, y, x, y);
  } else {
    const int direction = item.CtlID == kBack ? -1 : 1;
    Line(dc, x - direction * d, y, x + direction * d, y);
    Line(dc, x + direction * d, y, x, y - d);
    Line(dc, x + direction * d, y, x, y + d);
  }
  SelectObject(dc, previous);
  DeleteObject(pen);
  if ((item.itemState & ODS_FOCUS) != 0) DrawFocusRect(dc, &item.rcItem);
}

LRESULT CALLBACK NativeShell::SurfaceProc(HWND window, UINT message, WPARAM wparam,
    LPARAM lparam, UINT_PTR, DWORD_PTR data) {
  auto* shell = reinterpret_cast<NativeShell*>(data);
  if (window == shell->tabs_ && !shell->high_contrast_) {
    if (message == WM_PAINT) {
      shell->DrawTabs(window);
      return 0;
    }
    if (message == WM_ERASEBKGND) return 1;
    if (message == WM_LBUTTONDOWN || message == WM_LBUTTONUP || message == WM_MOUSEMOVE) {
      TCHITTESTINFO hit{{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)}, 0};
      const int index = TabCtrl_HitTest(window, &hit);
      RECT tab{};
      const bool on_close = index >= 0 && TabCtrl_GetItemRect(window, index, &tab) &&
          hit.pt.x >= tab.right - shell->Px(28);
      if (message == WM_LBUTTONDOWN && on_close) {
        shell->pressed_close_ = index;
        return 0;
      }
      if (message == WM_LBUTTONUP && shell->pressed_close_ >= 0) {
        const int pressed = std::exchange(shell->pressed_close_, -1);
        if (on_close && index == pressed) shell->browser_.CloseTab(static_cast<std::size_t>(index));
        return 0;
      }
      if (message == WM_MOUSEMOVE) {
        if (index != shell->hover_tab_ || on_close != shell->hover_close_) {
          shell->hover_tab_ = index;
          shell->hover_close_ = on_close;
          InvalidateRect(window, nullptr, FALSE);
        }
      }
    }
    if (message == WM_MOUSELEAVE) {
      shell->pressed_close_ = shell->hover_tab_ = -1;
      shell->hover_close_ = false;
    }
  }
  if (message == WM_MOUSEMOVE) {
    TRACKMOUSEEVENT track{sizeof(track), TME_QUERY, window, 0};
    if (!TrackMouseEvent(&track) || !(track.dwFlags & TME_LEAVE)) {
      track = {sizeof(track), TME_LEAVE, window, 0};
      TrackMouseEvent(&track);
      if (window != shell->tabs_) InvalidateRect(window, nullptr, FALSE);
    }
  } else if (message == WM_MOUSELEAVE || message == WM_SETFOCUS || message == WM_KILLFOCUS) {
    InvalidateRect(window, nullptr, FALSE);
  }
  return DefSubclassProc(window, message, wparam, lparam);
}

void NativeShell::SetTabs(const std::vector<std::wstring>& titles) {
  pressed_close_ = -1;
  TabCtrl_DeleteAllItems(tabs_);
  for (int index = 0; index < static_cast<int>(titles.size()); ++index) {
    TCITEMW item{};
    item.mask = TCIF_TEXT;
    wchar_t empty[] = L"";
    item.pszText = empty;
    SendMessageW(tabs_, TCM_INSERTITEMW, index, reinterpret_cast<LPARAM>(&item));
    SetTabTitle(index, titles[index]);
  }
  Layout();
}

void NativeShell::SetTabTitle(int index, const std::wstring& title) {
  auto label = title.substr(0, 30);
  if (title.size() > label.size()) {
    if (!label.empty() && label.back() >= 0xd800 && label.back() <= 0xdbff) {
      label.pop_back();
    }
    label += L"\u2026";
  }
  TCITEMW item{};
  item.mask = TCIF_TEXT;
  item.pszText = label.data();
  SendMessageW(tabs_, TCM_SETITEMW, index, reinterpret_cast<LPARAM>(&item));
}

void NativeShell::SetSelectedTab(int index) {
  TabCtrl_SetCurSel(tabs_, index);
  InvalidateRect(tabs_, nullptr, FALSE);
}

void NativeShell::FocusAddress() {
  SetFocus(address_);
  SendMessageW(address_, EM_SETSEL, 0, -1);
}

void NativeShell::SetAddress(const std::wstring& address) {
  SetWindowTextW(address_, address.c_str());
}

void NativeShell::SetHistory(bool can_go_back, bool can_go_forward) {
  EnableWindow(back_, can_go_back);
  EnableWindow(forward_, can_go_forward);
}

void NativeShell::SetStatus(const std::wstring& status) {
  const auto title = status.empty() ? std::wstring(kWindowTitle)
                                    : std::wstring(kWindowTitle) + L" | " + status;
  SetWindowTextW(window_, title.c_str());
}

void NativeShell::SubmitAddress() {
  std::array<wchar_t, kMaxAddressLength + 1> buffer{};
  const auto length = GetWindowTextW(address_, buffer.data(), static_cast<int>(buffer.size()));
  browser_.Navigate(std::wstring(buffer.data(), length));
}

void NativeShell::PostTabClose(int browser_id) {
  PostMessageW(window_, kFinishTabCloseMessage, browser_id, 0);
}

void NativeShell::PostWindowCloseContinuation() {
  PostMessageW(window_, kContinueWindowCloseMessage, 0, 0);
}

void NativeShell::PostAddressFocus() {
  PostMessageW(window_, kAddressFocusMessage, 0, 0);
}

bool NativeShell::PostShortcut(int key, bool control, bool shift, bool alt, bool repeat) {
  if (!control || alt) return false;
  int shortcut;
  if (key == 'T' && !shift) shortcut = kOpen;
  else if (key == 'W' && !shift) shortcut = kClose;
  else if (key == VK_TAB) shortcut = shift ? kPrevious : kNext;
  else return false;
  if (!repeat || shortcut == kNext || shortcut == kPrevious) {
    PostMessageW(window_, kShortcutMessage, shortcut, 0);
  }
  return true;
}

LRESULT CALLBACK NativeShell::MessageHook(int code, WPARAM wparam, LPARAM lparam) {
  if (code == HC_ACTION && wparam == PM_REMOVE && active_shell) {
    auto* message = reinterpret_cast<MSG*>(lparam);
    const auto window = active_shell->Window();
    if (message->message == WM_KEYDOWN &&
        (message->hwnd == window || IsChild(window, message->hwnd)) &&
        active_shell->PostShortcut(static_cast<int>(message->wParam),
            GetKeyState(VK_CONTROL) < 0, GetKeyState(VK_SHIFT) < 0,
            GetKeyState(VK_MENU) < 0, (message->lParam & (1LL << 30)) != 0)) {
      message->message = WM_NULL;
    }
  }
  return CallNextHookEx(nullptr, code, wparam, lparam);
}

void NativeShell::Destroy() {
  if (window_) {
    DestroyWindow(window_);
  }
}

LRESULT CALLBACK NativeShell::AddressProc(HWND window, UINT message, WPARAM wparam,
                                          LPARAM lparam) {
  auto* shell = reinterpret_cast<NativeShell*>(GetWindowLongPtrW(window, GWLP_USERDATA));
  if (message == WM_CHAR && wparam == VK_RETURN) {
    shell->SubmitAddress();
    return 0;
  }
  return CallWindowProcW(shell->original_address_proc_, window, message, wparam, lparam);
}

LRESULT CALLBACK NativeShell::WindowProc(HWND window, UINT message, WPARAM wparam,
                                         LPARAM lparam) {
  if (message == WM_NCCREATE) {
    const auto* creation = reinterpret_cast<CREATESTRUCTW*>(lparam);
    auto* shell = static_cast<NativeShell*>(creation->lpCreateParams);
    shell->window_ = window;
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(shell));
  }
  auto* shell = reinterpret_cast<NativeShell*>(GetWindowLongPtrW(window, GWLP_USERDATA));
  return shell ? shell->HandleMessage(message, wparam, lparam)
               : DefWindowProcW(window, message, wparam, lparam);
}

LRESULT NativeShell::HandleMessage(UINT message, WPARAM wparam, LPARAM lparam) {
  switch (message) {
    case WM_CREATE:
      dpi_ = GetDpiForWindow(window_);
      if (!dpi_) dpi_ = 96;
      return CreateControls() ? 0 : -1;
    case WM_DPICHANGED: {
      dpi_ = HIWORD(wparam);
      const auto* frame = reinterpret_cast<const RECT*>(lparam);
      UpdateFont();
      SetWindowPos(window_, nullptr, frame->left, frame->top, frame->right - frame->left,
                   frame->bottom - frame->top, SWP_NOZORDER | SWP_NOACTIVATE);
      Layout();
      return 0;
    }
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
      UpdateTheme();
      break;
    case WM_ERASEBKGND:
      if (!high_contrast_) return 1;
      break;
    case WM_PAINT: {
      PAINTSTRUCT paint{};
      const auto dc = BeginPaint(window_, &paint);
      RECT toolbar = ContentBounds();
      toolbar.bottom = toolbar.top;
      toolbar.top = 0;
      PaintRect(dc, toolbar, high_contrast_ ? GetSysColor(COLOR_BTNFACE) : kBackground);
      if (!high_contrast_) {
        const RECT field{Px(121), Px(kTabRowHeight + 4), toolbar.right - Px(121),
                         Px(kToolbarHeight - 6)};
        PaintRounded(dc, field, Px(16), kSurface, kBorder);
        const RECT line{0, toolbar.bottom - Px(2), toolbar.right, toolbar.bottom};
        PaintRect(dc, line, loading_ ? kMuted : kBorder);
      }
      EndPaint(window_, &paint);
      return 0;
    }
    case WM_CTLCOLOREDIT:
      if (!high_contrast_ && field_brush_ && reinterpret_cast<HWND>(lparam) == address_) {
        const auto dc = reinterpret_cast<HDC>(wparam);
        SetTextColor(dc, kText);
        SetBkColor(dc, kSurface);
        return reinterpret_cast<LRESULT>(field_brush_);
      }
      break;
    case WM_DRAWITEM:
      if (const auto* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lparam);
          item && item->CtlType == ODT_BUTTON) {
        DrawButton(*item);
        return TRUE;
      }
      break;
    case WM_SIZE:
      if (address_) Layout();
      return 0;
    case WM_GETMINMAXINFO:
      reinterpret_cast<MINMAXINFO*>(lparam)->ptMinTrackSize = {Px(360), Px(265)};
      return 0;
    case WM_COMMAND:
      if (HIWORD(wparam) == BN_CLICKED && lparam != 0) {
        switch (LOWORD(wparam)) {
          case kBack: browser_.Back(); return 0;
          case kForward: browser_.Forward(); return 0;
          case kReload: browser_.Reload(); return 0;
          case kGo: SubmitAddress(); return 0;
          case kNewTab: browser_.NewTab(); return 0;
          case kFavorite: browser_.ToggleFavorite(); return 0;
          case kLibrary: browser_.OpenLibrary(); return 0;
        }
      }
      break;
    case WM_NOTIFY:
      if (const auto* notification = reinterpret_cast<const NMHDR*>(lparam);
          notification && notification->hwndFrom == tabs_ && notification->code == TCN_SELCHANGE) {
        const int index = TabCtrl_GetCurSel(tabs_);
        if (index >= 0) browser_.SelectTab(static_cast<std::size_t>(index));
        return 0;
      }
      break;
    case kShortcutMessage:
      switch (wparam) {
        case kOpen: browser_.NewTab(); return 0;
        case kClose: browser_.CloseActiveTab(); return 0;
        case kNext: browser_.CycleTab(false); return 0;
        case kPrevious: browser_.CycleTab(true); return 0;
      }
      return 0;
    case kFinishTabCloseMessage:
      browser_.FinishTabClose(static_cast<int>(wparam));
      return 0;
    case kContinueWindowCloseMessage:
      browser_.ContinueWindowClose();
      return 0;
    case kAddressFocusMessage:
      if (GetForegroundWindow() == window_) FocusAddress();
      return 0;
    case BrowserData::kReplyMessage:
      browser_.StorageReply();
      return 0;
    case WM_CLOSE:
      browser_.CloseWindow();
      return 0;
    case WM_NCDESTROY: {
      const auto window = window_;
      if (key_hook_) UnhookWindowsHookEx(key_hook_);
      key_hook_ = nullptr;
      if (active_shell == this) active_shell = nullptr;
      SetWindowLongPtrW(window, GWLP_USERDATA, 0);
      window_ = nullptr;
      if (font_) DeleteObject(font_);
      if (field_brush_) DeleteObject(field_brush_);
      return DefWindowProcW(window, message, wparam, lparam);
    }
  }
  return DefWindowProcW(window_, message, wparam, lparam);
}
