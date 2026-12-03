// windows.h is pulled in by the header; min/max must stay out of the way.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "monochrome_motion.h"

#include <algorithm>
#include <cmath>

namespace nort::monochrome {
namespace {

constexpr float kPi = 3.14159265358979f;

float Clamp01(float value) { return std::clamp(value, 0.0f, 1.0f); }

}  // namespace

bool ReducedMotion() {
  BOOL enabled = FALSE;
  // SPI_GETCLIENTAREAANIMATION is the switch Windows exposes for exactly this:
  // the user has asked for less movement. Treat a failure as "animate", which
  // is the platform default.
  if (!SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0)) return false;
  return enabled == FALSE;
}

float EaseOut(float t) {
  t = Clamp01(t);
  const float inverse = 1.0f - t;
  return 1.0f - inverse * inverse * inverse;
}

float EaseIn(float t) {
  t = Clamp01(t);
  return t * t * t;
}

float EaseInOut(float t) {
  t = Clamp01(t);
  // Cosine interpolation: zero velocity at both ends, which is what makes a
  // slot slide read as a slide instead of a jump.
  return 0.5f - 0.5f * std::cos(t * kPi);
}

float Progress(ULONGLONG now, ULONGLONG start, int duration) {
  if (duration <= 0) return 1.0f;
  if (now <= start) return 0.0f;
  return Clamp01(static_cast<float>(now - start) / static_cast<float>(duration));
}

std::vector<SlotShift> ReorderShifts(const std::vector<int>& ids,
                                     const std::vector<int>& previous_ids,
                                     float progress, int slot_width) {
  std::vector<SlotShift> shifts;
  shifts.reserve(ids.size());
  // `progress` counts down: 1 is "still where it used to be", 0 is "arrived".
  // The slide is therefore at full strength at 1 and gone at 0.
  const float remaining = Clamp01(progress);
  for (std::size_t index = 0; index < ids.size(); ++index) {
    SlotShift shift;
    shift.id = ids[index];
    const auto previous = std::find(previous_ids.begin(), previous_ids.end(), ids[index]);
    if (previous != previous_ids.end()) {
      const auto from = static_cast<float>(
          std::distance(previous_ids.begin(), previous));
      const auto to = static_cast<float>(index);
      // The row starts where it used to be and arrives where it belongs now.
      shift.offset = (from - to) * static_cast<float>(slot_width) * remaining;
    }
    shifts.push_back(shift);
  }
  return shifts;
}

float AppearAlpha(float progress) { return EaseOut(progress); }

float SettleAlpha(float progress) { return 1.0f - EaseIn(progress); }

int AppearRise(float progress, int scale) {
  const int unit = std::max(1, scale);
  // Three logical pixels: enough that the eye reads the row as settling into
  // place, small enough that the strip never looks like it is bouncing.
  return static_cast<int>((1.0f - EaseOut(progress)) * 3.0f * static_cast<float>(unit));
}

int LiftDuration(int distance, const MotionTokens& tokens) {
  // A plate two slots away takes a little longer than one slot away, but never
  // so long that the strip feels slow.
  const int steps = std::clamp(std::abs(distance), 1, 6);
  return tokens.lift + (steps - 1) * 25;
}

bool IsMoving(float progress) { return progress > 0.0f && progress < 1.0f; }

}  // namespace nort::monochrome
