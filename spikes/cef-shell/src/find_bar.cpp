#include "find_bar.h"

#include <commctrl.h>

#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <utility>

namespace {
constexpr wchar_t kFindClass[] = L"NortFindBar";
constexpr wchar_t kSearchClass[] = L"NortTabSearch";
constexpr int kFindWidth = 440;
constexpr int kFindHeight = 44;
constexpr int kSearchWidth = 460;
constexpr int kSearchHeight = 420;
constexpr int kFindPrevious = 1;
constexpr int kFindNext = 2;
constexpr int kFindClose = 3;
constexpr int kSearchEditId = 10;
constexpr int kSearchListId = 11;

bool Register(const wchar_t* name, WNDPROC proc) {
  WNDCLASSEXW cls{};
  cls.cbSize = sizeof(cls);
  cls.style = CS_DROPSHADOW;
  cls.lpfnWndProc = proc;
  cls.hInstance = GetModuleHandleW(nullptr);
  cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  cls.lpszClassName = name;
  return RegisterClassExW(&cls) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

void Place(HWND window, HWND owner, int width, int height) {
  RECT frame{};
  GetWindowRect(owner, &frame);
  int x = frame.left + (frame.right - frame.left - width) / 2;
  int y = frame.top + 120;
  MONITORINFO monitor{sizeof(monitor)};
  GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor);
  const auto& work = monitor.rcWork;
  if (x + width > work.right) x = work.right - width - 8;
  if (x < work.left) x = work.left + 8;
  if (y + height > work.bottom) y = work.bottom - height - 8;
  if (y < work.top) y = work.top + 8;
  SetWindowPos(window, HWND_TOP, x, y, width, height, SWP_NOACTIVATE);
}
}  // namespace

FindBar::~FindBar() {
  if (window_ && IsWindow(window_)) DestroyWindow(window_);
  if (font_) DeleteObject(font_);
}

int FindBar::Px(int value) const {
  return MulDiv(value, static_cast<int>(dpi_), 96);
}

bool FindBar::Visible() const {
  return window_ && IsWindowVisible(window_);
}

bool FindBar::CreateControls() {
  const int width = kFindWidth;
  const int field_width = width - 3 * 32 - 76;
  edit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
      WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
      Px(8), Px(8), Px(field_width), Px(26), window_, nullptr,
      GetModuleHandleW(nullptr), nullptr);
  status_ = CreateWindowExW(0, L"STATIC", L"",
      WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_CENTERIMAGE,
      Px(width - 3 * 32 - 64), Px(8), Px(56), Px(26), window_, nullptr,
      GetModuleHandleW(nullptr), nullptr);
  previous_ = CreateWindowExW(0, L"BUTTON", L"<", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      Px(width - 3 * 32 - 4), Px(8), Px(28), Px(26), window_,
      reinterpret_cast<HMENU>(static_cast<INT_PTR>(kFindPrevious)),
      GetModuleHandleW(nullptr), nullptr);
  next_ = CreateWindowExW(0, L"BUTTON", L">", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      Px(width - 2 * 32), Px(8), Px(28), Px(26), window_,
      reinterpret_cast<HMENU>(static_cast<INT_PTR>(kFindNext)),
      GetModuleHandleW(nullptr), nullptr);
  close_ = CreateWindowExW(0, L"BUTTON", L"X", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      Px(width - 32), Px(8), Px(28), Px(26), window_,
      reinterpret_cast<HMENU>(static_cast<INT_PTR>(kFindClose)),
      GetModuleHandleW(nullptr), nullptr);
  if (!edit_ || !status_ || !previous_ || !next_ || !close_) return false;
  font_ = CreateFontW(-Px(15), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
      L"Segoe UI");
  for (HWND control : {edit_, status_, previous_, next_, close_})
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
  SetWindowSubclass(edit_, &FindBar::EditProc, 1, reinterpret_cast<DWORD_PTR>(this));
  return true;
}

void FindBar::Show(HWND owner, Search search) {
  if (search) search_ = std::move(search);
  if (!owner || !search_) return;
  owner_ = owner;
  previous_focus_ = GetFocus();
  if (!window_ || !IsWindow(window_)) {
    if (!Register(kFindClass, &FindBar::Proc)) return;
    dpi_ = GetDpiForWindow(owner);
    if (!dpi_) dpi_ = 96;
    window_ = CreateWindowExW(WS_EX_TOOLWINDOW, kFindClass, L"Find",
        WS_POPUP | WS_BORDER, 0, 0, Px(kFindWidth), Px(kFindHeight), owner,
        nullptr, GetModuleHandleW(nullptr), this);
    if (!window_) return;
  }
  Position();
  ShowWindow(window_, SW_SHOW);
  SetForegroundWindow(window_);
  SetFocus(edit_);
  SendMessageW(edit_, EM_SETSEL, 0, -1);
}

