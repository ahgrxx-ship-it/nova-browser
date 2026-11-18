#include "native_shell.h"

#include <commctrl.h>

#include <algorithm>
#include <array>

namespace {
constexpr wchar_t kWindowClass[] = L"NortCefPrototype";
constexpr wchar_t kWindowTitle[] = L"NORT Browser";
constexpr int kTabRowHeight = 32;
constexpr int kToolbarHeight = kTabRowHeight + 40;
constexpr int kMaxAddressLength = 4096;
enum ControlId { kBack = 100, kForward, kReload, kAddress, kGo, kTabs, kNewTab };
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
  WNDCLASSW window_class{};
  window_class.hInstance = instance;
  window_class.lpszClassName = kWindowClass;
  window_class.lpfnWndProc = WindowProc;
  window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  window_class.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
  if (!RegisterClassW(&window_class)) {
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
  tabs_ = add(WC_TABCONTROLW, L"Tabs", TCS_FIXEDWIDTH | TCS_FOCUSONBUTTONDOWN, kTabs);
  new_tab_ = add(L"BUTTON", L"+", BS_PUSHBUTTON, kNewTab);
  back_ = add(L"BUTTON", L"Back", BS_PUSHBUTTON, kBack);
  forward_ = add(L"BUTTON", L"Forward", BS_PUSHBUTTON, kForward);
  reload_ = add(L"BUTTON", L"Reload", BS_PUSHBUTTON, kReload);
  address_ = add(L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL, kAddress, WS_EX_CLIENTEDGE);
  go_ = add(L"BUTTON", L"Go", BS_PUSHBUTTON, kGo);
  if (!tabs_ || !new_tab_ || !back_ || !forward_ || !reload_ || !address_ || !go_) {
    return false;
  }
  SetWindowLongPtrW(address_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
  original_address_proc_ = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
      address_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(AddressProc)));
  SendMessageW(address_, EM_SETLIMITTEXT, kMaxAddressLength, 0);
  SetHistory(false, false);
  Layout();
  return original_address_proc_ != nullptr;
}

RECT NativeShell::ContentBounds() const {
  RECT bounds{};
  GetClientRect(window_, &bounds);
  bounds.top = std::min<LONG>(kToolbarHeight, bounds.bottom);
  return bounds;
}

void NativeShell::Layout() {
  const RECT bounds = ContentBounds();
  const int go_x = std::max<int>(232, bounds.right - 56);
  const int tabs_width = std::max<int>(1, bounds.right - 52);
  MoveWindow(tabs_, 8, 4, tabs_width, kTabRowHeight - 4, TRUE);
  MoveWindow(new_tab_, tabs_width + 14, 4, 30, 24, TRUE);
  const int count = std::max(1, TabCtrl_GetItemCount(tabs_));
  TabCtrl_SetItemSize(tabs_, std::clamp(tabs_width / count, 80, 180), 24);
  MoveWindow(back_, 8, kTabRowHeight + 8, 56, 24, TRUE);
  MoveWindow(forward_, 68, kTabRowHeight + 8, 68, 24, TRUE);
  MoveWindow(reload_, 140, kTabRowHeight + 8, 62, 24, TRUE);
  MoveWindow(address_, 208, kTabRowHeight + 8, go_x - 214, 24, TRUE);
  MoveWindow(go_, go_x, kTabRowHeight + 8, 48, 24, TRUE);
  browser_.Resize(bounds);
}

void NativeShell::SetTabs(const std::vector<std::wstring>& titles) {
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

void NativeShell::SetSelectedTab(int index) { TabCtrl_SetCurSel(tabs_, index); }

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
      return CreateControls() ? 0 : -1;
    case WM_SIZE:
      if (address_) Layout();
      return 0;
    case WM_GETMINMAXINFO:
      reinterpret_cast<MINMAXINFO*>(lparam)->ptMinTrackSize = {360, 240};
      return 0;
    case WM_COMMAND:
      if (HIWORD(wparam) == BN_CLICKED && lparam != 0) {
        switch (LOWORD(wparam)) {
          case kBack: browser_.Back(); return 0;
          case kForward: browser_.Forward(); return 0;
          case kReload: browser_.Reload(); return 0;
          case kGo: SubmitAddress(); return 0;
          case kNewTab: browser_.NewTab(); return 0;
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
      return DefWindowProcW(window, message, wparam, lparam);
    }
  }
  return DefWindowProcW(window_, message, wparam, lparam);
}
