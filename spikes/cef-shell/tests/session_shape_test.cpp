#include "session_shape.h"

#include <chrono>
#include <cstdio>
#include <utility>

namespace {

int failures = 0;

void Expect(bool value, const char* what) {
  if (value) return;
  std::printf("FAIL %s\n", what);
  ++failures;
}

TabManager Build() {
  TabManager manager;
  for (int index = 0; index < 64; ++index) {
    const int id = index + 1;
    manager.Add(id);
    auto* tab = manager.Find(id);
    tab->title = L"Tab title " + std::to_wstring(index);
    tab->address = L"https://site" + std::to_wstring(index) + L".example/page";
  }
  manager.Select(1);
  for (int group = 0; group < 8; ++group) {
    const int id = manager.CreateGroup(L"Group " + std::to_wstring(group), group);
    manager.AssignGroup(group * 4 + 1, id);
  }
  for (int workspace = 0; workspace < 3; ++workspace) {
    manager.SaveWorkspace(L"Space " + std::to_wstring(workspace));
  }
  return manager;
}

// A captured shape must match the state it came from, and stop matching when
// any persisted field changes. Each case starts from a fresh manager because
// pinning and grouping reorder tabs, so inverse operations are not restorations.
template <typename Mutate>
void Detects(const char* what, Mutate mutate) {
  TabManager manager = Build();
  const auto shape = nort::session::Capture(manager);
  Expect(nort::session::Matches(shape, manager), what);
  mutate(manager);
  Expect(!nort::session::Matches(shape, manager), what);
}

}  // namespace

int main() {
  {
    TabManager manager = Build();
    const auto shape = nort::session::Capture(manager);
    Expect(nort::session::Matches(shape, manager), "fresh capture matches");
    Expect(shape.tabs.size() == 64 && shape.groups.size() == 8 && shape.workspaces.size() == 3,
           "shape carries every collection");
    Expect(shape.active == 0, "shape carries the active index");
  }

  Detects("title change detected", [](TabManager& m) { m.Find(3)->title = L"Other"; });
  Detects("address change detected",
          [](TabManager& m) { m.Find(5)->address = L"https://other.example/"; });
  Detects("pin change detected", [](TabManager& m) { m.SetPinned(7, true); });
  Detects("group assignment detected",
          [](TabManager& m) { m.AssignGroup(2, m.Groups().front().id); });
  Detects("collapse change detected",
          [](TabManager& m) { m.SetGroupCollapsed(m.Groups().front().id, true); });
  Detects("group rename detected",
          [](TabManager& m) { m.RenameGroup(m.Groups().front().id, L"Renamed"); });
  Detects("active change detected", [](TabManager& m) { m.Select(9); });
  Detects("added tab detected", [](TabManager& m) { m.Add(1000); });
  Detects("removed tab detected", [](TabManager& m) { m.Remove(64); });
  Detects("workspace change detected",
          [](TabManager& m) { m.RenameWorkspace(L"Space 0", L"Renamed space"); });

  // Cost on the hot path: the comparison itself, 64 tabs + 8 groups + 3 spaces.
  TabManager manager = Build();
  const auto shape = nort::session::Capture(manager);
  constexpr int kRounds = 200000;
  const auto started = std::chrono::steady_clock::now();
  int matches = 0;
  for (int round = 0; round < kRounds; ++round) {
    matches += nort::session::Matches(shape, manager) ? 1 : 0;
  }
  const auto elapsed = std::chrono::duration<double, std::micro>(
      std::chrono::steady_clock::now() - started);
  Expect(matches == kRounds, "every round matched");
  std::printf("session shape: %d matches of 64 tabs in %.1f ms (%.3f us each)\n",
              kRounds, elapsed.count() / 1000.0, elapsed.count() / kRounds);

  if (failures) std::printf("%d checks failed\n", failures);
  return failures == 0 ? 0 : 1;
}
