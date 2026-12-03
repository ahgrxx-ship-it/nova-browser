// SESSION-REVIEW-01 regression (M0064, Agent 4).
//
// Complements session_shape_test.cpp (Verde, a33c552) without duplicating it.
// Verifies that every field SaveSession persists is tracked by Shape, so no
// direct TabManager mutation can skip a write, and quantifies the shadow-copy
// cost (Capture with frequent change, retained memory for 64/8/3).
//
// Build target: session_shape_regression_test (see CMakeLists.txt).
#include "session_shape.h"

#include <chrono>
#include <cstdio>
#include <string>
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

template <typename Mutate>
void Detects(const char* what, Mutate mutate) {
  TabManager manager = Build();
  const auto shape = nort::session::Capture(manager);
  Expect(nort::session::Matches(shape, manager), what);
  mutate(manager);
  Expect(!nort::session::Matches(shape, manager), what);
}

// Rough retained-byte estimate for the shadow copy: struct payloads plus the
// heap the std::wstring members own (capacity * 2 bytes, UTF16).
std::size_t RetainedBytes(const nort::session::Shape& shape) {
  std::size_t bytes = sizeof(shape) + shape.tabs.capacity() * sizeof(nort::session::ShapeTab) +
                      shape.groups.capacity() * sizeof(nort::session::ShapeGroup) +
                      shape.workspaces.capacity() * sizeof(nort::session::ShapeWorkspace);
  for (const auto& tab : shape.tabs) bytes += (tab.address.capacity() + tab.title.capacity()) * 2;
  for (const auto& group : shape.groups) bytes += group.name.capacity() * 2;
  for (const auto& workspace : shape.workspaces) {
    bytes += workspace.name.capacity() * 2 + workspace.tabs.capacity() * sizeof(nort::session::ShapeSeed);
    for (const auto& seed : workspace.tabs) bytes += (seed.address.capacity() + seed.title.capacity()) * 2;
  }
  return bytes;
}

}  // namespace

int main() {
  // --- Coverage gaps vs session_shape_test.cpp ---
  Detects("reorder detected", [](TabManager& m) { m.Move(1, 5); });
  Detects("group color detected",
          [](TabManager& m) { m.SetGroupColor(m.Groups().front().id, 5); });
  // Workspace seeds are persisted but only change through SaveWorkspace (the
  // public accessor is const). Change a tab, re-save the space so its seed
  // captures the change, then revert the tab: only the seed now differs.
  Detects("workspace reseed detected", [](TabManager& m) {
    auto* tab = m.Find(1);
    const auto saved = tab->address;
    tab->address = L"https://changed.example/";
    m.SaveWorkspace(L"Space 0");
    tab->address = saved;
  });
  // Raw comparison must catch what the JSON writer would normalize away.
  Detects("utf16 control-char title detected",
          [](TabManager& m) { m.Find(3)->title = L"Bad\x01Title"; });
  Detects("utf16 trailing high-surrogate detected",
          [](TabManager& m) { m.Find(4)->title = L"End\xD800"; });

  // --- Capture cost with frequent change (the shadow rebuild) ---
  {
    TabManager manager = Build();
    constexpr int kRounds = 200000;
    const auto started = std::chrono::steady_clock::now();
    std::size_t sink = 0;
    for (int round = 0; round < kRounds; ++round) {
      const auto shape = nort::session::Capture(manager);
      sink += shape.tabs.size();
    }
    const auto elapsed =
        std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - started);
    Expect(sink == static_cast<std::size_t>(kRounds) * 64, "capture produced every tab");
    std::printf("session shape regression: Capture %d rounds of 64 tabs in %.1f ms (%.3f us each)\n",
                kRounds, elapsed.count() / 1000.0, elapsed.count() / kRounds);
  }

  // --- Retained shadow memory for 64 tabs / 8 groups / 3 workspaces ---
  {
    TabManager manager = Build();
    const auto shape = nort::session::Capture(manager);
    const std::size_t bytes = RetainedBytes(shape);
    std::printf("session shape regression: retained shadow ~%zu bytes (%.1f KiB) for 64/8/3\n",
                bytes, static_cast<double>(bytes) / 1024.0);
    Expect(bytes > 0 && bytes < 1 << 20, "shadow copy is bounded");
  }

  if (failures) std::printf("%d checks failed\n", failures);
  return failures == 0 ? 0 : 1;
}