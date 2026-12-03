// M0088 MONOCHROME — the motion rules the tab strip obeys.
//
// These decide how the strip feels: how long a row takes to arrive, how far it
// rises, how a reorder slides, and that nothing ever depends on an animation
// finishing before an action runs.

#include "monochrome_motion.h"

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

bool Nearly(float a, float b, float tolerance = 0.001f) {
  return (a > b ? a - b : b - a) <= tolerance;
}

}  // namespace

int main() {
  using namespace nort::monochrome;

  // --- curves ----------------------------------------------------------
  Check(Nearly(EaseOut(0.0f), 0.0f), "ease-out starts at zero");
  Check(Nearly(EaseOut(1.0f), 1.0f), "ease-out ends at one");
  Check(EaseOut(0.25f) > 0.25f, "ease-out is ahead of linear early");
  Check(EaseOut(0.75f) < 0.99f, "ease-out is still settling late");
  Check(Nearly(EaseIn(0.0f), 0.0f), "ease-in starts at zero");
  Check(Nearly(EaseIn(1.0f), 1.0f), "ease-in ends at one");
  Check(EaseIn(0.25f) < 0.25f, "ease-in is behind linear early");
  Check(Nearly(EaseInOut(0.5f), 0.5f), "ease-in-out is symmetric");
  Check(Nearly(EaseInOut(0.0f), 0.0f) && Nearly(EaseInOut(1.0f), 1.0f),
        "ease-in-out reaches both ends");
  // A curve must never leave the unit range: a tab that overshoots would paint
  // outside its own slot.
  for (int step = 0; step <= 100; ++step) {
    const float t = static_cast<float>(step) / 100.0f;
    Check(EaseOut(t) >= 0.0f && EaseOut(t) <= 1.0f, "ease-out stays in range");
    Check(EaseIn(t) >= 0.0f && EaseIn(t) <= 1.0f, "ease-in stays in range");
    Check(EaseInOut(t) >= 0.0f && EaseInOut(t) <= 1.0f, "ease-in-out stays in range");
  }

  // --- progress --------------------------------------------------------
  Check(Nearly(Progress(1000, 1000, 100), 0.0f), "a transition starts at zero");
  Check(Nearly(Progress(1050, 1000, 100), 0.5f), "halfway is halfway");
  Check(Nearly(Progress(1100, 1000, 100), 1.0f), "a transition ends at one");
  Check(Nearly(Progress(9999, 1000, 100), 1.0f), "it never exceeds one");
  Check(Nearly(Progress(500, 1000, 100), 0.0f), "a clock behind the start is zero");
  Check(Nearly(Progress(2000, 1000, 0), 1.0f), "a zero duration is already done");

  // --- appear and settle ------------------------------------------------
  Check(Nearly(AppearAlpha(0.0f), 0.0f), "an arriving tab starts invisible");
  Check(Nearly(AppearAlpha(1.0f), 1.0f), "an arriving tab ends solid");
  Check(Nearly(SettleAlpha(0.0f), 1.0f), "a leaving tab starts solid");
  Check(Nearly(SettleAlpha(1.0f), 0.0f), "a leaving tab ends invisible");
  Check(AppearRise(0.0f, 1) == 3, "an arriving tab rises three pixels");
  Check(AppearRise(1.0f, 1) == 0, "and lands exactly in place");
  Check(AppearRise(0.0f, 2) == 6, "the rise scales with DPI");

  // --- reorder ----------------------------------------------------------
  // Three rows, the last one moved to the front.
  const std::vector<int> before{1, 2, 3};
  const std::vector<int> after{3, 1, 2};
  // A reorder starts at progress 1 (the slots are still where they were) and
  // arrives at 0 (each row in its own slot). The clock counts down, not up.
  const auto start = ReorderShifts(after, before, 1.0f, 180);
  Check(start.size() == 3, "every row gets a shift");
  Check(start[0].id == 3 && Nearly(start[0].offset, 360.0f),
        "the moved row starts two slots to the right");
  Check(Nearly(start[1].offset, -180.0f), "the row it displaced starts one slot right");
  Check(Nearly(start[2].offset, -180.0f), "and the last one too");
  const auto end = ReorderShifts(after, before, 0.0f, 180);
  for (const auto& shift : end) {
    Check(Nearly(shift.offset, 0.0f), "every row arrives at its own slot");
  }
  // A row that was not on the strip before does not slide from nowhere.
  const std::vector<int> grown{1, 9, 2};
  const auto mixed = ReorderShifts(grown, before, 1.0f, 180);
  Check(Nearly(mixed[1].offset, 0.0f), "a new row appears in place, it does not fly in");

  // --- lift -------------------------------------------------------------
  Check(LiftDuration(1) < LiftDuration(4), "a longer travel takes a little longer");
  Check(LiftDuration(1) == kMotion.lift, "one slot apart uses the base lift");
  Check(LiftDuration(0) == kMotion.lift, "zero distance still has a duration");
  Check(LiftDuration(99) == LiftDuration(6), "travel is clamped, it never crawls");

  // --- settling ---------------------------------------------------------
  Check(IsMoving(0.5f), "halfway is moving");
  Check(!IsMoving(0.0f), "the start is not a frame worth painting");
  Check(!IsMoving(1.0f), "a settled strip stops asking for frames");

  // --- tokens -----------------------------------------------------------
  // The order of durations is a design decision, not a coincidence: what
  // follows the pointer must be quicker than what rearranges the strip.
  Check(kMotion.lift < kMotion.reorder, "the plate lifts faster than slots slide");
  Check(kMotion.drag <= kMotion.reorder, "the dragged tab keeps up with the pointer");
  Check(kMotion.appear > kMotion.lift, "a whole row takes longer than a plate");
  Check(kMotion.rail < kMotion.reorder, "the drop rail is ready before the slots settle");

  if (failures == 0) std::printf("monochrome_motion: all checks passed\n");
  return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
