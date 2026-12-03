// windows.h is pulled in by the header; min/max must stay out of the way.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "monochrome_control.h"

#include <algorithm>
#include <cmath>

namespace nort::monochrome {
namespace {

D2D1_COLOR_F Rgb(int r, int g, int b, float a = 1.0f) {
  return D2D1::ColorF(r / 255.0f, g / 255.0f, b / 255.0f, a);
}

D2D1_COLOR_F White(float alpha) { return D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha); }

D2D1_COLOR_F Mix(const D2D1_COLOR_F& a, const D2D1_COLOR_F& b, float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t,
          a.a + (b.a - a.a) * t};
}

D2D1_COLOR_F Lift(const D2D1_COLOR_F& color, float amount) {
  return D2D1::ColorF(color.r + (1.0f - color.r) * amount,
                      color.g + (1.0f - color.g) * amount,
                      color.b + (1.0f - color.b) * amount, color.a);
}

float Scale(float base, int scale) {
  return base * static_cast<float>(std::max(1, scale));
}

}  // namespace

float LightAt(const RECT& bounds, POINT pointer, bool hover) {
  if (!hover || bounds.right <= bounds.left) return -1.0f;
  const float width = static_cast<float>(bounds.right - bounds.left);
  return std::clamp(static_cast<float>(pointer.x - bounds.left) / width, 0.0f, 1.0f);
}

bool PaintsPlate(const ControlState& state) {
  if (state.disabled) return false;
  switch (state.role) {
    case ControlRole::Ghost:
    case ControlRole::Window:
      return state.hover || state.pressed || state.focused;
    case ControlRole::Capsule:
    case ControlRole::Accent:
      // A capsule is a plate even at rest: it is the one control that says
      // "you can act here" without a word.
      return true;
    case ControlRole::Field:
      return true;
  }
  return false;
}

int ControlRadius(ControlRole role, int scale) {
  switch (role) {
    case ControlRole::Capsule:
    case ControlRole::Accent:
    case ControlRole::Field:
      // A capsule is fully rounded: half its own height, capped so a very tall
      // control does not become a lozenge.
      return Scale(14.0f, scale);
    case ControlRole::Ghost:
    case ControlRole::Window:
      return Scale(9.0f, scale);
  }
  return Scale(9.0f, scale);
}

nort::liquid::SurfaceStyle ControlSurface(const RECT& bounds, const ControlState& state,
                                          POINT pointer, int scale) {
  nort::liquid::SurfaceStyle style;
  style.radius = static_cast<float>(ControlRadius(state.role, scale));
  style.border_width = 1.0f;
  style.inner_highlight = false;
  style.sheen = White(0.0f);
  style.border = White(0.0f);
  style.top = White(0.0f);
  style.bottom = White(0.0f);
  if (!PaintsPlate(state)) return style;

  // The light follows the pointer, so a wide control reads as a surface with a
  // light source rather than a rectangle that switches on.
  const float light = LightAt(bounds, pointer, state.hover);
  const float bias = light < 0.0f ? 0.5f : light;

  switch (state.role) {
    case ControlRole::Ghost:
    case ControlRole::Window: {
      if (state.danger && (state.hover || state.pressed)) {
        // The one place a hue is allowed: the close caption, under the pointer.
        style.top = Rgb(196, 48, 58, state.pressed ? 0.95f : 0.80f);
        style.bottom = Rgb(168, 34, 44, state.pressed ? 0.95f : 0.80f);
        style.border = White(0.0f);
        style.border_width = 0.0f;
        style.inner_highlight = false;
        break;
      }
      const float wash = state.pressed ? 0.11f : 0.065f;
      // A gradient across the control: brighter under the light.
      style.top = White(wash * (0.6f + 0.8f * bias));
      style.bottom = White(wash * (0.35f + 0.5f * bias));
      style.border = White(state.focused ? 0.0f : 0.05f);
      style.border_width = state.focused ? 0.0f : 1.0f;
      style.inner_highlight = false;
      break;
    }
    case ControlRole::Capsule: {
      const float wash = state.pressed ? 0.16f : state.hover ? 0.115f : 0.075f;
      style.top = White(wash * (0.7f + 0.7f * bias));
      style.bottom = White(wash * (0.4f + 0.5f * bias));
      style.border = White(state.hover ? 0.11f : 0.075f);
      // The top-edge highlight is what makes it read as a raised surface.
      style.sheen = White(state.hover ? 0.09f : 0.06f);
      style.inner_highlight = true;
      break;
    }
    case ControlRole::Accent: {
      // Silver, not a hue: the accent of this browser is light itself.
      const float wash = state.pressed ? 0.22f : state.hover ? 0.16f : 0.12f;
      style.top = White(wash);
      style.bottom = White(wash * 0.55f);
      style.border = White(0.20f);
      style.sheen = White(0.12f);
      style.inner_highlight = true;
      break;
    }
    case ControlRole::Field: {
      style = FieldSurface(state.focused, state.hover, scale);
      break;
    }
  }

  if (state.focused) {
    // A focus ring is not part of the plate: it is painted separately, so it can
    // sit outside the control without changing its size.
    style.border = White(0.0f);
    style.border_width = 0.0f;
  }
  return style;
}

