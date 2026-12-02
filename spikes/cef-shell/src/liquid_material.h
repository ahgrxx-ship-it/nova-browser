#pragma once

// Native material integration for NORT Liquid.
//
// Mica on the long-lived main window, Acrylic on transient flyouts (menus and
// panels), rounded system corners and a dark caption. This is the only place
// that talks to DWM. Everything degrades to a solid Slate surface when the
// compositor or the OS version cannot provide the material.

#include <windows.h>

namespace nort::liquid {

// Applies the main-window material. Safe to call more than once and after a
// theme or DPI change. Returns true when a system backdrop was accepted.
bool ApplyMainWindow(HWND window);

// Applies the flyout material (Acrylic blur-behind plus rounded corners).
// `window` must be a top-level popup without a caption for best results.
bool ApplyFlyout(HWND window);

// Re-applies material after WM_SETTINGCHANGE / WM_DWMCOMPOSITIONCHANGED.
void RefreshMaterial(HWND window);

// Resets a flyout to an opaque surface (used when it is re-shown while the
// system has blur disabled, e.g. Battery Saver).
void ClearFlyoutMaterial(HWND window);

// True when Windows accessibility asks for solid, high-contrast surfaces.
bool HighContrast();

// True when the system compositor is available and DWM is running.
bool CompositionAvailable();

}  // namespace nort::liquid
