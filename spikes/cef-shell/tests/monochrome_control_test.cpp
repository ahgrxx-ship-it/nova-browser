#include "monochrome_control.h"

#include <cmath>
#include <cstdio>

namespace {

int failures = 0;

void Check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL %s\n", what);
    ++failures;
  }
}

bool Nearly(float a, float b, float epsilon = 0.001f) {
  return std::fabs(a - b) <= epsilon;
}

}  // namespace

int main() {
  using namespace nort::monochrome;

  const RECT button{0, 0, 100, 32};
  const POINT centre{50, 16};
  const POINT left{2, 16};
  const POINT right{98, 16};

  // --- the resting state is invisible -------------------------------------
  {
    ControlState ghost;
    ghost.role = ControlRole::Ghost;
    Check(!PaintsPlate(ghost), "a resting ghost button paints no plate");
    const auto style = ControlSurface(button, ghost, centre, 1);
    Check(style.top.a == 0.0f && style.bottom.a == 0.0f,
          "a resting ghost button has a transparent surface");
  }

  // --- a capsule is always a plate ----------------------------------------
  {
    ControlState capsule;
    capsule.role = ControlRole::Capsule;
    Check(PaintsPlate(capsule), "a capsule is a plate even at rest");
    const auto resting = ControlSurface(button, capsule, centre, 1);
    capsule.hover = true;
    const auto hovered = ControlSurface(button, capsule, centre, 1);
    Check(hovered.top.a > resting.top.a, "hover brightens a capsule");
    capsule.pressed = true;
    const auto pressed = ControlSurface(button, capsule, centre, 1);
    Check(pressed.top.a > hovered.top.a, "pressing brightens it further");
    Check(pressed.top.a <= 0.5f, "and never becomes opaque");
  }

  // --- the light follows the pointer --------------------------------------
  {
    ControlState wide;
    wide.role = ControlRole::Ghost;
    wide.hover = true;
    const RECT strip{0, 0, 400, 32};
    const POINT strip_left{2, 16};
    const POINT strip_right{398, 16};
    const auto at_left = ControlSurface(strip, wide, strip_left, 1);
    const auto at_right = ControlSurface(strip, wide, strip_right, 1);
    Check(at_right.top.a > at_left.top.a,
          "the wash is brighter under the pointer");
    Check(Nearly(LightAt(strip, strip_left, true), 0.005f, 0.01f), "light at the left edge");
    Check(Nearly(LightAt(strip, strip_right, true), 0.995f, 0.01f), "light at the right edge");
    Check(LightAt(strip, strip_left, false) < 0.0f,
          "with no pointer there is no position, and the wash is centred");
  }

  // --- focus never resizes the control ------------------------------------
  {
    ControlState focused;
    focused.role = ControlRole::Ghost;
    focused.hover = true;
    focused.focused = true;
    const auto style = ControlSurface(button, focused, centre, 1);
    Check(style.border_width == 0.0f,
          "a focused control hands its edge to the glow, not the border");
    Check(FocusOpacity(focused) > 0.0f, "a focused control has a visible glow");
    Check(FocusOpacity(ControlState{}) == 0.0f, "an unfocused one has none");
    focused.disabled = true;
    Check(FocusOpacity(focused) == 0.0f, "and a disabled one never glows");
  }

  // --- disabled controls are inert ----------------------------------------
  {
    ControlState disabled;
    disabled.role = ControlRole::Capsule;
    disabled.disabled = true;
    Check(!PaintsPlate(disabled), "a disabled capsule paints nothing");
    const auto ink = ControlInk(disabled, false);
    Check(GetRValue(ink) < 120, "and its ink is dim");
  }

  // --- the close caption is the one hue, and only under the pointer -------
  {
    const auto resting = CaptionSurface(false, false, true, false, 1);
    Check(resting.top.a == 0.0f, "a resting close button has no colour");
    const auto hovered = CaptionSurface(true, false, true, false, 1);
    Check(GetRValue(hovered.top.r * 255) > 150 &&
              GetRValue(hovered.top.r * 255) > hovered.top.g * 255 * 1.6f,
          "the close caption turns red under the pointer");
    const auto plain = CaptionSurface(true, false, false, false, 1);
    Check(Nearly(plain.top.r, plain.top.g) && Nearly(plain.top.g, plain.top.b),
          "the other captions stay monochrome");
  }

  // --- ink stays legible on the material ----------------------------------
  {
    ControlState hover;
    hover.hover = true;
    const auto idle = ControlInk(ControlState{}, false);
    const auto lit = ControlInk(hover, false);
    Check(GetRValue(lit) > GetRValue(idle), "hover lifts the ink");
    Check(GetRValue(idle) >= 170, "idle ink is bright enough to read");
    const auto accent = ControlInk([] {
      ControlState s;
      s.role = ControlRole::Accent;
      return s;
    }(), false);
    // An accent control is at rest and never dimmed: its ink is the active ink.
    ControlState active;
    active.active = true;
    Check(accent == ControlInk(active, false),
          "the accent ink is the active ink");
  }

  // --- one radius per role, everywhere ------------------------------------
  {
    Check(ControlRadius(ControlRole::Ghost, 1) == ControlRadius(ControlRole::Window, 1),
          "ghost and window buttons share a radius");
    Check(ControlRadius(ControlRole::Capsule, 2) ==
              2 * ControlRadius(ControlRole::Capsule, 1),
          "the radius scales with DPI");
  }

  // --- the field is always present, and focus lifts it --------------------
  {
    const auto quiet = FieldSurface(false, false, 1);
    const auto focus = FieldSurface(true, false, 1);
    Check(focus.top.a >= quiet.top.a, "focus does not make the field lighter than glass");
    Check(focus.border.a > quiet.border.a, "but its hairline brightens");
    const auto hovered = FieldSurface(false, true, 1);
    Check(hovered.border.a > quiet.border.a, "and hover brightens it a little");
  }

  // --- the security indicator is silver, not a claim of colour ------------
  {
    const auto secure = SecurityInk(Security::Secure, false);
    const auto insecure = SecurityInk(Security::Insecure, false);
    Check(Nearly(static_cast<float>(GetRValue(secure)),
                 static_cast<float>(GetBValue(secure)), 8.0f),
          "secure is a neutral silver");
    Check(GetRValue(insecure) > GetBValue(insecure), "insecure carries a warm tone");
  }

  if (failures == 0) std::printf("monochrome_control: all checks passed\n");
  return failures == 0 ? 0 : 1;
}
