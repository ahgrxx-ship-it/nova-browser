#pragma once

#include <algorithm>

namespace nort::menu {

struct Metrics {
  int height = 0;
  int content_top = 0;
  int content_bottom = 0;
  int scroll_max = 0;
  int scroll = 0;
};

// Pure geometry for the command panel. Every value is already DPI-scaled.
// rows_height is the sum of all row heights (sections included); max_height <= 0
// means "no limit". The panel never grows past max_height: the remaining rows
// are reached by scrolling, never clipped without a way back.
inline Metrics Measure(int header, int footer, int gap, int rows_height, int max_height,
                       int requested_scroll) {
  const int natural = header + std::max(0, rows_height) + std::max(0, gap) + footer;
  // The header and the footer are never sacrificed: a limit smaller than both
  // clamps to their sum so the content band can never invert. In practice the
  // limit is the monitor work area, which always exceeds them.
  const int minimum = std::max(0, header) + std::max(0, footer);
  Metrics result;
  result.height = max_height > 0 ? std::max(minimum, std::min(natural, max_height)) : natural;
  result.content_top = header;
  result.content_bottom = result.height - footer;
  const int visible = std::max(1, result.content_bottom - result.content_top);
  result.scroll_max = std::max(0, std::max(0, rows_height) + std::max(0, gap) - visible);
  result.scroll = std::clamp(requested_scroll, 0, result.scroll_max);
  return result;
}

}  // namespace nort::menu
