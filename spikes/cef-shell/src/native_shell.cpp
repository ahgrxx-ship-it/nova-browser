#include "native_shell.h"
#include "tab_strip_plan.h"
#include "page_commands.h"
#include "vector_icons.h"
#include "browser_data.h"
#include "slate_tokens.h"
#include "profiles.h"
#include "liquid_material.h"
#include "liquid_paint.h"
#include "liquid_tokens.h"
#include "liquid_precision.h"
#include "monochrome_motion.h"
#include "monochrome_control.h"
#include "monochrome_tab.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>
#include <array>
#include <utility>

namespace {
// M0071 GENESIS: independent top-level windows share one class so every
// window routes its messages to its own NativeShell instance.
constexpr wchar_t kShellWindowClass[] = L"NortShellWindow";
constexpr wchar_t kWindowTitle[] = L"NORT Browser";
constexpr wchar_t kVeilClass[] = L"NortLiquidVeil";
constexpr int kVeilHeight = 44;
using namespace nort::slate;
using nort::liquid::Metrics;
using nort::liquid::precision::Control;
using nort::liquid::precision::Grid;
using nort::liquid::precision::Icon;
using nort::liquid::precision::CenterY;
constexpr int kTabRowHeight = Metrics::kTabRow;      // 40 (was 38)
constexpr int kToolbarHeight = Metrics::kToolbar;    // 84 (was 80)
constexpr WORD kBootstrapIcon = 32512;

void PaintRect(HDC dc, const RECT& bounds, COLORREF color) {
  const auto previous = SetDCBrushColor(dc, color);
  FillRect(dc, &bounds, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
  SetDCBrushColor(dc, previous);
}

void PaintRounded(HDC dc, const RECT& bounds, int roundness, COLORREF fill, COLORREF border) {
  const auto brush = GetStockObject(DC_BRUSH);
  const auto pen = GetStockObject(DC_PEN);
  const auto old_fill = SetDCBrushColor(dc, fill);
  const auto old_border = SetDCPenColor(dc, border);
  const auto old_brush = SelectObject(dc, brush);
  const auto old_pen = SelectObject(dc, pen);
  RoundRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom, roundness, roundness);
  SelectObject(dc, old_pen);
  SelectObject(dc, old_brush);
  SetDCPenColor(dc, old_border);
  SetDCBrushColor(dc, old_fill);
}

// The floating chrome layer. It is painted over the canvas so it can fade to
// nothing at the bottom edge: the content below then reads as if it continues
// behind the glass, without claiming per-pixel desktop transparency that the
// Win32/CEF surface cannot provide.
D2D1_COLOR_F ChromeColorAt(float y, UINT dpi) {
  const float height =
      std::max(1.0f, static_cast<float>(MulDiv(kToolbarHeight, static_cast<int>(dpi), 96)));
  const float t = std::clamp(y / height, 0.0f, 1.0f);
  const float eased = t * t * (3.0f - 2.0f * t);
  return nort::liquid::Mix(
      nort::liquid::Mix(nort::liquid::kGraphite, nort::liquid::kCarbon, 0.10f),
      nort::liquid::kObsidian, eased * 0.96f);
}

// Paints the slice of the chrome gradient that a child control covers, using
// the control's absolute position so owner-drawn buttons blend seamlessly into
// the floating layer instead of showing flat rectangles.
void PaintChromeSlice(HDC dc, const RECT& local, float absolute_top,
                      float absolute_bottom, UINT dpi) {
  nort::liquid::SurfaceStyle style;
  style.top = ChromeColorAt(absolute_top, dpi);
  style.bottom = ChromeColorAt(absolute_bottom, dpi);
  style.border = {0.0f, 0.0f, 0.0f, 0.0f};
  style.border_width = 0.0f;
  style.sheen = {0.0f, 0.0f, 0.0f, 0.0f};
  style.radius = 0.0f;
  style.inner_highlight = false;
  nort::liquid::PaintSurface(dc, local, style);
}

void PaintChrome(HDC dc, const RECT& bounds, UINT dpi) {
  if (nort::liquid::HighContrast() || !nort::liquid::GlassEnabled()) {
    PaintRect(dc, bounds, kBackground);
    return;
  }
  PaintChromeSlice(dc, bounds, static_cast<float>(bounds.top),
                   static_cast<float>(bounds.bottom), dpi);
}

// ---------------------------------------------------------------------------
// Liquid veil
//
// The web content lives in an opaque CEF child window, so the toolbar cannot
// be literally translucent over it with GDI. A tiny layered overlay paints a
// static alpha gradient over the first rows of the page: the glass then fades
// into the content instead of ending in a hard band. It is mouse-transparent,
// never activates, repaints only on resize/DPI/theme changes and uses a 1-pixel
// source bitmap stretched by the compositor, so its cost is negligible.
// ---------------------------------------------------------------------------
LRESULT CALLBACK VeilProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  if (message == WM_NCHITTEST) return HTTRANSPARENT;
  if (message == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
  if (message == WM_ERASEBKGND) return 1;
  if (message == WM_PAINT) {
    ValidateRect(window, nullptr);
    return 0;
  }
  return DefWindowProcW(window, message, wparam, lparam);
}

bool RegisterVeil() {
  static const bool registered = [] {
    WNDCLASSEXW veil_class{};
    veil_class.cbSize = sizeof(veil_class);
    veil_class.lpfnWndProc = VeilProc;
    veil_class.hInstance = GetModuleHandleW(nullptr);
    veil_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    veil_class.lpszClassName = kVeilClass;
    if (RegisterClassExW(&veil_class)) return true;
    return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
  }();
  return registered;
}

void UpdateVeil(HWND main, HWND veil, UINT dpi) {
  if (!main || !veil) return;
  if (!nort::liquid::GlassEnabled() || nort::liquid::HighContrast() ||
      IsIconic(main) || !IsWindowVisible(main)) {
    ShowWindow(veil, SW_HIDE);
    return;
  }
  RECT client{};
  GetClientRect(main, &client);
  POINT origin{0, MulDiv(kToolbarHeight, static_cast<int>(dpi), 96)};
  ClientToScreen(main, &origin);
  const int width = client.right;
  const int height = MulDiv(kVeilHeight, static_cast<int>(dpi), 96);
  if (width <= 0 || height <= 0) {
    ShowWindow(veil, SW_HIDE);
    return;
  }

  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = width;
  info.bmiHeader.biHeight = -height;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  void* bits = nullptr;
  const auto screen = GetDC(nullptr);
  const auto memory = CreateCompatibleDC(screen);
  const auto bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!screen || !memory || !bitmap || !bits) {
    if (bitmap) DeleteObject(bitmap);
    if (memory) DeleteDC(memory);
    if (screen) ReleaseDC(nullptr, screen);
    return;
  }
  const auto old = SelectObject(memory, bitmap);
  const auto& canvas = nort::liquid::kCanvas;
  const int r = static_cast<int>(canvas.r * 255.0f + 0.5f);
  const int g = static_cast<int>(canvas.g * 255.0f + 0.5f);
  const int b = static_cast<int>(canvas.b * 255.0f + 0.5f);
  auto* pixels = static_cast<uint32_t*>(bits);
  for (int y = 0; y < height; ++y) {
    const float t = static_cast<float>(y) / static_cast<float>(height - 1);
    const float alpha = 0.94f * (1.0f - t) * (1.0f - t);
    const auto a = static_cast<uint32_t>(alpha * 255.0f + 0.5f);
    const auto pr = static_cast<uint32_t>(r * alpha + 0.5f);
    const auto pg = static_cast<uint32_t>(g * alpha + 0.5f);
    const auto pb = static_cast<uint32_t>(b * alpha + 0.5f);
    const uint32_t pixel = (a << 24) | (pr << 16) | (pg << 8) | pb;
    for (int x = 0; x < width; ++x) pixels[y * width + x] = pixel;
  }
  POINT source{0, 0};
  SIZE size{width, height};
  BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
  SetWindowPos(veil, nullptr, origin.x, origin.y, width, height,
               SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
  UpdateLayeredWindow(veil, screen, &origin, &size, memory, &source, 0, &blend, ULW_ALPHA);
  SelectObject(memory, old);
  DeleteObject(bitmap);
  DeleteDC(memory);
  ReleaseDC(nullptr, screen);
}

// The chrome paints itself; owner-drawn buttons sample the same gradient so
// their hit areas are invisible until hovered.

HPEN IconPen(int width, COLORREF ink) {
  const LOGBRUSH brush{BS_SOLID, ink, 0};
  return ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND,
                      width, &brush, 0, nullptr);
}

void Line(HDC dc, int x, int y, int to_x, int to_y) {
  MoveToEx(dc, x, y, nullptr);
  LineTo(dc, to_x, to_y);
}
// M0088: a colour composited over the strip's field. Used for rows that are
// arriving or leaving, so a fade never shows the system button face through it.
D2D1_COLOR_F BlendOver(const D2D1_COLOR_F& ink, COLORREF field, float alpha) {
  const auto mix = [&](float value, int base) {
    const float field_value = static_cast<float>(base) / 255.0f;
    return field_value + (value - field_value) * alpha;
  };
  return D2D1::ColorF(mix(ink.r, GetRValue(field)), mix(ink.g, GetGValue(field)),
                      mix(ink.b, GetBValue(field)),
                      ink.a * alpha + (1.0f - alpha) * 1.0f);
}

constexpr int kMaxAddressLength = 4096;
const wchar_t* AddressPrompt() {
  return NortText(L"Search or enter an address", L"Busca o introduce una direcci\u00f3n");
}
enum ControlId { kBack = 100, kForward, kReload, kAddress, kGo, kTabs, kNewTab,
                 kFavorite, kLibrary, kDownloads, kSettings, kOverflow, kSuggestions };
