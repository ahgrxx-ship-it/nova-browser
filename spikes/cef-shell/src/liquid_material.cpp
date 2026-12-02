#include "liquid_material.h"

#include "liquid_tokens.h"

#include <dwmapi.h>

#include <cstdint>

namespace nort::liquid {
namespace {

constexpr DWORD kUseImmersiveDarkMode = 20;
constexpr DWORD kWindowCornerPreference = 33;
constexpr DWORD kBorderColor = 34;
constexpr DWORD kCaptionColor = 35;
constexpr DWORD kTextColor = 36;
constexpr DWORD kSystemBackdropType = 38;

constexpr int kCornerRound = 2;
constexpr int kBackdropMainWindow = 2;     // DWMSBT_MAINWINDOW (Mica)
constexpr int kBackdropTransient = 3;      // DWMSBT_TRANSIENTWINDOW (Acrylic)

bool TrySet(HWND window, DWORD attribute, const void* value, DWORD size) {
  return SUCCEEDED(DwmSetWindowAttribute(window, attribute, value, size));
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
  int backdrop = kBackdropTransient;
  return TrySet(window, kSystemBackdropType, &backdrop, sizeof(backdrop));
}

void ClearFlyoutMaterial(HWND window) {
  if (!window) return;
  int none = 1;
  TrySet(window, kSystemBackdropType, &none, sizeof(none));
}

void RefreshMaterial(HWND window) {
  if (!window) return;
  if ((GetWindowLongPtrW(window, GWL_STYLE) & WS_CHILD) != 0) return;
  ApplyMainWindow(window);
}

}  // namespace nort::liquid
