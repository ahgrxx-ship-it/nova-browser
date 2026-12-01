#include "liquid_material.h"

#include "liquid_tokens.h"

#include <dwmapi.h>

#include <cstdint>

namespace nort::liquid {
namespace {

// Documented DWM attributes that older SDK headers may not declare.
constexpr DWORD kUseImmersiveDarkMode = 20;
constexpr DWORD kWindowCornerPreference = 33;
constexpr DWORD kBorderColor = 34;
constexpr DWORD kCaptionColor = 35;
constexpr DWORD kTextColor = 36;
constexpr DWORD kSystemBackdropType = 38;

constexpr int kCornerRound = 2;
constexpr int kBackdropMainWindow = 2;     // DWMSBT_MAINWINDOW (Mica)
constexpr int kBackdropTransient = 3;      // DWMSBT_TRANSIENTWINDOW (Acrylic)

// Undocumented-but-stable user32 composition attribute used for Acrylic on
// Windows 10/11 popups where the system backdrop attribute is unavailable.
constexpr int kWcaAccentPolicy = 19;
constexpr int kAccentEnableAcrylicBlurBehind = 4;
constexpr int kAccentEnableBlurBehind = 3;

struct AccentPolicy {
  int state;
  int flags;
  int gradient_color;
  int animation_id;
};

struct CompositionAttribData {
  int attribute;
  void* data;
  size_t size;
};

using SetWindowCompositionAttributeFn = BOOL(WINAPI*)(HWND, CompositionAttribData*);

SetWindowCompositionAttributeFn CompositionSetter() {
  static const auto setter = [] {
    const auto user32 = GetModuleHandleW(L"user32.dll");
    return user32 ? reinterpret_cast<SetWindowCompositionAttributeFn>(
                        GetProcAddress(user32, "SetWindowCompositionAttribute"))
                  : nullptr;
  }();
  return setter;
}

bool TrySet(HWND window, DWORD attribute, const void* value, DWORD size) {
  return SUCCEEDED(DwmSetWindowAttribute(window, attribute, value, size));
}

// 0xAABBGGRR as expected by the accent policy.
constexpr int MinimalArgb(const D2D1_COLOR_F& color, int alpha) {
  const auto channel = [](float value) {
    const auto scaled = static_cast<int>(value * 255.0f + 0.5f);
    return scaled < 0 ? 0 : scaled > 255 ? 255 : scaled;
  };
  const int r = channel(color.r), g = channel(color.g), b = channel(color.b);
  return (alpha << 24) | (b << 16) | (g << 8) | r;
}

}  // namespace

bool HighContrast() {
  HIGHCONTRASTW contrast{sizeof(HIGHCONTRASTW), 0, nullptr};
  return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
         (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
}

bool CompositionAvailable() {
  BOOL composition = FALSE;
  return SUCCEEDED(DwmIsCompositionEnabled(&composition)) && composition;
}

bool ApplyMainWindow(HWND window) {
  if (!window) return false;
  const BOOL dark = HighContrast() ? FALSE : TRUE;
  TrySet(window, kUseImmersiveDarkMode, &dark, sizeof(dark));
  int corner = kCornerRound;
  TrySet(window, kWindowCornerPreference, &corner, sizeof(corner));
  const COLORREF border = HighContrast() ? DWMWA_COLOR_DEFAULT : RGB(52, 57, 74);
  TrySet(window, kBorderColor, &border, sizeof(border));
  const COLORREF caption = HighContrast() ? DWMWA_COLOR_DEFAULT : kCanvasRef;
  TrySet(window, kCaptionColor, &caption, sizeof(caption));
  const COLORREF ink = HighContrast() ? DWMWA_COLOR_DEFAULT : kTextRef;
  TrySet(window, kTextColor, &ink, sizeof(ink));
  if (HighContrast() || !GlassEnabled() || !CompositionAvailable()) {
    int none = 1;  // DWMSBT_NONE
    TrySet(window, kSystemBackdropType, &none, sizeof(none));
    return false;
  }
  int backdrop = kBackdropMainWindow;
  return TrySet(window, kSystemBackdropType, &backdrop, sizeof(backdrop));
}

bool ApplyFlyout(HWND window) {
  if (!window) return false;
  const BOOL dark = HighContrast() ? FALSE : TRUE;
  TrySet(window, kUseImmersiveDarkMode, &dark, sizeof(dark));
  int corner = kCornerRound;
  TrySet(window, kWindowCornerPreference, &corner, sizeof(corner));
  const COLORREF border = HighContrast() ? DWMWA_COLOR_DEFAULT : RGB(52, 57, 74);
  TrySet(window, kBorderColor, &border, sizeof(border));
  if (HighContrast() || !GlassEnabled() || !CompositionAvailable()) {
    ClearFlyoutMaterial(window);
    return false;
  }
  const auto setter = CompositionSetter();
  if (setter) {
    AccentPolicy policy{};
    policy.state = kAccentEnableAcrylicBlurBehind;
    policy.flags = 2;
    policy.gradient_color = MinimalArgb(kCrystal, 0xE4);
    CompositionAttribData data{kWcaAccentPolicy, &policy, sizeof(policy)};
    if (setter(window, &data)) return true;
  }
  int backdrop = kBackdropTransient;
  return TrySet(window, kSystemBackdropType, &backdrop, sizeof(backdrop));
}

void ClearFlyoutMaterial(HWND window) {
  if (!window) return;
  int none = 1;
  TrySet(window, kSystemBackdropType, &none, sizeof(none));
  if (const auto setter = CompositionSetter()) {
    AccentPolicy policy{};
    policy.state = 0;  // ACCENT_DISABLED
    CompositionAttribData data{kWcaAccentPolicy, &policy, sizeof(policy)};
    setter(window, &data);
  }
}

void RefreshMaterial(HWND window) {
  if (!window) return;
  if ((GetWindowLongPtrW(window, GWL_STYLE) & WS_CHILD) != 0) return;
  ApplyMainWindow(window);
}

}  // namespace nort::liquid