constexpr UINT_PTR kSuggestionTimer=1;
// M0088 MONOCHROME: the only timer the strip runs, and only while something is
// actually moving. It stops itself as soon as the picture has settled.
constexpr UINT_PTR kMotionTimer = 2;
// M0071 GENESIS: a tab starts dragging after the pointer leaves this margin,
// so a click that closes a tab never turns into a reorder.
constexpr int kTabDragThreshold = 4;
enum Shortcut { kOpen, kClose, kNext, kPrevious, kLocation, kShowDownloads, kReopen, kTabSearch, kCommandCenter, kFullscreen, kHome, kZoomIn, kZoomOut, kZoomReset, kNewWindow };
constexpr UINT kShortcutMessage = WM_APP + 1;
constexpr UINT kFinishTabCloseMessage = WM_APP + 2;
constexpr UINT kContinueWindowCloseMessage = WM_APP + 3;
constexpr UINT kAddressFocusMessage = WM_APP + 4;
constexpr UINT kDestroyShellMessage = WM_APP + 8;
constexpr UINT kNewWindowMessage = WM_APP + 9;
// M0082 PROJECT UNIFICATION: the multi-window engine is preserved but NOT
// activated. Creating a second window still returns start-failed, so the
// command is refused with a status message until the start-failed cause is
// fixed and verified. Tab drag, middle-click close and batch tab commands
// remain active.
constexpr bool kEnableMultiWindow = false;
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
  window_class.lpszClassName = kShellWindowClass;
  window_class.lpfnWndProc = WindowProc;
  window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  window_class.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
  if (!RegisterClassExW(&window_class)) {
    return false;
  }
  // M0071 GENESIS: every window is its own instance on a shared class, so a
  // second window needs no second registration and keeps one window procedure.
  window_class.lpszClassName = kShellWindowClass;
  RegisterClassExW(&window_class);
  window_ = CreateWindowExW(0, kShellWindowClass, kWindowTitle,
                            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                            CW_USEDEFAULT, CW_USEDEFAULT, 1000, 720,
                            nullptr, nullptr, instance, this);
  if (!window_) return false;
  // Ask the compositor for the Liquid material. Degrades silently to the solid
  // Slate surface when Mica is unavailable (old build, high contrast, saver).
  nort::liquid::ApplyMainWindow(window_);
  if (RegisterVeil()) {
    veil_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW |
                                WS_EX_NOACTIVATE,
                            kVeilClass, L"", WS_POPUP, 0, 0, 0, 0, window_, nullptr,
                            instance, nullptr);
  }
  active_shell = this;
  key_hook_ = SetWindowsHookExW(WH_GETMESSAGE, MessageHook, nullptr, GetCurrentThreadId());
  if (!key_hook_) {
    Destroy();
    return false;
  }
  // M0071 GENESIS: a window opened from an existing one (Ctrl+N, a tab moved to
  // a new window) must not open behind it: the user asked for it to be there.
  ShowWindow(window_, SW_SHOW);
  SetForegroundWindow(window_);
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
  tabs_ = add(WC_TABCONTROLW, NortText(L"Tabs", L"Pesta\u00f1as"), TCS_FIXEDWIDTH | TCS_FOCUSONBUTTONDOWN | WS_CLIPCHILDREN, kTabs);
  new_tab_ = add(L"BUTTON", L"+", BS_OWNERDRAW, kNewTab);
  back_ = add(L"BUTTON", NortText(L"Back", L"Atr\u00e1s"), BS_OWNERDRAW, kBack);
  forward_ = add(L"BUTTON", NortText(L"Forward", L"Adelante"), BS_OWNERDRAW, kForward);
  reload_ = add(L"BUTTON", NortText(L"Reload", L"Recargar"), BS_OWNERDRAW, kReload);
  address_ = add(L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL, kAddress);
  go_ = add(L"BUTTON", NortText(L"Go to address", L"Ir a la direcci\u00f3n"), BS_OWNERDRAW, kGo);
  favorite_ = add(L"BUTTON", NortText(L"Add favorite", L"A\u00f1adir favorito"), BS_OWNERDRAW, kFavorite);
  library_ = add(L"BUTTON", NortText(L"Main menu", L"Men\u00fa principal"), BS_OWNERDRAW, kLibrary);
  downloads_ = add(L"BUTTON", NortText(L"Downloads", L"Descargas"), BS_OWNERDRAW, kDownloads);
  settings_ = add(L"BUTTON", NortText(L"Profile and settings", L"Perfil y ajustes"), BS_OWNERDRAW, kSettings);
  overflow_ = add(L"BUTTON", NortText(L"List open tabs", L"Lista de pesta\u00f1as"), BS_OWNERDRAW, kOverflow);
  suggestions_=CreateWindowExW(0,L"LISTBOX",NortText(L"Local suggestions",L"Sugerencias locales"),
      WS_CHILD | WS_BORDER | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT,
      0,0,0,0,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(kSuggestions)),
      GetModuleHandleW(nullptr),nullptr);
  if (!tabs_ || !new_tab_ || !back_ || !forward_ || !reload_ || !address_ || !go_ ||
      !favorite_ || !library_ || !downloads_ || !settings_ || !overflow_ || !suggestions_) {
    return false;
  }
  EnableWindow(settings_, FALSE);
  if(!SetWindowSubclass(suggestions_,SurfaceProc,1,reinterpret_cast<DWORD_PTR>(this)))return false;
  SetWindowLongPtrW(address_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
  original_address_proc_ = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
      address_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(AddressProc)));
  SendMessageW(address_, EM_SETLIMITTEXT, kMaxAddressLength, 0);
  SendMessageW(address_, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(AddressPrompt()));
  tips_ = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
      WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT,
      CW_USEDEFAULT, CW_USEDEFAULT, window_, nullptr, GetModuleHandleW(nullptr), nullptr);
  for (const auto control : {tabs_, new_tab_, back_, forward_, reload_, go_, favorite_, library_,
                             downloads_, settings_, overflow_}) {
    if (tips_ && control != tabs_) {
      TTTOOLINFOW tip{};
      tip.cbSize = sizeof(tip);
      tip.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
      tip.hwnd = window_;
      tip.uId = reinterpret_cast<UINT_PTR>(control);
      tip.lpszText = LPSTR_TEXTCALLBACKW;
      SendMessageW(tips_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tip));
    }
    if (!SetWindowSubclass(control, SurfaceProc, 1, reinterpret_cast<DWORD_PTR>(this))) {
      return false;
    }
  }
  UpdateTheme();
  UpdateFont();
  SetHistory(false, false);
  // First placement of every control: no signature can describe it yet.
  Layout(true);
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
  nort::liquid::ApplyMainWindow(window_);
  if (field_brush_) DeleteObject(field_brush_);
  field_brush_ = CreateSolidBrush(high_contrast_ ? kSurface : nort::liquid::kCrystalRef);
  RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void NativeShell::UpdateFont() {
  const auto previous = font_;
  font_ = CreateFontW(-Px(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
      CLEARTYPE_QUALITY, DEFAULT_PITCH, kTypeface);
  const auto font = font_ ? reinterpret_cast<HGDIOBJ>(font_) : GetStockObject(DEFAULT_GUI_FONT);
  for (const auto control : {tabs_, new_tab_, back_, forward_, reload_, address_, go_,
                             favorite_, library_, downloads_, settings_, overflow_, suggestions_}) {
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
  }
  if (previous) DeleteObject(previous);
  SendMessageW(address_, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
               MAKELPARAM(Px(3), Px(3)));
}

RECT NativeShell::AddressBounds() const {
  RECT bounds{};
  GetClientRect(window_, &bounds);
  // The field runs up to the favourite/menu cluster so the toolbar has no
  // unused strip on the right.
  // M0088: a 34 px field, vertically centred in its row.
  const int row_top = Px(kTabRowHeight);
  const int field_height = Px(34);
  const int field_top = row_top + (Px(Metrics::kToolbarRow) - field_height) / 2;
  return {Px(112), field_top, bounds.right - Px(88), field_top + field_height};
}

void NativeShell::Layout(bool force) {
  HideSuggestions();
  const RECT bounds = ContentBounds();
  const int row = Px(kTabRowHeight);
  const int count = std::max(1, TabCtrl_GetItemCount(tabs_));
  // Same window size, same tab count, same scale and transport: every control is
  // already where this call would put it, and the browser behind it already has
  // this viewport.
  if (!force && layout_valid_ && layout_dpi_ == dpi_ && layout_count_ == count &&
      layout_transport_ == static_cast<int>(transport_) &&
      EqualRect(&layout_bounds_, &bounds)) {
    return;
  }
  layout_valid_ = true;
  layout_bounds_ = bounds;
  layout_count_ = count;
  layout_dpi_ = dpi_;
  layout_transport_ = static_cast<int>(transport_);
  const int space = std::max(1, static_cast<int>(bounds.right) - Px(96));
  const bool overflow = count > std::max(1, (space - Px(6)) / Px(108));
  const int strip_space = std::max(1, space - (overflow ? Px(40) : 0));
  // M0088: the strip's own width rule, so one or two tabs keep a calm size
  // instead of stretching across the window.
  const int width = nort::monochrome::SlotWidth(strip_space, count, Px(1));
  const int strip_width = std::min(strip_space, width * count + Px(6));
  layout_slot_width_ = width;
  TabCtrl_SetItemSize(tabs_, width, Px(Control::kButton));
  // M0088: the strip's row sits centred in its band, so the plate has air above
  // and below it instead of touching the band's edges.
  const int strip_row = (Px(kTabRowHeight) - Px(Control::kButton)) / 2;
  MoveWindow(tabs_, Px(40), strip_row, strip_width, Px(Control::kButton), TRUE);
  if(const auto arrows=FindWindowExW(tabs_,nullptr,UPDOWN_CLASSW,nullptr))ShowWindow(arrows,SW_HIDE);
  MoveWindow(new_tab_, Px(44) + strip_width, strip_row, Px(Control::kButton), Px(Control::kButton), TRUE);
  ShowWindow(overflow_, overflow ? SW_SHOWNA : SW_HIDE);
  if (overflow) MoveWindow(overflow_, bounds.right - Px(40), strip_row, Px(Control::kButton), Px(Control::kButton), TRUE);

  const RECT field = AddressBounds();
  const int dy = Px(CenterY(Metrics::kToolbarRow, Control::kButton));

  MoveWindow(back_, Px(8), row + dy, Px(Control::kButton), Px(Control::kButton), TRUE);
  MoveWindow(forward_, Px(44), row + dy, Px(Control::kButton), Px(Control::kButton), TRUE);
  MoveWindow(reload_, Px(80), row + dy, Px(Control::kButton), Px(Control::kButton), TRUE);
  // M0088: the field's actions sit inside the field, and the cluster to its
  // right is centred on the field, not on the row.
  const int field_mid = (field.top + field.bottom) / 2;
  const int field_action = field_mid - Px(Control::kButtonSmall) / 2;
  MoveWindow(go_, field.right - Px(34), field_action, Px(Control::kButtonSmall),
             Px(Control::kButtonSmall), TRUE);
  MoveWindow(favorite_, field.right - Px(62), field_action, Px(Control::kButtonSmall),
             Px(Control::kButtonSmall), TRUE);
  LayoutAddressEdit(field);
  MoveWindow(library_, bounds.right - Px(40), field_mid - Px(Control::kButton) / 2,
             Px(Control::kButton), Px(Control::kButton), TRUE);
  InvalidateRect(window_, nullptr, FALSE);
  browser_.Resize(bounds);
  UpdateVeil(window_, veil_, dpi_);
}

void NativeShell::LayoutAddressEdit(const RECT& field) {
  const int left = field.left + Px(34);
  // The field's actions live inside its right edge, so the text stops before
  // them; the transport badge takes another slice when there is room.
  const int actions = Px(66);
  const int badge = transport_ != Transport::Unknown && field.right - field.left >= Px(280)
                        ? Px(48) : 0;
  const int inner_height = Px(24);
  const int inner_top = field.top + ((field.bottom - field.top) - inner_height) / 2;
  MoveWindow(address_, left, inner_top,
             std::max(1, static_cast<int>(field.right) - actions - badge - left),
             inner_height, TRUE);
}

void NativeShell::SetTransport(Transport state) {
  if (transport_ == state) return;
  transport_ = state;
  const auto field = AddressBounds();
  LayoutAddressEdit(field);
  InvalidateRect(window_, &field, FALSE);
  layout_transport_ = static_cast<int>(transport_);
}

void NativeShell::SetDownloadActivity(bool active) {
  if (downloads_active_ == active) return;
  downloads_active_ = active;
  SetWindowTextW(downloads_, active ? NortText(L"Downloads in progress", L"Descargas en curso") :
                                     NortText(L"Downloads", L"Descargas"));
  InvalidateRect(downloads_, nullptr, FALSE);
}

void NativeShell::PaintTransport(HDC dc, const RECT& field) {
  if (address_edited_ || transport_ == Transport::Unknown || field.right-field.left < Px(280)) return;
  std::array<wchar_t,kMaxAddressLength+1> visible{};
  GetWindowTextW(address_,visible.data(),static_cast<int>(visible.size()));
  if (committed_address_ != visible.data()) return;
  RECT badge{field.right-Px(86), field.top+Px(6), field.right-Px(38), field.bottom-Px(6)};
  PaintRounded(dc, badge, Px(8), kSurface, kBorder);
  SetTextColor(dc, kMuted);
  SetBkMode(dc, TRANSPARENT);
  if (font_) SelectObject(dc, font_);
  DrawTextW(dc, transport_ == Transport::Https ? L"HTTPS" : L"HTTP", -1, &badge,
            DT_SINGLELINE | DT_CENTER | DT_VCENTER);
}

int NativeShell::TabIdAt(int index) const {
  if (!tabs_ || index < 0) return 0;
  TCITEMW item{};
  item.mask = TCIF_PARAM;
  if (!SendMessageW(tabs_, TCM_GETITEMW, index, reinterpret_cast<LPARAM>(&item))) return 0;
  return static_cast<int>(item.lParam);
}

void NativeShell::ShowTabList() {
  const HMENU menu = CreatePopupMenu();
  if (!menu) return;
  const int count = TabCtrl_GetItemCount(tabs_);
  const int selected = TabCtrl_GetCurSel(tabs_);
  for (int index = 0; index < count; ++index) {
    wchar_t text[256]{};
    TCITEMW item{};
    item.mask = TCIF_TEXT;
    item.pszText = text;
    item.cchTextMax = ARRAYSIZE(text);
    SendMessageW(tabs_, TCM_GETITEMW, index, reinterpret_cast<LPARAM>(&item));
    std::wstring label(text);
    for (size_t pos = 0; (pos = label.find(L'&', pos)) != std::wstring::npos; pos += 2)
      label.insert(pos, 1, L'&');
    AppendMenuW(menu, MF_STRING | (selected == index ? MF_CHECKED : 0),
                static_cast<UINT_PTR>(index) + 1, label.c_str());
  }
  RECT anchor{};
  GetWindowRect(overflow_, &anchor);
  const UINT chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_NONOTIFY,
                                    anchor.right, anchor.bottom, 0, window_, nullptr);
  DestroyMenu(menu);
  if (chosen && chosen <= static_cast<UINT>(count)) {
    const int tab = TabIdAt(static_cast<int>(chosen) - 1);
    if (tab) browser_.SelectTab(tab);
  }
}

