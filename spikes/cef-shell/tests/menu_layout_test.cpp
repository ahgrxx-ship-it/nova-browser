#include "menu_layout.h"

#include <iostream>

namespace {
bool Check(bool condition, const char* label) {
  if (!condition) std::cerr << label << " failed\n";
  return condition;
}
}  // namespace

int main() {
  using nort::menu::Measure;

  // Fits without scrolling: the panel keeps its natural height.
  {
    const auto m = Measure(74, 38, 6, 600, 0, 0);
    if (!Check(m.height == 718 && m.content_top == 74 && m.content_bottom == 680,
               "natural height and content band")) return 1;
    if (!Check(m.scroll_max == 0 && m.scroll == 0, "no scrolling when it fits")) return 1;
  }

  // 768 px screen: a 720 px work area clamps the panel and exposes the rest.
  {
    const auto m = Measure(74, 38, 6, 1010, 720, 0);
    if (!Check(m.height == 720 && m.content_bottom == 682, "clamped to the work area")) return 1;
    if (!Check(m.scroll_max == 1016 - 608, "scroll range covers hidden rows")) return 1;
    if (!Check(Measure(74, 38, 6, 1010, 720, 9999).scroll == m.scroll_max,
               "overscroll clamps to the last row")) return 1;
    if (!Check(Measure(74, 38, 6, 1010, 720, -50).scroll == 0,
               "negative scroll clamps to the top")) return 1;
  }

  // Keyboard scrolling backwards from the bottom is just a clamped value.
  {
    const auto at_bottom = Measure(74, 38, 6, 1010, 720, 408);
    if (!Check(at_bottom.scroll == 408, "requested scroll is kept inside the range")) return 1;
    if (!Check(Measure(74, 38, 6, 1010, 720, 300).scroll == 300, "mid scroll is preserved")) return 1;
  }

  // A DPI-scaled 125% panel on a 600 px work area still fits and scrolls.
  {
    const auto m = Measure(93, 48, 8, 1263, 600, 0);
    if (!Check(m.height == 600 && m.content_bottom == 552 && m.scroll_max > 0,
               "DPI-scaled panel respects the work area")) return 1;
  }

  // No limit and no rows: no negative geometry.
  {
    const auto m = Measure(74, 38, 6, 0, 0, 0);
    if (!Check(m.height == 118 && m.content_bottom == 80 && m.scroll_max == 0,
               "empty panel has a valid footer band")) return 1;
  }

  // A limit smaller than header + footer keeps both bands intact instead of
  // inverting the content area; the rows stay reachable by scrolling.
  {
    const auto m = Measure(74, 38, 6, 100, 60, 0);
    if (!Check(m.height == 112 && m.content_top == 74 && m.content_bottom == 74,
               "degenerate limit preserves header and footer")) return 1;
    if (!Check(m.scroll_max == 105 && m.scroll == 0,
               "degenerate limit keeps scrolling non-negative and useful")) return 1;
  }

  std::cout << "menu_layout: ok\n";
  return 0;
}
