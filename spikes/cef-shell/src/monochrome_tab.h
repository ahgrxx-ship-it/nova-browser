#pragma once

// M0088 MONOCHROME EXPERIENCE — the tab strip's signature.
//
// The strip is drawn as a quiet instrument panel: no boxes, no outlines, no
// colour shouting. Three things carry the whole composition:
//
//  * the active tab is a lifted graphite plate with a hairline of light on top;
//  * an inactive tab is pure type and favicon, nothing else, until the pointer
//    or the keyboard reaches it;
//  * separation comes from space and a single hairline, never from borders
//    between tabs.
//
// Everything here is a pure function of the tab state and the design tokens, so
// the same input always paints the same pixels and a repaint costs one pass over
// the visible tabs. There is no timer and no animation frame: motion lives in
// MonochromeMotion and only decides where things are, not what they look like.

// windows.h defines min/max as macros; the strip code uses std::max explicitly.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <vector>

#include "liquid_paint.h"

#include "liquid_tokens.h"

namespace nort::monochrome {

// What a row needs to be painted. The strip fills this from TabManager; nothing
// here reads TabManager, so the model stays the only owner of tab state.
struct TabVisual {
  int id = 0;
  bool active = false;
  bool hover = false;
  bool pinned = false;
  bool loading = false;
  bool muted = false;
  bool pending = false;
  int group_color = -1;  // -1 when the tab belongs to no group
  bool has_icon = false;
  bool close_hover = false;
};

struct StripPalette {
  D2D1_COLOR_F plate_top{0.105882f, 0.105882f, 0.117647f, 1.0f};    // Graphite
  D2D1_COLOR_F plate_bottom{0.066667f, 0.066667f, 0.074510f, 1.0f}; // Carbon
  D2D1_COLOR_F plate_edge{1.0f, 1.0f, 1.0f, 0.10f};
  D2D1_COLOR_F hover_fill{1.0f, 1.0f, 1.0f, 0.045f};
  D2D1_COLOR_F hover_edge{1.0f, 1.0f, 1.0f, 0.05f};
  D2D1_COLOR_F press_fill{1.0f, 1.0f, 1.0f, 0.075f};
  D2D1_COLOR_F press_edge{1.0f, 1.0f, 1.0f, 0.09f};
  D2D1_COLOR_F separator{1.0f, 1.0f, 1.0f, 0.055f};
  D2D1_COLOR_F indicator{0.839216f, 0.839216f, 0.847059f, 0.92f};   // Silver
  D2D1_COLOR_F indicator_soft{0.839216f, 0.839216f, 0.847059f, 0.35f};
  D2D1_COLOR_F text_active{0.960784f, 0.960784f, 0.960784f, 1.0f};
  D2D1_COLOR_F text_idle{0.654902f, 0.654902f, 0.670588f, 1.0f};
  D2D1_COLOR_F text_hover{0.839216f, 0.839216f, 0.847059f, 1.0f};
};

// The two surfaces a tab can be, ready to hand to PaintSurface.
nort::liquid::SurfaceStyle PlateStyle(const StripPalette& palette, int radius);
nort::liquid::SurfaceStyle HoverStyle(const StripPalette& palette, int radius);

// The only palette the strip uses. A light material is derived, not hard coded,
// so high contrast and the performance material keep working.
StripPalette PaletteFor(bool high_contrast);

// Geometry, in device pixels, for one tab of the given width.
struct TabGeometry {
  int plate_inset = 0;     // how far the plate is pulled in from the slot
  int plate_top = 0;
  int plate_bottom = 0;
  int radius = 0;
  int glyph_center = 0;    // favicon / spinner centre, x
  int glyph_size = 0;
  int text_left = 0;
  int text_right = 0;
  int close_center = 0;    // x of the close glyph
  int close_hit = 0;       // half the close hit box
  int indicator_left = 0;  // active indicator span
  int indicator_right = 0;
  int indicator_y = 0;
};

TabGeometry GeometryFor(const RECT& slot, int scale, bool active, bool pinned);

// True when the point is inside the close affordance of the given geometry.
bool HitsClose(const TabGeometry& geometry, POINT point);

// True when the point is inside the tab at all (used for hover bookkeeping).
bool HitsTab(const RECT& slot, POINT point);

// Separator between two neighbouring idle tabs. Returns false when the strip
// should not draw one (either side is active or hovered), which is what keeps
// the strip from looking ruled.
bool ShouldDrawSeparator(const TabVisual& left, const TabVisual& right);

// Width of a slot for `count` tabs inside `space`, clamped to the readable
// range. A single tab never stretches across the whole strip.
int SlotWidth(int space, int count, int scale);

// The close glyph is only offered where it can be hit without stealing the
// click meant for the tab: pinned tabs keep it, a tab too narrow drops it.
bool OffersClose(const TabGeometry& geometry, bool pinned);

}  // namespace nort::monochrome
