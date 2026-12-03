#pragma once

// M0088 MONOCHROME — motion for the tab strip.
//
// The strip used to be a still image: every state change was a hard cut, and a
// drag only painted a rail where the tab would land. That reads as software,
// not as an instrument.
//
// This is a small, allocation-free clock that the shell ticks only while
// something is actually moving. It never blocks an action: the command runs the
// moment the user asks for it, and the clock only decides how far the picture
// has caught up. A repaint is requested once per frame that is still moving,
// and none when everything has settled.
//
// Everything here is a pure function of time and the tokens below, so it can be
// tested without a window and gives the same pixels on every run.

#include <windows.h>

#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif

namespace nort::monochrome {

// Durations, in milliseconds. Chosen per gesture, never one value for all of
// them: a plate that appears under the pointer must be quicker than a strip
// that rearranges itself.
struct MotionTokens {
  int appear = 140;    // a tab arriving: fade + rise
  int settle = 120;    // a tab leaving: fade + fall
  int lift = 90;       // active plate moving to another tab
  int reorder = 180;   // slots sliding to their new positions
  int drag = 110;      // the lifted tab following the pointer
  int rail = 90;       // drop rail fading in and out
};

constexpr MotionTokens kMotion{};

// Returns true when the system asks for reduced motion. The strip then jumps to
// the final state and never animates.
bool ReducedMotion();

// Deceleration: fast at the start, calm at the end. This is what "arriving"
// feels like, so it is the curve for anything that appears or follows the
// pointer.
float EaseOut(float t);
// Acceleration: calm at the start, quick at the end. Used for anything that
// leaves, so it does not linger.
float EaseIn(float t);
// Symmetric, for a slot sliding from one place to another.
float EaseInOut(float t);

// Linear progress of a transition started at `start` and lasting `duration`.
float Progress(ULONGLONG now, ULONGLONG start, int duration);

// One row's animated state, in slot units: 0 is its own slot, 1 is the slot to
// the right. `offset` is what the strip adds to the row's x while sliding.
struct SlotShift {
  int id = 0;
  float offset = 0.0f;
};

// Given the rows the strip shows now, the order it showed before, and how far
// through the reorder we are, returns each row's horizontal offset in pixels.
// `progress` counts DOWN: it starts at 1, with every row still drawn where it
// used to be, and reaches 0 when each row has arrived at its own slot. A row
// that was not on the strip before does not slide; it appears where it belongs.
std::vector<SlotShift> ReorderShifts(const std::vector<int>& ids,
                                     const std::vector<int>& previous_ids,
                                     float progress, int slot_width);

// Opacity of a tab that is arriving (fade in) or leaving (fade out).
float AppearAlpha(float progress);
float SettleAlpha(float progress);

// Vertical rise, in pixels, of a tab that is arriving; the reverse for leaving.
int AppearRise(float progress, int scale);

// How much a tab's plate is lifted, 0..1, between the previous active row and
// the new one. `distance` is how many slots apart they are, so a longer travel
// takes proportionally longer and never looks teleported.
int LiftDuration(int distance, const MotionTokens& tokens = kMotion);

// True while any of the values above is still changing.
bool IsMoving(float progress);

// The frame interval the strip asks for. 60 Hz, and it stops as soon as
// everything is settled, so an idle strip costs nothing.
constexpr UINT kFrameInterval = 16;

}  // namespace nort::monochrome
