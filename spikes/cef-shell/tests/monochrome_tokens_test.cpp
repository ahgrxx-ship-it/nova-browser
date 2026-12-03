// Monochrome Spaces palette contract (M0086).
//
// Pure header, no Windows. It fails the build when a token edit drops a text
// pair below WCAG AA, when the schemes are inverted, or when a hue sneaks into
// the accent. Run with the other Linux contracts:
//   g++ -std=c++20 -O2 -I src tests/monochrome_tokens_test.cpp -o monochrome_tokens && ./monochrome_tokens
#include "monochrome_tokens.h"

#include <cmath>
#include <cstdio>
#include <string>

using namespace nort::mono;

namespace {

int failures = 0;

void AtLeast(const std::string& name, Ink foreground, Ink background, double minimum) {
  const double ratio = Contrast(foreground, background);
  const bool ok = ratio + 1e-9 >= minimum;
  if (!ok) ++failures;
  std::printf("%-52s %5.2f  %s (min %.2f)\n", name.c_str(), ratio, ok ? "ok" : "FAIL",
              minimum);
}

void Between(const std::string& name, double value, double low, double high) {
  const bool ok = value + 1e-9 >= low && value - 1e-9 <= high;
  if (!ok) ++failures;
  std::printf("%-52s %5.2f  %s (%.2f..%.2f)\n", name.c_str(), value, ok ? "ok" : "FAIL", low,
              high);
}

int Spread(Ink color) {
  const int high = std::max({color.r, color.g, color.b});
  const int low = std::min({color.r, color.g, color.b});
  return high - low;
}

}  // namespace

int main() {
  // Pearl: primary and secondary text must stay AA on both canvas and cards.
  AtLeast("pearl ink on canvas", ink::kPearlInk, ink::kPearlCanvas, 7.0);
  AtLeast("pearl ink on surface", ink::kPearlInk, ink::kPearlSurface, 7.0);
  AtLeast("pearl ink on selected row", ink::kPearlInk, ink::kPearlSelected, 7.0);
  AtLeast("pearl secondary on canvas", ink::kPearlInkSoft, ink::kPearlCanvas, 4.5);
  AtLeast("pearl secondary on surface", ink::kPearlInkSoft, ink::kPearlSurface, 4.5);
  AtLeast("pearl tertiary label on canvas", ink::kPearlInkMuted, ink::kPearlCanvas, 4.5);
  AtLeast("pearl focus ring on canvas", ink::kPearlFocus, ink::kPearlCanvas, 3.0);
  AtLeast("pearl on-accent text", ink::kPearlOnAccent, ink::kPearlAccent, 4.5);

  // Obsidian: same pairs, inverted surfaces.
  AtLeast("obsidian ink on canvas", ink::kObsidianInk, ink::kObsidianCanvas, 7.0);
  AtLeast("obsidian ink on surface", ink::kObsidianInk, ink::kObsidianSurface, 7.0);
  AtLeast("obsidian ink on selected row", ink::kObsidianInk, ink::kObsidianSelected, 7.0);
  AtLeast("obsidian secondary on canvas", ink::kObsidianInkSoft, ink::kObsidianCanvas, 4.5);
  AtLeast("obsidian secondary on surface", ink::kObsidianInkSoft, ink::kObsidianSurface, 4.5);
  AtLeast("obsidian tertiary label on canvas", ink::kObsidianInkMuted, ink::kObsidianCanvas, 4.5);
  AtLeast("obsidian focus ring on canvas", ink::kObsidianFocus, ink::kObsidianCanvas, 3.0);
  AtLeast("obsidian on-accent text", ink::kObsidianOnAccent, ink::kObsidianAccent, 4.5);

  // Badges pair a muted tone with its soft fill and always carry a word.
  AtLeast("pearl success badge", ink::kPearlSuccess, ink::kPearlSuccessSoft, 4.5);
  AtLeast("pearl warn badge", ink::kPearlWarn, ink::kPearlWarnSoft, 4.5);
  AtLeast("pearl danger badge", ink::kPearlDanger, ink::kPearlDangerSoft, 4.5);
  AtLeast("obsidian success badge", ink::kObsidianSuccess, ink::kObsidianSuccessSoft, 4.5);
  AtLeast("obsidian warn badge", ink::kObsidianWarn, ink::kObsidianWarnSoft, 4.5);
  AtLeast("obsidian danger badge", ink::kObsidianDanger, ink::kObsidianDangerSoft, 4.5);

  // A hairline is visible but never a band.
  Between("pearl hairline over canvas", Contrast(ink::kPearlLine, ink::kPearlCanvas), 1.03, 1.35);
  Between("obsidian hairline over canvas", Contrast(ink::kObsidianLine, ink::kObsidianCanvas),
          1.03, 1.60);

  // Scheme shape: pearl lightens with elevation, obsidian does not invert it.
  const double pearl_canvas = Luminance(ink::kPearlCanvas);
  const double pearl_raised = Luminance(ink::kPearlRaised);
  const double obsidian_canvas = Luminance(ink::kObsidianCanvas);
  const double obsidian_raised = Luminance(ink::kObsidianRaised);
  Between("pearl canvas is light", pearl_canvas, 0.80, 1.0);
  Between("obsidian canvas is dark", obsidian_canvas, 0.0, 0.01);
  Between("pearl elevation gains light", pearl_raised - pearl_canvas, 0.0, 0.06);
  Between("obsidian elevation gains light", obsidian_raised - obsidian_canvas, 0.0, 0.02);

  // No hue in the chrome: the accent is a neutral ink, never blue.
  Between("pearl accent neutrality", Spread(ink::kPearlAccent), 0.0, 6.0);
  Between("obsidian accent neutrality", Spread(ink::kObsidianAccent), 0.0, 4.0);
  Between("pearl accent is not blue",
          static_cast<double>(ink::kPearlAccent.b) - ink::kPearlAccent.r, -8.0, 8.0);
  Between("obsidian accent is not blue",
          static_cast<double>(ink::kObsidianAccent.b) - ink::kObsidianAccent.r, -8.0, 8.0);

  // The two schemes really are different surfaces.
  Between("schemes are distinct", std::fabs(pearl_canvas - obsidian_canvas), 0.5, 1.0);

  if (failures) {
    std::printf("monochrome tokens: %d check(s) failed\n", failures);
    return 1;
  }
  std::printf("monochrome tokens: all checks passed\n");
  return 0;
}
