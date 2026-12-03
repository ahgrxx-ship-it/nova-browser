#pragma once

// What the tab strip has to change for a new list of tabs.
//
// `NativeShell::SetTabs` used to delete every item and insert it again on each
// refresh, and it relaid out the whole window row afterwards. Most refreshes
// keep the same tabs and only rename one of them, so the strip now compares the
// identifiers it already shows with the incoming ones: the same list in the same
// order only needs the titles that changed.
#include <cstddef>
#include <string>
#include <vector>

namespace nort::tabs {

struct StripPlan {
  // True when the identifiers differ: the control has to be rebuilt in order.
  bool rebuild = false;
  // Indices whose visible label differs; empty on a rebuild.
  std::vector<std::size_t> renamed;
};

inline StripPlan Plan(const std::vector<int>& shown_ids,
                      const std::vector<std::wstring>& shown_titles,
                      const std::vector<int>& ids,
                      const std::vector<std::wstring>& titles) {
  StripPlan plan;
  if (shown_ids != ids || shown_titles.size() != titles.size()) {
    plan.rebuild = true;
    return plan;
  }
  for (std::size_t index = 0; index < titles.size(); ++index) {
    if (shown_titles[index] != titles[index]) plan.renamed.push_back(index);
  }
  return plan;
}

}  // namespace nort::tabs