void NativeShell::SetFavorite(bool enabled, bool saved) {
  favorite_saved_ = saved;
  SetWindowTextW(favorite_, saved ? NortText(L"Remove favorite", L"Quitar favorito") :
      NortText(L"Add favorite", L"A\u00f1adir favorito"));
  EnableWindow(favorite_, enabled);
  InvalidateRect(favorite_, nullptr, FALSE);
}

POINT NativeShell::LibraryAnchor() const {
  RECT bounds{};
  GetWindowRect(library_, &bounds);
  return {bounds.right, bounds.bottom};
}

void NativeShell::SetTabLoading(int id, bool loading) {
  if (loading_tabs_[id]==loading) return;
  loading_tabs_[id]=loading;
  InvalidateRect(tabs_,nullptr,FALSE);
}

void NativeShell::SetLoading(bool loading) {
  if (loading_ == loading) return;
  loading_ = loading;
  SetWindowTextW(reload_,loading ? NortText(L"Reload (loading)",L"Recargar (cargando)") :
                                 NortText(L"Reload",L"Recargar"));
  RECT bounds = ContentBounds();
  bounds.bottom = bounds.top;
  bounds.top = std::max<LONG>(0, bounds.top - Px(2));
  InvalidateRect(window_, &bounds, FALSE);
}

// ---------------------------------------------------------------------------
// M0088 MONOCHROME motion
//
// The strip's clock. Every function here answers one question: how far has the
// picture caught up with what the user already did? Nothing waits for it. A
// command runs when it is asked for, and the clock only decides how the rows
// travel to their new places.
// ---------------------------------------------------------------------------
float NativeShell::ReorderProgress(ULONGLONG now) const {
  if (motion_reorder_duration_ <= 0) return 0.0f;
  // Counts down: 1 while the rows are still where they were, 0 once arrived.
  return 1.0f - nort::monochrome::Progress(now, motion_reorder_start_,
                                           motion_reorder_duration_);
}

int NativeShell::RowShiftFor(int id, ULONGLONG now) const {
  if (motion_reorder_duration_ <= 0) return 0;
  const auto shifts = nort::monochrome::ReorderShifts(
      strip_ids_, motion_previous_ids_, ReorderProgress(now),
      layout_slot_width_ > 0 ? layout_slot_width_ : Px(180));
  for (const auto& shift : shifts) {
    if (shift.id == id) return static_cast<int>(shift.offset);
  }
  return 0;
}

float NativeShell::LiftProgress(ULONGLONG now) const {
  if (lift_duration_ <= 0) return 1.0f;
  return nort::monochrome::Progress(now, lift_start_, lift_duration_);
}

void NativeShell::TickMotion() {
  const ULONGLONG now = GetTickCount64();
  bool moving = false;
  if (motion_reorder_duration_ > 0 &&
      nort::monochrome::IsMoving(ReorderProgress(now))) {
    moving = true;
  } else if (motion_reorder_duration_ > 0) {
    motion_reorder_duration_ = 0;
    motion_previous_ids_.clear();
  }
  if (lift_duration_ > 0) {
    if (nort::monochrome::IsMoving(LiftProgress(now))) {
      moving = true;
    } else {
      lift_duration_ = 0;
      lift_from_ = -1;
    }
  }
  // Entrances and exits.
  std::erase_if(appear_start_, [&](const auto& entry) {
    const bool done = nort::monochrome::Progress(now, entry.second,
                                                 nort::monochrome::kMotion.appear) >= 1.0f;
    if (!done) moving = true;
    return done;
  });
  std::erase_if(settle_start_, [&](const auto& entry) {
    const bool done = nort::monochrome::Progress(now, entry.second,
                                                 nort::monochrome::kMotion.settle) >= 1.0f;
    if (!done) moving = true;
    return done;
  });
  if (!settling_ids_.empty()) {
    std::erase_if(settling_ids_, [&](int id) {
      return settle_start_.find(id) == settle_start_.end();
    });
  }
  // The drop rail fades in, so it never appears as a hard cut.
  if (dragging_ && drop_index_ >= 0) {
    if (drop_index_ != drop_index_prev_) {
      drop_index_prev_ = drop_index_;
      rail_start_ = now;
    }
    if (nort::monochrome::IsMoving(
            nort::monochrome::Progress(now, rail_start_, nort::monochrome::kMotion.rail))) {
      moving = true;
    }
  }
  if (moving && !motion_timer_) {
    motion_timer_ = SetTimer(window_, kMotionTimer, nort::monochrome::kFrameInterval,
                             nullptr) != 0;
  } else if (!moving && motion_timer_) {
    KillTimer(window_, kMotionTimer);
    motion_timer_ = false;
  }
  if (moving && tabs_) InvalidateRect(tabs_, nullptr, FALSE);
}

// One place that answers "where is tab N on the strip", in the strip's own
// coordinates. TabCtrl_GetItemRect on a control without an image list returns an
// EMPTY rect for some themes, so every caller that trusted it silently got a
// zero-width slot: the active plate painted nothing and a click on a tab landed
// nowhere. The slot width is ours (the layout computed it), so the geometry is
// ours too.
RECT NativeShell::TabSlotRect(HWND window, int index) const {
  const int count = TabCtrl_GetItemCount(window);
  if (index < 0 || index >= count) return RECT{};
  const int slot_width = layout_slot_width_ > 0 ? layout_slot_width_ : Px(180);
  RECT item{};
  if (TabCtrl_GetItemRect(window, index, &item) && item.right > item.left &&
      item.right - item.left <= slot_width + Px(4)) {
    // The control knows the x it laid the tab out at; the width is ours.
    return RECT{item.left, 0, item.left + slot_width, Px(Control::kButton)};
  }
  const int left = Px(40) + index * slot_width;
  return RECT{left, 0, left + slot_width, Px(Control::kButton)};
}

