#include "native_shell.h"

#include <algorithm>
#include <array>

namespace {
constexpr wchar_t kWindowClass[] = L"NortCefPrototype";
constexpr wchar_t kWindowTitle[] = L"NORT Browser - CEF prototype";
constexpr int kToolbarHeight = 40;
constexpr int kMaxAddressLength = 4096;
enum ControlId { kBack = 100, kForward, kReload, kAddress, kGo };
}  // namespace

bool NativeShell::Create(HINSTANCE instance) {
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
  return window_ != nullptr;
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
  back_ = add(L"BUTTON", L"Back", BS_PUSHBUTTON, kBack);
  forward_ = add(L"BUTTON", L"Forward", BS_PUSHBUTTON, kForward);
  reload_ = add(L"BUTTON", L"Reload", BS_PUSHBUTTON, kReload);
  address_ = add(L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL, kAddress, WS_EX_CLIENTEDGE);
  go_ = add(L"BUTTON", L"Go", BS_PUSHBUTTON, kGo);
  if (!back_ || !forward_ || !reload_ || !address_ || !go_) {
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
  MoveWindow(back_, 8, 8, 56, 24, TRUE);
  MoveWindow(forward_, 68, 8, 68, 24, TRUE);
  MoveWindow(reload_, 140, 8, 62, 24, TRUE);
  MoveWindow(address_, 208, 8, go_x - 214, 24, TRUE);
  MoveWindow(go_, go_x, 8, 48, 24, TRUE);
  browser_.Resize(bounds);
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
        }
      }
      break;
    case WM_CLOSE:
      if (!browser_.CanClose()) return 0;
      break;
    case WM_NCDESTROY: {
      const auto window = window_;
      SetWindowLongPtrW(window, GWLP_USERDATA, 0);
      window_ = nullptr;
      return DefWindowProcW(window, message, wparam, lparam);
    }
  }
  return DefWindowProcW(window_, message, wparam, lparam);
}