void FindBar::Position() {
  Place(window_, owner_, Px(kFindWidth), Px(kFindHeight));
}

void FindBar::Hide() {
  if (!window_ || !IsWindow(window_)) return;
  ShowWindow(window_, SW_HIDE);
  if (previous_focus_ && IsWindow(previous_focus_)) SetFocus(previous_focus_);
}

void FindBar::Submit(bool forward) {
  if (!edit_ || !search_) return;
  wchar_t text[512]{};
  const int length = GetWindowTextW(edit_, text, static_cast<int>(std::size(text)));
  if (length <= 0) return;
  last_.assign(text, static_cast<std::size_t>(length));
  SetResult(0, 0);
  search_(last_, forward, false, true);
}

void FindBar::SetResult(int active, int count) {
  if (!status_ || !IsWindow(status_)) return;
  if (count <= 0) {
    SetWindowTextW(status_, L"");
    return;
  }
  const std::wstring label = std::to_wstring(active) + L"/" + std::to_wstring(count);
  SetWindowTextW(status_, label.c_str());
}

bool FindBar::FindNext(bool forward) {
  if (Visible()) {
    Submit(forward);
    return true;
  }
  if (last_.empty() || !search_) return false;
  SetResult(0, 0);
  search_(last_, forward, false, true);
  return true;
}

LRESULT CALLBACK FindBar::Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  FindBar* bar = reinterpret_cast<FindBar*>(GetWindowLongPtrW(window, GWLP_USERDATA));
  if (message == WM_NCCREATE) {
    const auto* creation = reinterpret_cast<CREATESTRUCTW*>(lparam);
    bar = static_cast<FindBar*>(creation->lpCreateParams);
    bar->window_ = window;
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(bar));
    return TRUE;
  }
  if (!bar) return DefWindowProcW(window, message, wparam, lparam);
  switch (message) {
    case WM_CREATE:
      return bar->CreateControls() ? 0 : -1;
    case WM_COMMAND:
      switch (LOWORD(wparam)) {
        case kFindPrevious: bar->Submit(false); return 0;
        case kFindNext: bar->Submit(true); return 0;
        case kFindClose: bar->Hide(); return 0;
        default: return 0;
      }
    case WM_ACTIVATE:
      if (LOWORD(wparam) == WA_INACTIVE) bar->Hide();
      return 0;
    case WM_CLOSE:
      bar->Hide();
      return 0;
  }
  return DefWindowProcW(window, message, wparam, lparam);
}

LRESULT CALLBACK FindBar::EditProc(HWND window, UINT message, WPARAM wparam,
                                   LPARAM lparam, UINT_PTR, DWORD_PTR data) {
  auto* bar = reinterpret_cast<FindBar*>(data);
  if (bar && message == WM_KEYDOWN) {
    const bool forward = GetKeyState(VK_SHIFT) >= 0;
    if (wparam == VK_RETURN) { bar->Submit(forward); return 0; }
    if (wparam == VK_F3) { bar->Submit(forward); return 0; }
    if (wparam == VK_ESCAPE) { bar->Hide(); return 0; }
  }
  return DefSubclassProc(window, message, wparam, lparam);
}

TabSearch::~TabSearch() {
  if (window_ && IsWindow(window_)) DestroyWindow(window_);
  if (font_) DeleteObject(font_);
}

int TabSearch::Px(int value) const {
  return MulDiv(value, static_cast<int>(dpi_), 96);
}

bool TabSearch::Visible() const {
  return window_ && IsWindowVisible(window_);
}