void NativeShell::DrawTabs(HWND window) {
  PAINTSTRUCT paint{};
  const auto dc = BeginPaint(window, &paint);
  RECT area{};
  GetClientRect(window, &area);
  // The strip is not a Tab control surface: the common control would fill its
  // own client with the system button face and push our row down. It stays a
  // hit-test and scroll owner only, and the whole visible row belongs to us.
  // The strip is painted in the shell's own coordinates: the Tab control is a
  // hit-test and scroll owner whose position depends on the toolbar layout, so
  // its client rect is never used as a paint origin.
  const int strip_count = TabCtrl_GetItemCount(window);
  // The row's height comes from the control's own item size, not from its item
  // rectangles. TabCtrl_GetItemRect on a control with no image list returns an
  // EMPTY rect (left == right == top == bottom == 0), which is what made the
  // active plate a zero-width surface painted at x=0: nothing to see, and a
  // pixel at the strip's left edge that nobody could explain. The common control
  // reports the width and x correctly; the height is ours, from the item size
  // the layout set.
  std::vector<RECT> rows(static_cast<std::size_t>(std::max(0, strip_count)));
  for (int index = 0; index < static_cast<int>(rows.size()); ++index) {
    rows[static_cast<std::size_t>(index)] = TabSlotRect(window, index);
  }
  // M0088 MONOCHROME: the strip is its own surface, not a slice of the toolbar
  // gradient. A flat obsidian band reads as a machined edge and lets the active
  // plate be the only raised thing on the row.
  //
  // This control is a plain child window: its own DC, its own bitmap, and no
  // alpha channel to composite against the frame. A transparent-coloured D2D
  // fill therefore arrives as a fully transparent BITMAPINFO pixel — invisible.
  // The band has to be laid down opaquely, which is why kStripRef is solid and
  // the plate's edges are painted as opaque blends instead of true alpha.
  PaintRect(dc, area,
            high_contrast_ ? GetSysColor(COLOR_BTNFACE) : nort::liquid::kStripRef);
  {
    // One hairline at the bottom closes the row without drawing a box.
    const auto edge = nort::liquid::ToColorRef(
        nort::monochrome::PaletteFor(high_contrast_).separator);
    RECT line{0, area.bottom - 1, area.right, area.bottom};
    PaintRect(dc, line, edge);
  }
  SetBkMode(dc, TRANSPARENT);
  if (font_) SelectObject(dc, font_);
  const int selected = TabCtrl_GetCurSel(window);
  POINT cursor{};
  GetCursorPos(&cursor);
  ScreenToClient(window, &cursor);
  // M0088 MONOCHROME: one palette for the whole pass, resolved once. High
  // contrast wins over the material, exactly like the rest of the shell.
  const auto palette = nort::monochrome::PaletteFor(high_contrast_);
  const ULONGLONG now = GetTickCount64();
  for (int index = 0; index < static_cast<int>(rows.size()); ++index) {
    const RECT slot = rows[static_cast<std::size_t>(index)];
    if (slot.right < paint.rcPaint.left || slot.left > paint.rcPaint.right) continue;
    const int row_id = TabIdAt(index);
    // M0088: a row that is travelling to another slot is drawn where it is now,
    // not where it belongs. Everything below uses `tab`, so a slide needs no
    // special case anywhere else.
    const int shift = RowShiftFor(row_id, now);
    RECT tab = slot;
    if (shift != 0) {
      tab.left += shift;
      tab.right += shift;
    }
    // Entrances and exits are drawn as alpha ramps over the strip's field.
    float alpha = 1.0f;
    if (const auto appear = appear_start_.find(row_id); appear != appear_start_.end()) {
      alpha = nort::monochrome::AppearAlpha(nort::monochrome::Progress(
          now, appear->second, nort::monochrome::kMotion.appear));
      const int rise = nort::monochrome::AppearRise(
          nort::monochrome::Progress(now, appear->second,
                                     nort::monochrome::kMotion.appear), Px(1));
      tab.top += rise;
      tab.bottom += rise;
    } else if (const auto settle = settle_start_.find(row_id);
               settle != settle_start_.end()) {
      alpha = nort::monochrome::SettleAlpha(nort::monochrome::Progress(
          now, settle->second, nort::monochrome::kMotion.settle));
    }
    // A row that is arriving or leaving is composited on the strip's own field,
    // so a fade never flashes the system button face.
    const auto field = high_contrast_ ? GetSysColor(COLOR_BTNFACE) : kBackground;
    const auto blend = [&](COLORREF ink) {
      const int a = static_cast<int>(alpha * 100.0f);
      return RGB((GetRValue(ink) * a + GetRValue(field) * (100 - a)) / 100,
                 (GetGValue(ink) * a + GetGValue(field) * (100 - a)) / 100,
                 (GetBValue(ink) * a + GetBValue(field) * (100 - a)) / 100);
    };
    InflateRect(&tab, -Px(2), 0);
    // M0088: the row already IS the 32 px band the tab control occupies (the
    // Layout centres it inside the 44 px strip). Forcing it back to the strip's
    // client rect — 44 px, then inset by 6 — used to give a negative-height
    // plate, which is why the active tab painted nothing at all. The slot rect
    // is the truth; only the horizontal inset is ours to add.
    tab.top = slot.top;
    tab.bottom = slot.bottom;
    const bool pinned = static_cast<std::size_t>(index) < strip_pinned_.size() &&
                        strip_pinned_[static_cast<std::size_t>(index)];
    const bool active = index == selected;
    const bool hover = PtInRect(&tab, cursor) != FALSE;
    // M0088 MONOCHROME: the plate, its radius and every hit box come from one
    // geometry function, so paint and input can never disagree about where the
    // tab is.
    // The unit is one pixel at the window's own scale, not Px(1): the slot is
    // already measured in physical pixels by the common control, so passing the
    // scaled unit here multiplied every inset twice (a 13px radius on a 27px
    // plate, and a 5px gap at the top that read as a border).
    const int unit = std::max(1, static_cast<int>(dpi_) / 96);
    auto geometry = nort::monochrome::GeometryFor(tab, unit, active, pinned);
    const bool close_hover = hover && nort::monochrome::HitsClose(geometry, cursor);
    // The plate is drawn in the tab's own row, not in slot coordinates.
    geometry.plate_top += tab.top;
    geometry.plate_bottom = tab.bottom;
    const auto vertical_center = (geometry.plate_top + geometry.plate_bottom) / 2;
    if (active) {
      // A static shadow lift, then the graphite plate: no border, no outline.
      RECT plate{tab.left + geometry.plate_inset, geometry.plate_top,
                 tab.right - geometry.plate_inset, geometry.plate_bottom};
      // Graphite over carbon with a hairline of light on top: the plate is the
      // only raised surface on the row, so it needs no saturated colour.
      // The lift is painted as one soft stroke above the plate, not as a ring:
      // a ring around a plate that sits on the strip's edge reads as a border,
      // which is exactly what this row is trying to lose. GDI for this single
      // two-pixel stroke keeps the strip's paint free of a D2D target swap.
      {
        RECT top{plate.left + Px(6), plate.top - Px(2), plate.right - Px(6),
                 plate.top};
        PaintRect(dc, top, RGB(4, 4, 6));
        RECT under{plate.left + Px(6), plate.bottom, plate.right - Px(6),
                   plate.bottom + Px(1)};
        PaintRect(dc, under, RGB(4, 4, 6));
      }
      auto plate_style = nort::monochrome::PlateStyle(palette, geometry.radius);
      if (alpha < 1.0f) {
        plate_style.top = BlendOver(plate_style.top, field, alpha);
        plate_style.bottom = BlendOver(plate_style.bottom, field, alpha);
        plate_style.border = BlendOver(plate_style.border, field, alpha);
      }
      nort::liquid::PaintSurface(dc, plate, plate_style);
      // PaintSurface's own border and inner highlight are alpha colours, and a
      // child control has no alpha channel: on its own bitmap they arrive as
      // transparent pixels, i.e. invisible. Both edges are laid down here as
      // opaque blends over the plate, which is the whole reason they can be
      // seen at all.
      const auto plate_ink = nort::liquid::ToColorRef(plate_style.top);
      const auto plate_foot = nort::liquid::ToColorRef(plate_style.bottom);
      RECT lip{plate.left + Px(geometry.radius), plate.top,
               plate.right - Px(geometry.radius), plate.top + 1};
      PaintRect(dc, lip, nort::liquid::ToColorRef(
          BlendOver(D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f), plate_ink, 0.22f)));
      RECT foot{plate.left + Px(geometry.radius), plate.bottom - 1,
                plate.right - Px(geometry.radius), plate.bottom};
      PaintRect(dc, foot, nort::liquid::ToColorRef(
          BlendOver(D2D1::ColorF(0.0f, 0.0f, 0.0f, 1.0f), plate_foot, 0.35f)));
    } else if (hover) {
      // Hover is a whisper of light, never a second plate: the strip must not
      // look like it has two active tabs.
      RECT plate{tab.left + geometry.plate_inset, geometry.plate_top,
                 tab.right - geometry.plate_inset, geometry.plate_bottom};
      auto hover_style = nort::monochrome::HoverStyle(palette, geometry.radius);
      if (alpha < 1.0f) {
        hover_style.top = BlendOver(hover_style.top, field, alpha);
        hover_style.bottom = BlendOver(hover_style.bottom, field, alpha);
        hover_style.border = BlendOver(hover_style.border, field, alpha);
      }
      nort::liquid::PaintSurface(dc, plate, hover_style);
    }
    if (active) {
      // The signature: one silver hairline along the plate's lower edge. It
      // reads as "you are here" without a single saturated colour.
      RECT indicator{geometry.indicator_left, geometry.indicator_y,
                     geometry.indicator_right, geometry.indicator_y + Px(2)};
      const auto indicator_ink = blend(nort::liquid::ToColorRef(palette.indicator));
      PaintRounded(dc, indicator, Px(2), indicator_ink, indicator_ink);
    }
    wchar_t label[128]{};
    TCITEMW item{};
    item.mask = TCIF_TEXT | TCIF_PARAM;
    item.pszText = label;
    item.cchTextMax = ARRAYSIZE(label);
    SendMessageW(window, TCM_GETITEMW, index, reinterpret_cast<LPARAM>(&item));
    const int glyph_x = geometry.glyph_center;
    const int glyph_y = vertical_center;
    const auto site = site_icons_.find(static_cast<int>(item.lParam));
    if (loading_tabs_[static_cast<int>(item.lParam)]) {
      // M0088: a tab that is still loading shows a ring instead of a favicon,
      // and the label loses its placeholder glyph so nothing doubles up.
      const auto pen=IconPen(std::max(1,Px(2)),blend(active ? kText : kMuted));
      const auto old_pen=SelectObject(dc,pen);
      const auto old_brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
      Arc(dc,glyph_x-Px(6),glyph_y-Px(6),glyph_x+Px(6),glyph_y+Px(6),
          glyph_x+Px(6),glyph_y,glyph_x,glyph_y-Px(6));
      SelectObject(dc,old_brush); SelectObject(dc,old_pen); DeleteObject(pen);
    } else if (site != site_icons_.end()) {
      DrawIconEx(dc, glyph_x - Px(8), glyph_y - Px(8), site->second, Px(16), Px(16), 0, nullptr, DI_NORMAL);
    } else {
      const auto globe = IconPen(std::max(1, Px(1)), blend(active ? kText : kMuted));
      const auto old_pen = SelectObject(dc, globe);
      const auto old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
      Ellipse(dc, glyph_x-Px(6), glyph_y-Px(6), glyph_x+Px(6)+1, glyph_y+Px(6)+1);
      Ellipse(dc, glyph_x-Px(3), glyph_y-Px(6), glyph_x+Px(3)+1, glyph_y+Px(6)+1);
      Line(dc, glyph_x-Px(6), glyph_y, glyph_x+Px(6), glyph_y);
      SelectObject(dc, old_brush);
      SelectObject(dc, old_pen);
      DeleteObject(globe);
    }
    // Group membership is otherwise invisible: a saved group used to change
    // nothing on screen. A short rail in the group colour marks every member
    // without reordering or hiding the tab.
    const auto group = group_colors_.find(static_cast<int>(item.lParam));
    if (group != group_colors_.end()) {
      static const COLORREF kGroupColors[9] = {
          RGB(120, 132, 168), RGB(86, 156, 214), RGB(120, 190, 140), RGB(214, 160, 86),
          RGB(208, 112, 120), RGB(168, 132, 214), RGB(96, 178, 186), RGB(196, 138, 96),
          RGB(150, 158, 176)};
      const int group_slot = std::clamp(group->second, 0, 8);
      RECT rail{tab.left + Px(2), vertical_center - Px(8),
                tab.left + Px(4), vertical_center + Px(8)};
      PaintRounded(dc, rail, Px(2), kGroupColors[group_slot], kGroupColors[group_slot]);
    }
    // Pinned tabs have no title in the strip: the favicon is the whole row, so
    // several of them stay narrow and readable at a glance.
    if (pinned) {
      if (active && GetFocus() == tabs_) DrawFocusRect(dc, &tab);
      continue;
    }
    RECT text{geometry.text_left, geometry.plate_top, geometry.text_right,
              geometry.plate_bottom};
    SetTextColor(dc, blend(active ? nort::liquid::ToColorRef(palette.text_active)
                                  : hover ? nort::liquid::ToColorRef(palette.text_hover)
                                          : nort::liquid::ToColorRef(palette.text_idle)));
    DrawTextW(dc, label, -1, &text, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    const int x = geometry.close_center;
    const int y = vertical_center;
    if (!nort::monochrome::OffersClose(geometry, pinned)) {
      if (active && GetFocus() == tabs_) DrawFocusRect(dc, &text);
      continue;
    }
    if (close_hover) {
      // The close box appears only when the pointer is on it, and it is a soft
      // disc rather than a bordered button.
      const RECT button{x - geometry.close_hit, y - geometry.close_hit,
                        x + geometry.close_hit, y + geometry.close_hit};
      PaintRounded(dc, button, Px(7), blend(kBorder), blend(kBorder));
    }
    const auto pen = IconPen(Px(1), blend(close_hover ? kText : kMuted));
    const auto old = SelectObject(dc, pen);
    Line(dc, x - Px(3), y - Px(3), x + Px(4), y + Px(4));
    Line(dc, x + Px(3), y - Px(3), x - Px(4), y + Px(4));
    SelectObject(dc, old);
    DeleteObject(pen);
    if (active && GetFocus() == tabs_) DrawFocusRect(dc, &text);
  }
  // M0088: separation is space plus one hairline between two idle tabs, and
  // never a line into the active plate.
  {
    const auto strip = nort::monochrome::PaletteFor(high_contrast_);
    for (int index = 1; index < static_cast<int>(rows.size()); ++index) {
      const RECT left = rows[static_cast<std::size_t>(index) - 1];
      const RECT right = rows[static_cast<std::size_t>(index)];
      nort::monochrome::TabVisual a;
      nort::monochrome::TabVisual b;
      a.active = index - 1 == selected;
      b.active = index == selected;
      a.hover = PtInRect(&left, cursor) != FALSE;
      b.hover = PtInRect(&right, cursor) != FALSE;
      if (!nort::monochrome::ShouldDrawSeparator(a, b)) continue;
      const int x = (left.right + right.left) / 2;
      const int top = left.top + Px(10);
      const int bottom = left.bottom - Px(10);
      nort::liquid::PaintDivider(dc, RECT{x, top, x + 1, bottom},
                                 strip.separator);
    }
  }
  if (dragging_ && drop_index_ >= 0 && TabCtrl_GetItemCount(window) > 0) {
    // A single two-pixel rail marks where the tab would land: no animation and
    // no per-frame timer, the strip only repaints when the target changes.
    RECT target{};
    int x = 0;
    if (drop_index_ < TabCtrl_GetItemCount(window)) {
      x = TabSlotRect(window, drop_index_).left;
    } else if (TabCtrl_GetItemCount(window) > 0) {
      x = TabSlotRect(window, TabCtrl_GetItemCount(window) - 1).right;
    }
    // The rail fades in where the tab would land, and its tip is rounded so it
    // reads as an insertion point rather than a cursor.
    const float rail_progress = nort::monochrome::Progress(
        now, rail_start_, nort::monochrome::kMotion.rail);
    const float rail_alpha = nort::monochrome::EaseOut(rail_progress);
    const auto field = high_contrast_ ? GetSysColor(COLOR_BTNFACE) : kBackground;
    const auto rail_ink = [&](COLORREF ink) {
      const int a = static_cast<int>(rail_alpha * 100.0f);
      return RGB((GetRValue(ink) * a + GetRValue(field) * (100 - a)) / 100,
                 (GetGValue(ink) * a + GetGValue(field) * (100 - a)) / 100,
                 (GetBValue(ink) * a + GetBValue(field) * (100 - a)) / 100);
    };
    RECT rail{x - Px(1), area.top + Px(6), x + Px(1), area.bottom - Px(6)};
    PaintRounded(dc, rail, Px(2), rail_ink(kText), rail_ink(kText));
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
  // M0088: one material for every control. The role decides how present the
  // control is at rest; the state decides how much light it takes.
  nort::monochrome::ControlState state;
  state.role = (item.CtlID == kNewTab || item.CtlID == kLibrary)
                   ? nort::monochrome::ControlRole::Capsule
                   : nort::monochrome::ControlRole::Ghost;
  state.hover = hover;
  state.pressed = active;
  state.disabled = disabled;
  state.focused = (item.itemState & ODS_FOCUS) != 0;
  state.active = item.CtlID == kFavorite && favorite_saved_;
  const COLORREF ink = high_contrast_
                           ? GetSysColor(disabled ? COLOR_GRAYTEXT
                                          : active ? COLOR_HIGHLIGHTTEXT
                                                   : COLOR_BTNTEXT)
                           : nort::monochrome::ControlInk(state, false);
  if (high_contrast_) {
    PaintRect(dc, item.rcItem, GetSysColor(active ? COLOR_HIGHLIGHT : COLOR_BTNFACE));
  } else {
    RECT parent = item.rcItem;
    MapWindowPoints(item.hwndItem, window_, reinterpret_cast<POINT*>(&parent), 2);
    PaintChromeSlice(dc, item.rcItem, static_cast<float>(parent.top),
                     static_cast<float>(parent.bottom), dpi_);
    // The field's own actions sit on the field, so they use a ghost's light
    // and never repaint the sunken surface underneath them.
    RECT plate = item.rcItem;
    InflateRect(&plate, -Px(2), -Px(3));
    if (nort::monochrome::PaintsPlate(state)) {
      nort::liquid::PaintSurface(
          dc, plate,
          nort::monochrome::ControlSurface(plate, state, cursor, Px(1)));
    }
    const float glow = nort::monochrome::FocusOpacity(state);
    if (glow > 0.0f) {
      RECT ring = item.rcItem;
      InflateRect(&ring, -Px(1), -Px(2));
      nort::liquid::PaintFocusGlow(
          dc, ring,
          static_cast<float>(nort::monochrome::ControlRadius(state.role, Px(1))),
          glow);
    }
  }
  const auto glyph = [&] {
    using nort::Glyph;
    switch (item.CtlID) {
      case kNewTab: return Glyph::Plus;
      case kFavorite: return Glyph::Star;
      case kLibrary: return Glyph::Menu;
      case kGo: return Glyph::Search;
      case kDownloads: return Glyph::Download;
      case kSettings: return Glyph::Profile;
      case kOverflow: return Glyph::Chevron;
      case kReload: return Glyph::Reload;
      case kBack: return Glyph::Back;
      default: return Glyph::Forward;
    }
  }();
  const bool marked = (item.CtlID == kFavorite && favorite_saved_) ||
                      (item.CtlID == kDownloads && downloads_active_);
  if (!high_contrast_ && nort::DrawGlyph(dc, item.rcItem, glyph, ink, marked)) {
    if (item.itemState & ODS_FOCUS) DrawFocusRect(dc, &item.rcItem);
    return;
  }
  const int x = (item.rcItem.left + item.rcItem.right) / 2;
  const int y = (item.rcItem.top + item.rcItem.bottom) / 2;
  const auto pen = IconPen(Px(2), ink);
  const auto previous = SelectObject(dc, pen);
  const auto old_icon_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
  const int d = Px(6);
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
    for (int i = -1; i <= 1; ++i)
      Ellipse(dc, x-Px(1), y+i*Px(5)-Px(1), x+Px(1)+1, y+i*Px(5)+Px(1)+1);
  } else if (item.CtlID == kGo) {
    Ellipse(dc,x-Px(7),y-Px(7),x+Px(4),y+Px(4));
    Line(dc,x+Px(2),y+Px(2),x+Px(7),y+Px(7));
  } else if (item.CtlID == kDownloads) {
    Line(dc,x,y-Px(7),x,y+Px(2));
    Line(dc,x-Px(4),y-Px(1),x,y+Px(3));
    Line(dc,x,y+Px(3),x+Px(4),y-Px(1));
    const POINT tray[] = {{x-d,y+Px(3)}, {x-d,y+Px(7)}, {x+d,y+Px(7)}, {x+d,y+Px(3)}};
    Polyline(dc,tray,ARRAYSIZE(tray));
    if (downloads_active_) {
      const auto marker = CreateSolidBrush(ink);
      const auto previous_brush = SelectObject(dc, marker);
      Ellipse(dc,x+Px(6),y-Px(9),x+Px(10),y-Px(5));
      SelectObject(dc,previous_brush);
      DeleteObject(marker);
    }
  } else if (item.CtlID == kSettings) {
    Ellipse(dc,x-Px(8),y-Px(8),x+Px(8)+1,y+Px(8)+1);
    Ellipse(dc,x-Px(2),y-Px(5),x+Px(3),y);
    Arc(dc,x-Px(5),y+Px(1),x+Px(6),y+Px(10),x+Px(5),y+Px(5),x-Px(5),y+Px(5));
  } else if (item.CtlID == kOverflow) {
    Line(dc,x-d,y-Px(2),x,y+Px(3));
    Line(dc,x,y+Px(3),x+d,y-Px(2));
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
  SelectObject(dc, old_icon_brush);
  SelectObject(dc, previous);
  DeleteObject(pen);
  if ((item.itemState & ODS_FOCUS) != 0) DrawFocusRect(dc, &item.rcItem);
}

LRESULT CALLBACK NativeShell::SurfaceProc(HWND window, UINT message, WPARAM wparam,
    LPARAM lparam, UINT_PTR, DWORD_PTR data) {
  auto* shell = reinterpret_cast<NativeShell*>(data);
  if(window==shell->suggestions_) {
    if(message==WM_LBUTTONDOWN || message==WM_LBUTTONDBLCLK) {
      const auto hit=SendMessageW(window,LB_ITEMFROMPOINT,0,lparam);
      if(!HIWORD(hit)){SendMessageW(window,LB_SETCURSEL,LOWORD(hit),0);shell->AcceptSuggestion();}
      return 0;
    }
    if(message==WM_KILLFOCUS && reinterpret_cast<HWND>(wparam)!=shell->address_)
      shell->HideSuggestions();
  }
  if (window == shell->tabs_ && !shell->high_contrast_) {
    // M0071 GENESIS: the tab strip is a drop target for links dragged out of a
    // page (WM_DROPFILES from the OLE drag CEF starts). Only the four fields
    // below are touched; the mouse wheel keeps its default handling.
    if (message == WM_MOUSEWHEEL) {
      // Horizontal scroll gestures on the strip cycle tabs like the platform
      // does; vertical wheel input is left alone.
      const int delta = GET_WHEEL_DELTA_WPARAM(wparam);
      if (GET_KEYSTATE_WPARAM(wparam) & MK_SHIFT) {
        shell->browser_.CycleTab(delta > 0);
        return 0;
      }
    }
    if (message == WM_PAINT) {
      shell->DrawTabs(window);
      return 0;
    }
    // M0088: the strip owns its whole field. The common control would otherwise
    // fill it with the system button face and the plates would sit on a light
    // band; the canvas colour is painted here so every tab's paint starts from
    // the same field.
    if (message == WM_ERASEBKGND) {
      RECT strip{};
      GetClientRect(window, &strip);
      PaintRect(reinterpret_cast<HDC>(wparam), strip,
                shell->high_contrast_ ? GetSysColor(COLOR_BTNFACE)
                                      : nort::liquid::kStripRef);
      return 1;
    }

    if (message == WM_LBUTTONDBLCLK) {
      TCHITTESTINFO hit{{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)}, 0};
      // Double click on empty strip space is the platform gesture for a new
      // tab; on a tab it stays a selection, handled by the click path.
      if (TabCtrl_HitTest(window, &hit) < 0) {
        shell->browser_.NewTab();
        return 0;
      }
    }
    if (message == WM_MBUTTONUP) {
      TCHITTESTINFO hit{{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)}, 0};
      const int middle = shell->TabIdAt(TabCtrl_HitTest(window, &hit));
      if (middle) shell->browser_.CloseTab(middle);
      return 0;
    }
    if (message == WM_RBUTTONUP) {
      TCHITTESTINFO hit{{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)}, 0};
      const int index = TabCtrl_HitTest(window, &hit);
      const int tab = shell->TabIdAt(index);
      if (tab) {
        POINT screen{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        ClientToScreen(window, &screen);
        shell->browser_.ShowTabMenu(tab, screen);
      }
      return 0;
    }
    if (message == WM_LBUTTONDOWN || message == WM_LBUTTONUP || message == WM_MOUSEMOVE ||
        message == WM_CAPTURECHANGED) {
      TCHITTESTINFO hit{{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)}, 0};
      const int index = TabCtrl_HitTest(window, &hit);
      RECT tab{};
      const bool on_close = index >= 0 && TabCtrl_GetItemRect(window, index, &tab) &&
          hit.pt.x >= tab.right - shell->Px(28);
      // M0071 GENESIS: drag-to-reorder. The threshold keeps a plain click a
      // click; the move is applied once, on release, and the manager decides
      // whether the target position changes anything.
      if (message == WM_MOUSEMOVE && shell->drag_tab_ > 0) {
        if (!shell->dragging_ &&
            (std::abs(hit.pt.x - shell->drag_origin_.x) > kTabDragThreshold ||
             std::abs(hit.pt.y - shell->drag_origin_.y) > kTabDragThreshold)) {
          shell->dragging_ = true;
          shell->rail_start_ = GetTickCount64();
          shell->drop_index_prev_ = -1;
          SetCapture(window);
        }
        if (shell->dragging_) {
          const int over = index < 0 ? static_cast<int>(TabCtrl_GetItemCount(window)) : index;
          if (over != shell->drop_index_) {
            shell->drop_index_ = over;
            InvalidateRect(window, nullptr, FALSE);
          }
        }
        return 0;
      }
      if (message == WM_CAPTURECHANGED && shell->dragging_) {
        shell->dragging_ = false;
        shell->drop_index_ = -1;
        InvalidateRect(window, nullptr, FALSE);
        return 0;
      }
      if (message == WM_LBUTTONUP && shell->drag_tab_ > 0) {
        const int dragged = std::exchange(shell->drag_tab_, -1);
        // Releasing capture that was never taken would send WM_CAPTURECHANGED
        // to the tab control itself; only the drag owns it.
        if (GetCapture() == window) ReleaseCapture();
        const bool moved = std::exchange(shell->dragging_, false);
        const int target = std::exchange(shell->drop_index_, -1);
        if (!moved) {
          // A click on a tab's body selects it; a click on its close box was
          // handled below on press.
          if (!on_close) {
            const int selected = shell->TabIdAt(index);
            if (selected) shell->browser_.SelectTab(selected);
          }
          return 0;
        }
        if (target >= 0) shell->browser_.MoveTab(dragged, target);
        InvalidateRect(window, nullptr, FALSE);
        return 0;
      }
      if (message == WM_LBUTTONDOWN && !on_close) {
        const int pressed = shell->TabIdAt(index);
        if (pressed > 0) {
          shell->drag_tab_ = pressed;
          shell->drag_origin_ = hit.pt;
          shell->drop_index_ = -1;
        }
        return 0;
      }
      if (message == WM_LBUTTONDOWN && on_close) {
        shell->pressed_close_ = index;
        return 0;
      }
      if (message == WM_LBUTTONUP && shell->pressed_close_ >= 0) {
        const int pressed = std::exchange(shell->pressed_close_, -1);
        const int tab_id = shell->TabIdAt(index);
        if (on_close && tab_id && index == pressed) shell->browser_.CloseTab(tab_id);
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

void NativeShell::ToggleFullscreen() {
  if (!window_) return;
  if (!fullscreen_) {
    window_style_ = GetWindowLongPtrW(window_, GWL_STYLE);
    GetWindowRect(window_, &window_rect_);
    MONITORINFO monitor{sizeof(monitor)};
    if (!GetMonitorInfoW(MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST), &monitor)) return;
    SetWindowLongPtrW(window_, GWL_STYLE, window_style_ & ~WS_OVERLAPPEDWINDOW);
    SetWindowPos(window_, HWND_TOP, monitor.rcMonitor.left, monitor.rcMonitor.top,
                 monitor.rcMonitor.right - monitor.rcMonitor.left,
                 monitor.rcMonitor.bottom - monitor.rcMonitor.top,
                 SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    fullscreen_ = true;
  } else {
    SetWindowLongPtrW(window_, GWL_STYLE, window_style_);
    SetWindowPos(window_, nullptr, window_rect_.left, window_rect_.top,
                 window_rect_.right - window_rect_.left,
                 window_rect_.bottom - window_rect_.top,
                 SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    fullscreen_ = false;
  }
  Layout(true);
}

void NativeShell::SetTabs(const std::vector<std::wstring>& titles, const std::vector<int>& ids,
                          const std::vector<int>& group_colors,
                          const std::vector<bool>& pinned) {
  // M0088: pinning is strip state, not text. A pinned row shows its favicon
  // only, so it stays narrow and the title never has to be decorated.
  strip_pinned_.assign(ids.size(), false);
  for (std::size_t index = 0; index < pinned.size() && index < strip_pinned_.size(); ++index)
    strip_pinned_[index] = pinned[index];
  std::erase_if(loading_tabs_, [&](const auto& entry) {
    return std::find(ids.begin(),ids.end(),entry.first)==ids.end();
  });
  group_colors_.clear();
  for (std::size_t index = 0; index < ids.size() && index < group_colors.size(); ++index) {
    if (group_colors[index] >= 0) group_colors_.emplace(ids[index], group_colors[index]);
  }
  pressed_close_ = -1;
  // A refresh that keeps the same tabs and renames one of them must not delete
  // every item, insert it again and relayout the whole window row.
  std::vector<int> colors;
  colors.reserve(ids.size());
  for (std::size_t index = 0; index < ids.size(); ++index) {
    const auto entry = group_colors_.find(ids[index]);
    colors.push_back(entry == group_colors_.end() ? -1 : entry->second);
  }
  const auto plan = nort::tabs::Plan(strip_ids_, strip_titles_, ids, titles);
  if (!plan.rebuild) {
    for (const auto index : plan.renamed) {
      strip_titles_[index] = titles[index];
      SetTabTitle(static_cast<int>(index), titles[index]);
    }
    // A group's color is painted per item, so a color change still repaints.
    if (colors != strip_colors_) {
      strip_colors_ = colors;
      InvalidateRect(tabs_, nullptr, FALSE);
    }
    return;
  }
  // M0088: what the strip showed before this refresh, so a reorder can slide
  // the rows from where they were instead of teleporting them.
  const ULONGLONG now = GetTickCount64();
  if (!strip_ids_.empty() && !nort::monochrome::ReducedMotion()) {
    motion_previous_ids_ = strip_ids_;
    motion_reorder_start_ = now;
    motion_reorder_duration_ = nort::monochrome::kMotion.reorder;
  }
  // Rows that were not here a moment ago rise in; rows that left fade out
  // where they stood.
  if (!nort::monochrome::ReducedMotion()) {
    for (const int id : ids) {
      if (std::find(strip_ids_.begin(), strip_ids_.end(), id) == strip_ids_.end()) {
        appear_start_[id] = now;
      }
    }
    for (const int id : strip_ids_) {
      if (std::find(ids.begin(), ids.end(), id) == ids.end()) {
        settle_start_[id] = now;
        settling_ids_.push_back(id);
      }
    }
  }
  strip_ids_ = ids;
  strip_colors_ = colors;
  strip_titles_.clear();
  // Rebuild the rows with painting suspended: otherwise the control repaints the
  // whole strip on the delete and again for every inserted row.
  SendMessageW(tabs_, WM_SETREDRAW, FALSE, 0);
  TabCtrl_DeleteAllItems(tabs_);
  for (int index = 0; index < static_cast<int>(titles.size()); ++index) {
    TCITEMW item{};
    item.mask = TCIF_TEXT | TCIF_PARAM;
    item.lParam = ids[static_cast<size_t>(index)];
    wchar_t empty[] = L"";
    item.pszText = empty;
    SendMessageW(tabs_, TCM_INSERTITEMW, index, reinterpret_cast<LPARAM>(&item));
    strip_titles_.push_back(titles[index]);
    SetTabTitle(index, titles[index]);
  }
  SendMessageW(tabs_, WM_SETREDRAW, TRUE, 0);
  InvalidateRect(tabs_, nullptr, FALSE);
  Layout();
  // M0088: the rows that just appeared, left or moved start their transition
  // now, and the clock stops on its own when they have all settled.
  TickMotion();
}

void NativeShell::SetTabTitle(int index, const std::wstring& title) {
  if (index >= 0 && static_cast<std::size_t>(index) < strip_titles_.size()) {
    strip_titles_[index] = title;
  }
  auto label = title.substr(0, 256);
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

void NativeShell::SetTabTitleFor(int id, const std::wstring& title) {
  for (int index = 0; index < TabCtrl_GetItemCount(tabs_); ++index) {
    if (TabIdAt(index) != id) continue;
    if (static_cast<std::size_t>(index) < strip_titles_.size() &&
        strip_titles_[index] == title) {
      return;
    }
    SetTabTitle(index, title);
    return;
  }
}

void NativeShell::SetTabIcon(int id, HICON icon) {
  auto old = site_icons_.find(id);
  if (old != site_icons_.end()) {
    DestroyIcon(old->second);
    site_icons_.erase(old);
  }
  if (icon) {
    if (!window_) { DestroyIcon(icon); return; }
    site_icons_.emplace(id, icon);
  }
  if (!tabs_ || !window_) return;
  // Only the row that owns the icon needs to paint again.
  for (int index = 0; index < TabCtrl_GetItemCount(tabs_); ++index) {
    if (TabIdAt(index) != id) continue;
    RECT row{};
    if (TabCtrl_GetItemRect(tabs_, index, &row)) {
      InvalidateRect(tabs_, &row, FALSE);
      return;
    }
    break;
  }
  InvalidateRect(tabs_, nullptr, FALSE);
}

void NativeShell::SetSelectedTab(int index) {
  // M0088: the plate travels to the tab the user picked. The selection itself is
  // applied immediately; only the plate's position is animated.
  {
    const int next = TabIdAt(index);
    if (next && next != lift_to_ && !nort::monochrome::ReducedMotion()) {
      lift_from_ = lift_to_ > 0 ? lift_to_ : -1;
      lift_to_ = next;
      lift_start_ = GetTickCount64();
      lift_duration_ = nort::monochrome::kMotion.lift;
    } else if (next) {
      lift_to_ = next;
      lift_from_ = -1;
      lift_duration_ = 0;
    }
  }
  if (TabCtrl_GetCurSel(tabs_) != index) {
    TabCtrl_SetCurSel(tabs_, index);
    InvalidateRect(tabs_, nullptr, FALSE);
  }
  if(const auto arrows=FindWindowExW(tabs_,nullptr,UPDOWN_CLASSW,nullptr))ShowWindow(arrows,SW_HIDE);
}

void NativeShell::FocusAddress() {
  HideSuggestions();
  SetFocus(address_);
  SendMessageW(address_, EM_SETSEL, 0, -1);
}

void NativeShell::SetAddress(const std::wstring& address, bool force) {
  // The same address arrives with several events (address, loading, title).
  // Re-setting it on the edit control clears its selection and scroll state.
  const auto next = address.substr(0, kMaxAddressLength + 1);
  const bool unchanged = next == committed_address_;
  committed_address_ = next;
  if (address_edited_ && !force) return;
  if (unchanged && !force) return;
  HideSuggestions();
  setting_address_=true;
  SetWindowTextW(address_, address.c_str());
  setting_address_=false;
  address_edited_ = false;
  const RECT field = AddressBounds();
  InvalidateRect(window_, &field, FALSE);
}

void NativeShell::SetHistory(bool can_go_back, bool can_go_forward) {
  if (can_go_back_ != can_go_back) {
    can_go_back_ = can_go_back;
    EnableWindow(back_, can_go_back);
  }
  if (can_go_forward_ != can_go_forward) {
    can_go_forward_ = can_go_forward;
    EnableWindow(forward_, can_go_forward);
  }
}

void NativeShell::SetWindowTitle(const std::wstring& text) {
  if (window_) SetWindowTextW(window_, text.c_str());
}

void NativeShell::SetStatus(const std::wstring& status) {
  const auto title = status.empty() ? std::wstring(kWindowTitle)
                                    : std::wstring(kWindowTitle) + L" | " + status;
  // Navigation and focus events repeat the same status; WM_SETTEXT would redraw
  // the caption every time.
  if (title == status_title_) return;
  status_title_ = title;
  SetWindowTextW(window_, title.c_str());
}

void NativeShell::SubmitAddress() {
  if(AcceptSuggestion())return;
  HideSuggestions();
  std::array<wchar_t, kMaxAddressLength + 1> buffer{};
  const auto length = GetWindowTextW(address_, buffer.data(), static_cast<int>(buffer.size()));
  address_edited_ = false;
  browser_.Navigate(std::wstring(buffer.data(), length));
}

void NativeShell::HideSuggestions() {
  if(window_)KillTimer(window_,kSuggestionTimer);
  suggestions_allowed_=false;
  if(suggestions_)ShowWindow(suggestions_,SW_HIDE);
  suggestion_rows_.clear();
}

void NativeShell::ScheduleSuggestions() {
  HideSuggestions();
  const int length=GetWindowTextLengthW(address_);
  if(GetFocus()==address_ && length>=2 && length<=512) {
    suggestions_allowed_=SetTimer(window_,kSuggestionTimer,150,nullptr)!=0;
  }
}

void NativeShell::SetSuggestions(const std::wstring& query,std::vector<Suggestion> rows) {
  std::array<wchar_t,513> current{};
  GetWindowTextW(address_,current.data(),static_cast<int>(current.size()));
  if(!suggestions_allowed_ || GetFocus()!=address_ || !address_edited_ || query!=current.data())return;
  if(rows.empty()){HideSuggestions();return;}
  rows.resize(std::min<std::size_t>(8,rows.size()));
  suggestion_rows_=std::move(rows);
  SendMessageW(suggestions_,WM_SETREDRAW,FALSE,0);
  SendMessageW(suggestions_,LB_RESETCONTENT,0,0);
  SendMessageW(suggestions_,LB_SETITEMHEIGHT,0,Px(32));
  for(const auto& row:suggestion_rows_) {
    const auto label=row.title.empty() ? row.url : row.title+L" — "+row.url;
    SendMessageW(suggestions_,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
  }
  SendMessageW(suggestions_,LB_SETCURSEL,static_cast<WPARAM>(-1),0);
  SendMessageW(suggestions_,WM_SETREDRAW,TRUE,0);
  const RECT field=AddressBounds(), content=ContentBounds();RECT client{};GetClientRect(window_,&client);
  const int height=std::min<int>(Px(32)*static_cast<int>(suggestion_rows_.size())+2,
                                 client.bottom-content.top);
  if(height<Px(32)){HideSuggestions();return;}
  // Typing at speed rebuilds the rows constantly; only move the popup when its
  // geometry actually changed, and otherwise just let the new rows paint.
  RECT target{field.left,content.top,field.left+(field.right-field.left),content.top+height};
  RECT shown{};
  const bool placed=GetWindowRect(suggestions_,&shown)!=0 &&
      MapWindowPoints(HWND_DESKTOP,window_,reinterpret_cast<POINT*>(&shown),2)!=0;
  if(IsWindowVisible(suggestions_) && placed && EqualRect(&shown,&target)) {
    InvalidateRect(suggestions_,nullptr,FALSE);
    return;
  }
  SetWindowPos(suggestions_,HWND_TOP,target.left,target.top,target.right-target.left,
               target.bottom-target.top,SWP_NOACTIVATE | SWP_SHOWWINDOW);
  InvalidateRect(suggestions_,nullptr,FALSE);
}

bool NativeShell::AcceptSuggestion() {
  if(!suggestions_ || !IsWindowVisible(suggestions_))return false;
  const auto index=SendMessageW(suggestions_,LB_GETCURSEL,0,0);
  if(index<0 || static_cast<std::size_t>(index)>=suggestion_rows_.size())return false;
  const auto url=suggestion_rows_[static_cast<std::size_t>(index)].url;
  HideSuggestions();
  setting_address_=true;SetWindowTextW(address_,url.c_str());setting_address_=false;
  SetFocus(address_);address_edited_=false;
  browser_.Navigate(url);
  return true;
}

void NativeShell::NavigationDiagnostic(unsigned stage, bool home_ready, bool frame_valid) {
  if (!GetEnvironmentVariableW(L"NORT_TEST_STORAGE_ROOT", nullptr, 0)) return;
  // A scalar window property avoids diagnostic files, URL logging and IPC bridges.
  // External changes to this property cannot affect the application: it is write-only here.
  const auto flags = (stage & 255u) | (home_ready ? 256u : 0u) | (frame_valid ? 512u : 0u);
  SetPropW(window_, L"NORT.TestNavigation", reinterpret_cast<HANDLE>(static_cast<UINT_PTR>(flags + 1)));
}

void NativeShell::PostTabClose(int browser_id) {
  PostMessageW(window_, kFinishTabCloseMessage, browser_id, 0);
}

void NativeShell::PostWindowCloseContinuation() {
  PostMessageW(window_, kContinueWindowCloseMessage, 0, 0);
}

void NativeShell::PostRestoreWarm() { PostMessageW(window_,WM_APP+6,0,0); }

void NativeShell::PostDestroyShell() {
  PostMessageW(window_, kDestroyShellMessage, 0, 0);
}

void NativeShell::PostAddressFocus() {
  PostMessageW(window_, kAddressFocusMessage, 0, 0);
}

bool NativeShell::PostShortcut(int key, bool control, bool shift, bool alt, bool repeat) {
  if (!control || alt) return false;
  int shortcut;
  if (key == 'L' && !shift) shortcut = kLocation;
  else if (key == 'J' && !shift) shortcut = kShowDownloads;
  else if (const auto page = nort::atlas::PageShortcut(key, control, shift, alt);
           page && (*page == nort::atlas::PageCommand::ZoomIn ||
                    *page == nort::atlas::PageCommand::ZoomOut ||
                    *page == nort::atlas::PageCommand::ZoomReset)) {
    // Zoom is shell state: with focus inside Chromium the page would otherwise
    // swallow the chord. Find, Print and Save stay with the page.
    shortcut = *page == nort::atlas::PageCommand::ZoomIn ? kZoomIn
             : *page == nort::atlas::PageCommand::ZoomOut ? kZoomOut : kZoomReset;
  } else if (key == 'N' && !shift) {
    shortcut = kNewWindow;
  } else {
    const auto command = nort::atlas::TabShortcut(key, control, shift, alt);
    if (!command) return false;
    switch (*command) {
      case nort::atlas::TabCommand::NewTab: shortcut = kOpen; break;
      case nort::atlas::TabCommand::CloseTab: shortcut = kClose; break;
      case nort::atlas::TabCommand::NextTab: shortcut = kNext; break;
      case nort::atlas::TabCommand::PreviousTab: shortcut = kPrevious; break;
      case nort::atlas::TabCommand::ReopenClosed: shortcut = kReopen; break;
      case nort::atlas::TabCommand::SearchTabs: shortcut = kTabSearch; break;
      case nort::atlas::TabCommand::CommandCenter: shortcut = kCommandCenter; break;
      default: return false;
    }
  }
  if (!repeat || shortcut == kNext || shortcut == kPrevious ||
      shortcut == kZoomIn || shortcut == kZoomOut) {
    PostMessageW(window_, kShortcutMessage, shortcut, 0);
  }
  return true;
}

LRESULT CALLBACK NativeShell::MessageHook(int code, WPARAM wparam, LPARAM lparam) {
  if (code == HC_ACTION && wparam == PM_REMOVE && active_shell) {
    auto* message = reinterpret_cast<MSG*>(lparam);
    const auto window = active_shell->Window();
    if (message->message == WM_KEYDOWN) {
      // Compute the (relatively expensive) ancestor test once per keystroke
      // instead of up to three times, and skip the remaining chords as soon as
      // one consumes the message (message becomes WM_NULL), preserving the
      // original short-circuit order exactly.
      // A window that is not active (a background NORT window, a probe driving
      // it, or a dialog) must never consume a keystroke: the chord belongs to
      // whoever owns the input focus.
      const bool in_shell = GetActiveWindow() == window &&
          (message->hwnd == window || IsChild(window, message->hwnd));
      if (message->wParam == VK_TAB &&
          GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_MENU) >= 0 &&
          active_shell->AdvanceToolbarFocus(message->hwnd, GetKeyState(VK_SHIFT) < 0)) {
        message->message = WM_NULL;
      } else if (message->wParam == VK_HOME &&
          GetKeyState(VK_MENU) < 0 && GetKeyState(VK_CONTROL) >= 0 && in_shell) {
        message->message = WM_NULL;
        PostMessageW(window, kShortcutMessage, kHome, 0);
      } else if (message->wParam == VK_F11 && in_shell) {
        message->message = WM_NULL;
        PostMessageW(window, kShortcutMessage, kFullscreen, 0);
      } else if (in_shell &&
          active_shell->PostShortcut(static_cast<int>(message->wParam),
              GetKeyState(VK_CONTROL) < 0, GetKeyState(VK_SHIFT) < 0,
              GetKeyState(VK_MENU) < 0, (message->lParam & (1LL << 30)) != 0)) {
        message->message = WM_NULL;
      }
    }
  }
  return CallNextHookEx(nullptr, code, wparam, lparam);
}

void NativeShell::Destroy() {
  if (window_) {
    DestroyWindow(window_);
  }
}

bool NativeShell::AdvanceToolbarFocus(HWND current, bool backwards) {
  const std::array<HWND, 11> controls{tabs_, new_tab_, overflow_, back_, forward_,
                                     reload_, go_, address_, favorite_, downloads_, settings_};
  // The menu button is last before returning keyboard input to the document.
  if (current == library_) {
    if (!backwards) { browser_.FocusContent(); return true; }
    SetFocus(settings_);
    return true;
  }
  auto it = std::find(controls.begin(), controls.end(), current);
  if (it == controls.end()) return false;
  int index = static_cast<int>(it - controls.begin());
  for (;;) {
    index += backwards ? -1 : 1;
    if (index < 0) { browser_.FocusContent(); break; }
    if (index >= static_cast<int>(controls.size())) { SetFocus(library_); break; }
    HWND next = controls[index];
    if (IsWindowVisible(next) && IsWindowEnabled(next)) { SetFocus(next); break; }
  }
  return true;
}

LRESULT CALLBACK NativeShell::AddressProc(HWND window, UINT message, WPARAM wparam,
                                          LPARAM lparam) {
  auto* shell = reinterpret_cast<NativeShell*>(GetWindowLongPtrW(window, GWLP_USERDATA));
  if(message==WM_KEYDOWN && IsWindowVisible(shell->suggestions_)) {
    if(wparam==VK_UP || wparam==VK_DOWN) {
      const int count=static_cast<int>(shell->suggestion_rows_.size());
      const int selected=static_cast<int>(SendMessageW(shell->suggestions_,LB_GETCURSEL,0,0));
      if(count)SendMessageW(shell->suggestions_,LB_SETCURSEL,
          selected<0 ? (wparam==VK_DOWN ? 0 : count-1) : (selected+(wparam==VK_DOWN ? 1 : count-1))%count,0);
      return 0;
    }
  }
  if(message==WM_KEYDOWN && wparam==VK_ESCAPE){shell->HideSuggestions();return 0;}
  if(message==WM_CHAR && wparam==VK_ESCAPE)return 0;
  if(message==WM_KILLFOCUS && reinterpret_cast<HWND>(wparam)!=shell->suggestions_)
    shell->HideSuggestions();
  if ((message == WM_PAINT || message == WM_PRINTCLIENT) && !shell->high_contrast_ &&
      shell->field_brush_ && GetFocus() != window && GetWindowTextLengthW(window) == 0) {
    PAINTSTRUCT paint{};
    HDC dc = message == WM_PAINT ? BeginPaint(window, &paint) : reinterpret_cast<HDC>(wparam);
    if (dc) {
      const int saved = SaveDC(dc);
      RECT bounds{};
      GetClientRect(window, &bounds);
      FillRect(dc, &bounds, shell->field_brush_);
      const auto font = SendMessageW(window, WM_GETFONT, 0, 0);
      if (font) SelectObject(dc, reinterpret_cast<HFONT>(font));
      const auto margins = SendMessageW(window, EM_GETMARGINS, 0, 0);
      bounds.left += LOWORD(margins);
      bounds.right -= HIWORD(margins);
      SetTextColor(dc, kMuted);
      SetBkMode(dc, TRANSPARENT);
      DrawTextW(dc, AddressPrompt(), -1, &bounds,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
      RestoreDC(dc, saved);
    }
    if (message == WM_PAINT) EndPaint(window, &paint);
    return 0;
  }
  if (message == WM_CHAR && wparam == VK_RETURN) {
    shell->SubmitAddress();
    return 0;
  }
  if (message == WM_SETFOCUS || message == WM_KILLFOCUS) {
    const RECT field = shell->AddressBounds();
    InvalidateRect(shell->window_, &field, FALSE);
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
    case WM_TIMER:
      // M0088: the strip's own clock. It runs only while something moves and
      // stops itself the moment the picture has settled.
      if (wparam == kMotionTimer) {
        TickMotion();
        return 0;
      }
      if(wparam==kSuggestionTimer) {
        KillTimer(window_,kSuggestionTimer);
        if(suggestions_allowed_ && GetFocus()==address_) {
          std::array<wchar_t,513> query{};
          GetWindowTextW(address_,query.data(),static_cast<int>(query.size()));
          browser_.SuggestAddress(query.data());
        }
        return 0;
      }
      break;
    case WM_ACTIVATE:
      if(LOWORD(wparam)==WA_INACTIVE)HideSuggestions();
      break;
    case WM_SETFOCUS:
      // A window that regains activation hands the keyboard back to the page;
      // the toolbar only keeps it when the user put it there.
      if (browser_.OwnsContentFocus()) browser_.FocusContent();
      return 0;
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
      Layout(true);  // Metrics changed with the scale, even at equal pixel size.
      return 0;
    }
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
    case WM_THEMECHANGED:
      UpdateTheme();
      break;
    case WM_DWMCOMPOSITIONCHANGED:
      nort::liquid::ApplyMainWindow(window_);
      RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
      return 0;
    case WM_ERASEBKGND:
      if (!high_contrast_) return 1;
      break;
    case WM_PAINT: {
      PAINTSTRUCT paint{};
      const auto dc = BeginPaint(window_, &paint);
      RECT toolbar = ContentBounds();
      toolbar.bottom = toolbar.top;
      toolbar.top = 0;
      // The strip's band is its own surface: the plate must be the only raised
      // element in it, and it can only be raised over a flatter field.
      if (high_contrast_) {
        PaintRect(dc, toolbar, GetSysColor(COLOR_BTNFACE));
      } else {
        // The chrome fades into the canvas at its lower edge, so the page reads
        // as a continuous plane behind a floating pane of glass.
        PaintChrome(dc, toolbar, dpi_);
        // M0088: the tab strip is its own shelf, and the band is painted here
        // only for the margin the tab control does not cover. The control's own
        // paint owns its rectangle; painting over it here would be overwritten.
        RECT strip_band{0, 0, toolbar.right, Px(kTabRowHeight)};
        PaintRect(dc, strip_band, nort::liquid::kStripRef);
        RECT strip_hair{0, Px(kTabRowHeight) - 1, toolbar.right, Px(kTabRowHeight)};
        PaintRect(dc, strip_hair, nort::liquid::kHairlineRef);
        const auto icon = reinterpret_cast<HICON>(GetClassLongPtrW(window_, GCLP_HICONSM));
        if (icon) DrawIconEx(dc, Px(10), Px(9), icon, Px(20), Px(20), 0, nullptr, DI_NORMAL);
        // M0088: the field is the one control that is always present. It is
        // drawn from the shared material, so it cannot drift from the buttons.
        const RECT field = AddressBounds();
        POINT cursor{};
        GetCursorPos(&cursor);
        ScreenToClient(window_, &cursor);
        const bool over_field = PtInRect(&field, cursor) != FALSE;
        const bool focused = GetFocus() == address_;
        nort::monochrome::ControlState field_state;
        field_state.role = nort::monochrome::ControlRole::Field;
        field_state.hover = over_field;
        field_state.focused = focused;
        nort::liquid::PaintSurface(
            dc, field, nort::monochrome::FieldSurface(focused, over_field, Px(1)));
        if (focused) {
          nort::liquid::PaintFocusGlow(
              dc, field,
              static_cast<float>(nort::monochrome::ControlRadius(
                  nort::monochrome::ControlRole::Field, Px(1))),
              0.4f);
        }
        PaintTransport(dc, field);
        if (loading_) {
          const RECT line{Px(12), toolbar.bottom - Px(2), toolbar.right - Px(12),
                          toolbar.bottom};
          nort::liquid::PaintDivider(dc, line, nort::liquid::kAccentSoft);
        }
      }
      EndPaint(window_, &paint);
      return 0;
    }
    case WM_CTLCOLOREDIT:
      if (!high_contrast_ && field_brush_ && reinterpret_cast<HWND>(lparam) == address_) {
        const auto dc = reinterpret_cast<HDC>(wparam);
        SetTextColor(dc, kText);
        SetBkColor(dc, nort::liquid::kCrystalRef);
        return reinterpret_cast<LRESULT>(field_brush_);
      }
      break;
    case WM_CTLCOLORLISTBOX:
      if(reinterpret_cast<HWND>(lparam)==suggestions_ && !high_contrast_) {
        const auto dc=reinterpret_cast<HDC>(wparam);SetTextColor(dc,kText);SetBkColor(dc,kSurface);
        return reinterpret_cast<LRESULT>(field_brush_);
      }
      break;
    case WM_DRAWITEM:
      if(const auto* item=reinterpret_cast<const DRAWITEMSTRUCT*>(lparam);
         item && item->CtlID==kSuggestions && item->itemID!=static_cast<UINT>(-1)) {
        const int saved=SaveDC(item->hDC);
        const bool selected=(item->itemState & ODS_SELECTED)!=0;
        const auto background=high_contrast_ ? GetSysColor(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW) : (selected ? kElevated : kSurface);
        const auto ink=high_contrast_ ? GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT) : kText;
        PaintRect(item->hDC,item->rcItem,background);SetTextColor(item->hDC,ink);SetBkMode(item->hDC,TRANSPARENT);
        if(font_)SelectObject(item->hDC,font_);
        const auto size=SendMessageW(suggestions_,LB_GETTEXTLEN,item->itemID,0);
        if(size>=0 && size<16384) {
          std::wstring text(static_cast<std::size_t>(size)+1,L'\0');
          SendMessageW(suggestions_,LB_GETTEXT,item->itemID,reinterpret_cast<LPARAM>(text.data()));
          RECT bounds=item->rcItem;bounds.left+=Px(12);bounds.right-=Px(12);
          DrawTextW(item->hDC,text.c_str(),-1,&bounds,DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        }
        RestoreDC(item->hDC,saved);
        return TRUE;
      }
      if (const auto* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lparam);
          item && item->CtlType == ODT_BUTTON) {
        DrawButton(*item);
        return TRUE;
      }
      break;
    case WM_SIZE:
      if (address_) Layout();
      return 0;
    case WM_MOVE:
      UpdateVeil(window_, veil_, dpi_);
      return 0;
    case WM_WINDOWPOSCHANGED:
      UpdateVeil(window_, veil_, dpi_);
      // DefWindowProc synthesizes WM_SIZE/WM_MOVE from this notification.
      // Swallowing it leaves child controls and CEF at the old client size.
      break;
    case WM_SHOWWINDOW:
      UpdateVeil(window_, veil_, dpi_);
      return 0;
    case WM_GETMINMAXINFO:
      reinterpret_cast<MINMAXINFO*>(lparam)->ptMinTrackSize = {Px(424), Px(265)};
      return 0;
    case WM_COMMAND:
      if (LOWORD(wparam) == kAddress && HIWORD(wparam) == EN_CHANGE && !setting_address_) {
        address_edited_ = true;
        ScheduleSuggestions();
        const RECT field = AddressBounds();
        InvalidateRect(window_, &field, FALSE);
        return 0;
      }
      if(LOWORD(wparam)==kSuggestions && HIWORD(wparam)==LBN_SELCHANGE){AcceptSuggestion();return 0;}
      if (HIWORD(wparam) == BN_CLICKED && lparam != 0) {
        switch (LOWORD(wparam)) {
          case kBack: browser_.Back(); return 0;
          case kForward: browser_.Forward(); return 0;
          case kReload: browser_.Reload(); return 0;
          case kGo: SubmitAddress(); return 0;
          case kNewTab: browser_.NewTab(); return 0;
          case kFavorite: browser_.ToggleFavorite(); return 0;
          case kLibrary: browser_.OpenLibrary(); return 0;
          case kDownloads: browser_.OpenDownloads(); return 0;
          case kSettings: browser_.OpenSettings(); return 0;
          case kOverflow: ShowTabList(); return 0;
        }
      }
      break;
    case WM_NOTIFY:
      if (auto* tip = reinterpret_cast<NMTTDISPINFOW*>(lparam);
          tip && tip->hdr.hwndFrom == tips_ && tip->hdr.code == TTN_GETDISPINFOW) {
        const auto target = reinterpret_cast<HWND>(tip->hdr.idFrom);
        if (target == new_tab_) lstrcpynW(tip->szText, NortText(L"New tab (Ctrl+T)", L"Nueva pesta\u00f1a (Ctrl+T)"), ARRAYSIZE(tip->szText));
        else GetWindowTextW(target, tip->szText, ARRAYSIZE(tip->szText));
        tip->lpszText = tip->szText;
        return 0;
      }
      if (const auto* notification = reinterpret_cast<const NMHDR*>(lparam);
          notification && notification->hwndFrom == tabs_ && notification->code == TCN_SELCHANGE) {
        const int tab = TabIdAt(TabCtrl_GetCurSel(tabs_));
        if (tab) browser_.SelectTab(tab);
        return 0;
      }
      break;
    case WM_APP+6:
      browser_.RestoreIdle();
      return 0;
    case kShortcutMessage:
      switch (wparam) {
        case kOpen: browser_.NewTab(); return 0;
        case kLocation: FocusAddress(); return 0;
        case kShowDownloads: browser_.OpenDownloads(); return 0;
        case kClose: browser_.CloseActiveTab(); return 0;
        case kNext: browser_.CycleTab(false); return 0;
        case kPrevious: browser_.CycleTab(true); return 0;
        case kReopen: browser_.ReopenClosedTab(); return 0;
        case kTabSearch: browser_.SearchTabs(); return 0;
        case kCommandCenter: browser_.CommandCenter(); return 0;
        case kFullscreen: ToggleFullscreen(); return 0;
        case kHome: browser_.OpenHome(); return 0;
        case kZoomIn: browser_.ZoomIn(); return 0;
        case kZoomOut: browser_.ZoomOut(); return 0;
        case kZoomReset: browser_.ZoomReset(); return 0;
        case kNewWindow:
          // Same process, same profile, same command authority: the window is
          // requested, not created here.
          PostMessageW(window_, kNewWindowMessage, 0, 0);
          return 0;
      }
      return 0;
    case kNewWindowMessage:
      if (!kEnableMultiWindow) {
        SetStatus(NortText(L"New windows are not available yet.", L"Las ventanas nuevas no estan disponibles aun."));
        return 0;
      }
      browser_.NewWindow();
      return 0;
    case kFinishTabCloseMessage:
      browser_.FinishTabClose(static_cast<int>(wparam));
      return 0;
    case kContinueWindowCloseMessage:
      browser_.ContinueWindowClose();
      return 0;
    case kDestroyShellMessage:
      // Deferred so CEF finishes tearing down each Chrome child window before the
      // shell (and its remaining children) is destroyed.
      browser_.FinishShellDestroy();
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
      for (const auto& site : site_icons_) DestroyIcon(site.second);
      site_icons_.clear();
      if (font_) DeleteObject(font_);
      if (field_brush_) DeleteObject(field_brush_);
      return DefWindowProcW(window, message, wparam, lparam);
    }
  }
  return DefWindowProcW(window_, message, wparam, lparam);
}
