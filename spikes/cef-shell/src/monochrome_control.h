#pragma once

// M0088 MONOCHROME ULTRA — the control material.
//
// Every control in the shell is drawn from the same three ideas, so nothing in
// the chrome can look like a stock Windows widget:
//
//   * a resting control is invisible: no border, no plate, just ink;
//   * attention arrives as light, not as a box — a wash, a hairline, a glow;
//   * depth comes from a single top-edge highlight and a soft shadow beneath,
//     never from outlines.
//
// The surface below the pointer follows it: the wash is positioned from the
// cursor, so a wide control (the address field, the tab strip) reads as glass
// with a light source instead of a rectangle that switches on.
//
// Everything is a pure function of state, so it is testable and a repaint costs
// one pass. Nothing here starts a timer.

#include <windows.h>

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "liquid_paint.h"

namespace nort::monochrome {

enum class ControlRole {
  Ghost,     // navigation arrows: ink only, wash on hover
  Capsule,   // primary actions: soft plate at rest, brighter under the pointer
  Field,     // the address field: sunken glass, always slightly present
  Window,    // caption buttons: no plate at all until the pointer arrives
  Accent,    // the one highlighted action of a group
};

// Every state a control can be in at one moment. Focus is separate from hover
// on purpose: a keyboard user must see where they are without moving a mouse.
struct ControlState {
  ControlRole role = ControlRole::Ghost;
  bool hover = false;
  bool pressed = false;
  bool focused = false;
  bool disabled = false;
  bool active = false;   // the control represents the current mode (e.g. a saved state)
  bool danger = false;   // close: the only place a hue is allowed, and only on hover
};

// How far under the pointer the light is: 0 at the left edge, 1 at the right.
// -1 means the pointer is not on the control and the wash is centred.
float LightAt(const RECT& bounds, POINT pointer, bool hover);

// The fill and edges of a control, ready for PaintSurface. Returns a style with
// zero alpha when the control should paint no plate at all, which is the common
// case and costs nothing.
nort::liquid::SurfaceStyle ControlSurface(const RECT& bounds, const ControlState& state,
                                          POINT pointer, int scale);

// True when the control needs a plate painted at all. Kept separate so the
// paint path can skip the D2D round trip for resting controls.
bool PaintsPlate(const ControlState& state);

// The ink colour of a control's glyph or label, for a given material.
COLORREF ControlInk(const ControlState& state, bool high_contrast);

// The soft glow under a focused control: two concentric strokes, no blur pass.
// Returns the opacity to pass to PaintFocusGlow; 0 when not focused.
float FocusOpacity(const ControlState& state);

// Radius of a control, by role, in device pixels. One source, so a capsule is
// the same capsule everywhere.
int ControlRadius(ControlRole role, int scale);

// The address field is the one control that is always present. This is its
// surface: sunken, quiet, and slightly brighter while it has focus.
nort::liquid::SurfaceStyle FieldSurface(bool focused, bool hover, int scale);

// Page-security indicator: what the field shows before the address.
enum class Security { Unknown, Secure, Insecure, Internal };
COLORREF SecurityInk(Security state, bool high_contrast);

// A caption button's hover wash, drawn only inside the frame it owns. The close
// button is the single exception to the monochrome rule, and only under the
// pointer: a red wash is the platform gesture users already know.
nort::liquid::SurfaceStyle CaptionSurface(bool hover, bool pressed, bool danger,
                                          bool focused, int scale);

}  // namespace nort::monochrome
