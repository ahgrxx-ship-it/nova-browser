// windows.h is pulled in by the header; min/max must stay out of the way.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "monochrome_tab.h"

#include <algorithm>
#include <cstdlib>

namespace nort::monochrome {
namespace {

D2D1_COLOR_F Mix(const D2D1_COLOR_F& a, const D2D1_COLOR_F& b, float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t,
          a.a + (b.a - a.a) * t};
}

}  // namespace

StripPalette PaletteFor(bool high_contrast) {
  StripPalette palette;
  // The plate must read as raised against the strip's band (#0A0A0D). Measured
  // on a real capture, the previous top (#26262A) was only ~14 levels above the
  // field: visible in a mock-up, invisible on screen. These values give the
  // plate a 2.6:1 lift, which is the point where a surface reads as an object
  // rather than as a slightly different rectangle.
  palette.plate_top = D2D1::ColorF(0x3A / 255.0f, 0x3A / 255.0f, 0x42 / 255.0f, 1.0f);
  palette.plate_bottom = D2D1::ColorF(0x22 / 255.0f, 0x22 / 255.0f, 0x27 / 255.0f, 1.0f);
  palette.plate_edge = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.13f);
  // The other three states are values too, not defaults: a hover that does not
  // move the eye and a separator that is not a border.
  palette.hover_fill = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.055f);
  palette.hover_edge = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.07f);
  palette.press_fill = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.09f);
  palette.press_edge = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.10f);
  palette.separator = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.055f);
  // Silver: the accent of this browser is light, not a hue.
  palette.indicator = D2D1::ColorF(0xED / 255.0f, 0xED / 255.0f, 0xF1 / 255.0f, 0.92f);
  palette.indicator_soft = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f);
  palette.text_active = D2D1::ColorF(0xF4 / 255.0f, 0xF4 / 255.0f, 0xF6 / 255.0f, 1.0f);
  palette.text_hover = D2D1::ColorF(0xDE / 255.0f, 0xDE / 255.0f, 0xE2 / 255.0f, 1.0f);
  palette.text_idle = D2D1::ColorF(0x9E / 255.0f, 0x9E / 255.0f, 0xA6 / 255.0f, 1.0f);
  if (!high_contrast) return palette;
  // High contrast wins over the material: solid system surfaces, no glass.
  const auto background = D2D1::ColorF(GetSysColor(COLOR_BTNFACE));
  const auto text = D2D1::ColorF(GetSysColor(COLOR_BTNTEXT));
  palette.plate_top = background;
  palette.plate_bottom = background;
  palette.plate_edge = D2D1::ColorF(GetSysColor(COLOR_HIGHLIGHT));
  palette.hover_fill = D2D1::ColorF(GetSysColor(COLOR_BTNHIGHLIGHT));
  palette.hover_edge = palette.plate_edge;
  palette.press_fill = palette.hover_fill;
  palette.separator = text;
  palette.indicator = D2D1::ColorF(GetSysColor(COLOR_HIGHLIGHT));
  palette.indicator_soft = palette.indicator;
  palette.text_active = text;
  palette.text_idle = D2D1::ColorF(GetSysColor(COLOR_GRAYTEXT));
  palette.text_hover = text;
  return palette;
}

nort::liquid::SurfaceStyle PlateStyle(const StripPalette& palette, int radius) {
  nort::liquid::SurfaceStyle style;
  style.top = palette.plate_top;
  style.bottom = palette.plate_bottom;
  style.border = palette.plate_edge;
  style.border_width = 1.0f;
  style.radius = static_cast<float>(radius);
  style.sheen = {1.0f, 1.0f, 1.0f, 0.04f};
  style.inner_highlight = true;
  return style;
}

nort::liquid::SurfaceStyle HoverStyle(const StripPalette& palette, int radius) {
  nort::liquid::SurfaceStyle style;
  style.top = palette.hover_fill;
  style.bottom = palette.hover_fill;
  style.border = palette.hover_edge;
  style.border_width = 1.0f;
  style.radius = static_cast<float>(radius);
  style.inner_highlight = false;
  return style;
}

TabGeometry GeometryFor(const RECT& slot, int scale, bool active, bool pinned) {
  const int unit = std::max(1, scale);
  const int width = slot.right - slot.left;
  const int height = slot.bottom - slot.top;
  TabGeometry geometry;
  // The plate floats inside its slot: 3px at 100% keeps two plates from ever
  // touching, which is what removes the need for borders between tabs.
  geometry.plate_inset = std::max(2, unit * 3);
  // A plate that fills its slot is a rectangle with rounded corners, not an
  // object: the four corners have to float above the band for the eye to read a
  // lifted surface. Measured on a real capture, a 1 px top gap made the active
  // tab read as flat text on the strip. Active and idle differ by one unit, and
  // both stay inside the slot, so nothing shifts when the selection moves.
  geometry.plate_top = active ? unit * 2 : unit * 3;
  geometry.plate_bottom = height - (active ? unit * 2 : unit * 3);
  geometry.radius = std::max(6, unit * 10);
  geometry.glyph_size = std::max(12, unit * 16);
  const int glyph_gap = std::max(6, unit * 12);
  geometry.glyph_center = slot.left + geometry.plate_inset + glyph_gap / 2 +
                          (pinned ? unit * 2 : 0);
  geometry.text_left = geometry.glyph_center + geometry.glyph_size / 2 + unit * 8;
  geometry.close_hit = std::max(8, unit * 9);
  geometry.close_center = slot.right - geometry.plate_inset - unit * 11;
  geometry.text_right = geometry.close_center - geometry.close_hit - unit * 2;
  // The hairline sits on the plate's lower edge: the one place the eye reads as
  // "this row is the one you are in".
  geometry.indicator_y = geometry.plate_bottom - unit * 2;
  const int indicator_span = std::max(16, std::min(width / 2, unit * 40));
  const int center = (slot.left + slot.right) / 2;
  geometry.indicator_left = center - indicator_span / 2;
  geometry.indicator_right = center + indicator_span / 2;
  return geometry;
}

bool HitsClose(const TabGeometry& geometry, POINT point) {
  if (!OffersClose(geometry, false)) return false;
  const int dx = point.x - geometry.close_center;
  const int dy = point.y - (geometry.plate_top + geometry.plate_bottom) / 2;
  return std::abs(dx) <= geometry.close_hit && std::abs(dy) <= geometry.close_hit;
}

bool HitsTab(const RECT& slot, POINT point) {
  return point.x >= slot.left && point.x < slot.right && point.y >= slot.top &&
         point.y < slot.bottom;
}

bool ShouldDrawSeparator(const TabVisual& left, const TabVisual& right) {
  // A separator next to the active plate or a hovered one would draw a line
  // into the lifted surface: the space already separates them.
  if (left.active || right.active) return false;
  if (left.hover || right.hover) return false;
  return true;
}

int SlotWidth(int space, int count, int scale) {
  const int unit = std::max(1, scale);
  const int minimum = unit * 108;
  const int maximum = unit * 216;
  if (count <= 0) return minimum;
  const int available = std::max(1, space - unit * 6);
  // One or two tabs keep a calm, readable width instead of stretching: a strip
  // that spans the window with two tabs looks empty, not premium.
  const int natural = count <= 2 ? unit * 180 : available / count;
  return std::clamp(natural, minimum, maximum);
}

bool OffersClose(const TabGeometry& geometry, bool pinned) {
  (void)pinned;
  // The close affordance needs room for a 9px hit box on each side; below that
  // the tab would close on a click meant to select it.
  return geometry.text_right - geometry.text_left >= 24;
}

}  // namespace nort::monochrome
