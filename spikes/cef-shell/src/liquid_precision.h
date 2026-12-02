#pragma once

// NORT Liquid Precision (M0054) — proposal for Verde.
//
// Extends liquid_tokens.h with a coherent precision grid, icon and control
// sizes, focus/state tokens and motion durations. Header-only, no behaviour
// change: nothing includes this yet, so the build is unaffected until Verde
// adopts it. All values are logical pixels at 96 DPI; scale with Px().
//
// Rules:
//  * Symmetry first: every row shares one height, every gap one value.
//  * No decorative gradients, no blue accent, no continuous animation.
//  * Motion is discrete and short; reduced-motion yields zero duration.
//  * Windows high-contrast colours always win over these tokens.

#include "liquid_tokens.h"

namespace nort::liquid::precision {

// ---------------------------------------------------------------------------
// Base grid. Everything is a multiple of kUnit (4 px) so rows and gutters
// line up at every DPI without rounding drift.
// ---------------------------------------------------------------------------
struct Grid {
  static constexpr int kUnit = 4;
  static constexpr int kHalf = kUnit / 2;   // 2
  static constexpr int kGap = kUnit;        // 4  (inter-item)
  static constexpr int kGutter = 2 * kUnit; // 8  (row padding)
  static constexpr int kSection = 4 * kUnit; // 16 (between sections)
};

// ---------------------------------------------------------------------------
// Icon sizes. One size per role; no ad-hoc 17/19/21 px icons.
// ---------------------------------------------------------------------------
struct Icon {
  static constexpr int kSmall = 16;  // inline / menu
  static constexpr int kMedium = 20; // toolbar, tab favicon
  static constexpr int kLarge = 24;  // home, empty states
};

// ---------------------------------------------------------------------------
// Control metrics. Rows share one height; controls are square and centred.
// ---------------------------------------------------------------------------
struct Control {
  static constexpr int kTabRow = Metrics::kTabRow;       // 40
  static constexpr int kToolbarRow = Metrics::kToolbarRow; // 44
  static constexpr int kButton = 32;                     // square hit target
  static constexpr int kButtonSmall = 28;                // tab close
  static constexpr int kRadius = Metrics::kRadiusPill;   // 10
  static constexpr int kRadiusCapsule = Metrics::kRadiusCapsule; // 16
  static constexpr int kFocusRing = 2;                   // 2 px outline
  static constexpr int kFocusInset = 2;                  // ring sits inside
};

// ---------------------------------------------------------------------------
// Motion. Discrete, short, and zero under reduced motion. No per-frame timer:
// callers run one transition and stop.
// ---------------------------------------------------------------------------
struct Motion {
  static constexpr int kFastMs = 90;   // hover / press feedback
  static constexpr int kBaseMs = 140;  // menu open, state change
  static constexpr int kReducedMs = 0; // respect OS reduced-motion
};

// True when the OS asks for reduced motion; callers pick kReducedMs then.
inline bool ReducedMotion() {
  BOOL enabled = FALSE;
  SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0);
  return enabled == FALSE;
}

// Symmetric vertical centring of a control of `size` inside a row of `row`.
inline int CenterY(int row, int size) { return (row - size) / 2; }

// Symmetric horizontal centring of `size` inside `extent`.
inline int CenterX(int extent, int size) { return (extent - size) / 2; }

}  // namespace nort::liquid::precision