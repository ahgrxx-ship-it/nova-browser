#pragma once

// Direct2D painting primitives for NORT Liquid surfaces.
//
// Everything here draws through an HDC so it composes with the existing
// owner-drawn Win32 controls. Colours may carry alpha: D2D blends them over
// whatever the control already painted, which is how the crystal layers get
// their depth without a second composition surface.
//
// Repaint policy: these helpers are called from WM_PAINT / WM_DRAWITEM only.
// No timers, no animations, no per-frame blur.

#include <d2d1.h>
#include <windows.h>

namespace nort::liquid {

struct SurfaceStyle {
  D2D1_COLOR_F top = {0, 0, 0, 1};
  D2D1_COLOR_F bottom = {0, 0, 0, 1};
  D2D1_COLOR_F border = {1, 1, 1, 0.08f};
  D2D1_COLOR_F sheen = {1, 1, 1, 0.0f};
  float radius = 12.0f;
  float border_width = 1.0f;
  // A second, brighter border drawn one pixel inside the top edge. This is the
  // "light entering glass" cue and it is static.
  bool inner_highlight = true;
};

// Filled rounded rectangle with a vertical gradient, hairline border and an
// optional top sheen. The rectangle is inset by half the border width so the
// stroke stays inside `bounds`.
void PaintSurface(HDC dc, const RECT& bounds, const SurfaceStyle& style);

// Soft drop shadow built from concentric translucent strokes. Used under
// floating panels and the selected tab. `spread` is in device pixels (2-10).
void PaintShadow(HDC dc, const RECT& bounds, float radius, int spread,
                 float opacity);

// One-pixel inner stroke that reads as an edge light.
void PaintInnerHighlight(HDC dc, const RECT& bounds, float radius,
                         D2D1_COLOR_F color);

// Accent glow around a focused control: two concentric strokes, no blur pass.
void PaintFocusGlow(HDC dc, const RECT& bounds, float radius, float opacity);

// Thin vertical separator with a soft fade at both ends.
void PaintDivider(HDC dc, const RECT& bounds, D2D1_COLOR_F color);

// Convenience styles used by the shell.
SurfaceStyle CrystalSurface(float radius);
SurfaceStyle InsetSurface(float radius);
SurfaceStyle AccentSurface(float radius);
SurfaceStyle PanelSurface(float radius);

}  // namespace nort::liquid