bool TabSearch::CreateControls() {
  const int width = kSearchWidth;
  edit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
      WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
      Px(10), Px(10), Px(width - 20), Px(26), window_,
      reinterpret_cast<HMENU>(static_cast<INT_PTR>(kSearchEditId)),
      GetModuleHandleW(nullptr), nullptr);
  list_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", nullptr,
      WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
      Px(10), Px(44), Px(width - 20), Px(kSearchHeight - 54), window_,
      reinterpret_cast<HMENU>(static_cast<INT_PTR>(kSearchListId)),
      GetModuleHandleW(nullptr), nullptr);
  if (!edit_ || !list_) return false;
  font_ = CreateFontW(-Px(15), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
      L"Segoe UI");
  SendMessageW(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
  SendMessageW(list_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
  SetWindowSubclass(edit_, &TabSearch::EditProc, 1, reinterpret_cast<DWORD_PTR>(this));
  return true;
}

void TabSearch::Show(HWND owner, Load load, Choose choose) {
  if (load) load_ = std::move(load);
  if (choose) choose_ = std::move(choose);
  if (!owner || !load_) return;
  owner_ = owner;
  previous_focus_ = GetFocus();
  if (!window_ || !IsWindow(window_)) {
    if (!Register(kSearchClass, &TabSearch::Proc)) return;
    dpi_ = GetDpiForWindow(owner);
    if (!dpi_) dpi_ = 96;
    window_ = CreateWindowExW(WS_EX_TOOLWINDOW, kSearchClass, L"Tabs",
        WS_POPUP | WS_BORDER, 0, 0, Px(kSearchWidth), Px(kSearchHeight), owner,
        nullptr, GetModuleHandleW(nullptr), this);
    if (!window_) return;
  }
  SetWindowTextW(edit_, L"");
  Refresh();
  Position();
  ShowWindow(window_, SW_SHOW);
  SetForegroundWindow(window_);
  SetFocus(edit_);
}

void TabSearch::Position() {
  Place(window_, owner_, Px(kSearchWidth), Px(kSearchHeight));
}

void TabSearch::Hide() {
  if (!window_ || !IsWindow(window_)) return;
  ShowWindow(window_, SW_HIDE);
  if (previous_focus_ && IsWindow(previous_focus_)) SetFocus(previous_focus_);
}

void TabSearch::Reload() {
  if (!window_ || !edit_) return;
  Refresh();
}

void TabSearch::Refresh() {
  if (!list_ || !load_) return;
  wchar_t query[256]{};
  GetWindowTextW(edit_, query, static_cast<int>(std::size(query)));
  rows_ = load_(query);
  SendMessageW(list_, LB_RESETCONTENT, 0, 0);
  for (const auto& row : rows_) {
    const auto label = row.title + L"    " + row.url;
    SendMessageW(list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
  }
  if (!rows_.empty()) SendMessageW(list_, LB_SETCURSEL, 0, 0);
}

void TabSearch::ChooseSelected() {
  const auto selected = static_cast<int>(SendMessageW(list_, LB_GETCURSEL, 0, 0));
  if (selected < 0 || static_cast<std::size_t>(selected) >= rows_.size()) return;
  const int id = rows_[static_cast<std::size_t>(selected)].id;
  Hide();
  if (choose_) choose_(id);
}

void TabSearch::MoveSelection(int direction) {
  if (rows_.empty()) return;
  const int count = static_cast<int>(rows_.size());
  int selected = static_cast<int>(SendMessageW(list_, LB_GETCURSEL, 0, 0));
  if (selected < 0) selected = 0;
  selected = (selected + direction + count) % count;
  SendMessageW(list_, LB_SETCURSEL, static_cast<WPARAM>(selected), 0);
}

LRESULT CALLBACK TabSearch::Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  TabSearch* search = reinterpret_cast<TabSearch*>(GetWindowLongPtrW(window, GWLP_USERDATA));
  if (message == WM_NCCREATE) {
    const auto* creation = reinterpret_cast<CREATESTRUCTW*>(lparam);
    search = static_cast<TabSearch*>(creation->lpCreateParams);
    search->window_ = window;
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(search));
    return TRUE;
  }
  if (!search) return DefWindowProcW(window, message, wparam, lparam);
  switch (message) {
    case WM_CREATE:
      return search->CreateControls() ? 0 : -1;
    case WM_COMMAND:
      if (LOWORD(wparam) == kSearchEditId && HIWORD(wparam) == EN_CHANGE) {
        search->Refresh();
        return 0;
      }
      if (LOWORD(wparam) == kSearchListId && HIWORD(wparam) == LBN_DBLCLK) {
        search->ChooseSelected();
        return 0;
      }
      return 0;
    case WM_ACTIVATE:
      if (LOWORD(wparam) == WA_INACTIVE) search->Hide();
      return 0;
    case WM_CLOSE:
      search->Hide();
      return 0;
  }
  return DefWindowProcW(window, message, wparam, lparam);
}

LRESULT CALLBACK TabSearch::EditProc(HWND window, UINT message, WPARAM wparam,
                                     LPARAM lparam, UINT_PTR, DWORD_PTR data) {
  auto* search = reinterpret_cast<TabSearch*>(data);
  if (search && message == WM_KEYDOWN) {
    if (wparam == VK_DOWN) { search->MoveSelection(1); return 0; }
    if (wparam == VK_UP) { search->MoveSelection(-1); return 0; }
    if (wparam == VK_RETURN) { search->ChooseSelected(); return 0; }
    if (wparam == VK_ESCAPE) { search->Hide(); return 0; }
  }
  return DefSubclassProc(window, message, wparam, lparam);
}
