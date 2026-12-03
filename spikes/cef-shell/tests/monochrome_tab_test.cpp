// M0088 MONOCHROME EXPERIENCE — the tab strip's geometry and material rules.
//
// These are the decisions the user feels: where the plate sits, how wide a tab
// is, when the close affordance exists, and when a separator is drawn. Getting
// one of them wrong is the difference between a calm strip and a ruler.

#include "monochrome_tab.h"

#include <cstdio>
#include <cstdlib>

namespace {

int failures = 0;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::printf("FAIL %s\n", what);
    ++failures;
  }
}

RECT Slot(int left, int width, int height = 40) {
  return RECT{left, 0, left + width, height};
}

}  // namespace

int main() {
  // --- slot width -------------------------------------------------------
  // A single tab is calm, not a banner across the window.
  const int one = nort::monochrome::SlotWidth(1400, 1, 1);
  Check(one == 180, "one tab keeps the calm width");
  Check(nort::monochrome::SlotWidth(1400, 2, 1) == 180, "two tabs keep the calm width");
  // Many tabs compress but never below the readable minimum.
  const int many = nort::monochrome::SlotWidth(600, 12, 1);
  Check(many == 108, "twelve tabs clamp to the minimum width");
  // A wide strip with a handful of tabs fills it up to the maximum.
  const int roomy = nort::monochrome::SlotWidth(1600, 8, 1);
  Check(roomy == 199, "eight tabs in a wide strip share the room");
  Check(nort::monochrome::SlotWidth(1600, 40, 1) == 108, "forty tabs stay readable");
  // DPI scales the whole range together, never the clamp order.
  Check(nort::monochrome::SlotWidth(2800, 1, 2) == 360, "single tab scales with DPI");

  // --- geometry ---------------------------------------------------------
  const auto active = nort::monochrome::GeometryFor(Slot(0, 180), 1, true, false);
  const auto idle = nort::monochrome::GeometryFor(Slot(0, 180), 1, false, false);
  Check(active.plate_top < idle.plate_top, "the active plate sits a hair higher");
  Check(active.plate_inset >= 2, "plates never touch each other");
  Check(active.radius >= 6, "the plate is rounded, not a box");
  Check(active.text_left > active.glyph_center, "text follows the favicon");
  Check(active.text_right > active.text_left, "the text column has room");
  Check(active.close_center > active.text_right, "close sits after the text");
  Check(active.indicator_left > 0 && active.indicator_right < 180,
        "the indicator stays inside the plate");

  // --- close affordance -------------------------------------------------
  const auto narrow = nort::monochrome::GeometryFor(Slot(0, 70), 1, false, false);
  Check(!nort::monochrome::OffersClose(narrow, false),
        "a narrow tab offers no close box");
  Check(!nort::monochrome::HitsClose(narrow, POINT{60, 20}),
        "and a click there is a click on the tab");
  Check(nort::monochrome::OffersClose(active, false), "a readable tab offers close");
  POINT on_close{active.close_center, (active.plate_top + active.plate_bottom) / 2};
  Check(nort::monochrome::HitsClose(active, on_close), "the close box is hit");
  POINT near_close{active.close_center - active.close_hit - 4,
                   (active.plate_top + active.plate_bottom) / 2};
  Check(!nort::monochrome::HitsClose(active, near_close),
        "the area before it belongs to the tab");

  // --- separators -------------------------------------------------------
  nort::monochrome::TabVisual left;
  nort::monochrome::TabVisual right;
  Check(nort::monochrome::ShouldDrawSeparator(left, right), "two idle tabs are separated");
  right.active = true;
  Check(!nort::monochrome::ShouldDrawSeparator(left, right),
        "no separator into the active plate");
  right.active = false;
  left.hover = true;
  Check(!nort::monochrome::ShouldDrawSeparator(left, right),
        "no separator into a hovered tab");

  // --- palette ----------------------------------------------------------
  const auto palette = nort::monochrome::PaletteFor(false);
  Check(palette.text_active.r > palette.text_idle.r,
        "the active label is brighter than an idle one");
  Check(palette.plate_top.r > palette.plate_bottom.r,
        "the plate has a direction: light on top, shadow below");
  Check(palette.hover_fill.a > 0.0f && palette.hover_fill.a < 0.10f,
        "hover is a whisper, not a fill");
  Check(palette.indicator.a > 0.8f, "the indicator is the brightest hairline");

  if (failures == 0) std::printf("monochrome_tab: all checks passed\n");
  return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