COLORREF ControlInk(const ControlState& state, bool high_contrast) {
  if (high_contrast) {
    return GetSysColor(state.disabled ? COLOR_GRAYTEXT
                       : state.pressed  ? COLOR_HIGHLIGHTTEXT
                                        : COLOR_BTNTEXT);
  }
  if (state.disabled) return RGB(96, 96, 102);
  if (state.danger && (state.hover || state.pressed)) return RGB(255, 255, 255);
  if (state.pressed) return RGB(255, 255, 255);
  // The accent role is always the highlighted action of its group, so it takes
  // the active ink without needing the flag.
  if (state.active || state.role == ControlRole::Accent) return RGB(245, 245, 247);
  if (state.hover) return RGB(226, 226, 230);
  return RGB(178, 178, 184);
}

float FocusOpacity(const ControlState& state) {
  if (!state.focused || state.disabled) return 0.0f;
  return state.danger ? 0.35f : 0.55f;
}

nort::liquid::SurfaceStyle FieldSurface(bool focused, bool hover, int scale) {
  nort::liquid::SurfaceStyle style;
  style.radius = static_cast<float>(ControlRadius(ControlRole::Field, scale));
  style.border_width = 1.0f;
  // Sunken glass: darker than the chrome above it, lighter than the canvas
  // below, with a hairline that catches the light at the top.
  style.top = Rgb(22, 22, 26, 1.0f);
  style.bottom = Rgb(14, 14, 18, 1.0f);
  style.border = White(hover ? 0.10f : 0.07f);
  style.sheen = White(0.0f);
  style.inner_highlight = false;
  if (focused) {
    style.top = Rgb(26, 26, 31, 1.0f);
    style.bottom = Rgb(17, 17, 22, 1.0f);
    style.border = White(0.16f);
  }
  return style;
}

COLORREF SecurityInk(Security state, bool high_contrast) {
  if (high_contrast) return GetSysColor(COLOR_BTNTEXT);
  switch (state) {
    case Security::Secure:
      // Silver, not green: this browser does not use a colour to claim safety.
      return RGB(198, 198, 204);
    case Security::Insecure:
      return RGB(214, 178, 120);
    case Security::Internal:
      return RGB(150, 150, 158);
    case Security::Unknown:
      return RGB(120, 120, 128);
  }
  return RGB(120, 120, 128);
}

nort::liquid::SurfaceStyle CaptionSurface(bool hover, bool pressed, bool danger,
                                          bool focused, int scale) {
  nort::liquid::SurfaceStyle style;
  style.radius = static_cast<float>(Scale(6.0f, scale));
  style.border_width = 0.0f;
  style.border = White(0.0f);
  style.sheen = White(0.0f);
  style.inner_highlight = false;
  style.top = White(0.0f);
  style.bottom = White(0.0f);
  if (danger && (hover || pressed)) {
    style.top = Rgb(198, 50, 60, pressed ? 1.0f : 0.92f);
    style.bottom = Rgb(170, 36, 46, pressed ? 1.0f : 0.92f);
  } else if (hover || pressed) {
    style.top = White(pressed ? 0.14f : 0.09f);
    style.bottom = White(pressed ? 0.10f : 0.06f);
  } else if (focused) {
    style.top = White(0.05f);
    style.bottom = White(0.03f);
  }
  return style;
}

}  // namespace nort::monochrome
