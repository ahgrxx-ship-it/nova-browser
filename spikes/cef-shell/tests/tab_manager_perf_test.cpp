#include "tab_manager.h"

#include <chrono>
#include <iostream>
#include <string>

namespace {
using Clock = std::chrono::steady_clock;

long long Millis(Clock::time_point start) {
  return static_cast<long long>(
      std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count());
}

bool Under(long long millis, long long limit, const char* operation) {
  std::cout << operation << ": " << millis << " ms (limit " << limit << ")\n";
  return millis <= limit;
}
}  // namespace

int main() {
  TabManager tabs;
  constexpr int kTabs = 500;
  for (int id = 1; id <= kTabs; ++id) {
    if (!tabs.Add(id)) return 1;
    auto* tab = tabs.Find(id);
    tab->title = L"Tab " + std::to_wstring(id);
    tab->address = L"https://example.com/page/" + std::to_wstring(id);
  }

  auto start = Clock::now();
  for (int iteration = 0; iteration < 200; ++iteration) {
    const auto matches = tabs.Search(L"page/49");
    if (matches.size() != 11) return 1;  // 49, 490..499
  }
  if (!Under(Millis(start), 500, "200 searches over 500 tabs")) return 1;

  start = Clock::now();
  for (int step = 0; step < 100; ++step) {
    const int id = 1 + step;
    if (!tabs.Move(id, static_cast<std::size_t>(kTabs - 1))) return 1;
  }
  if (!Under(Millis(start), 500, "100 reorders over 500 tabs")) return 1;

  start = Clock::now();
  tabs.SortByTitle();
  if (!Under(Millis(start), 200, "title sort over 500 tabs")) return 1;

  start = Clock::now();
  for (int iteration = 0; iteration < 20; ++iteration) {
    if (tabs.Duplicates().size() != 0) return 1;
  }
  if (!Under(Millis(start), 200, "20 duplicate scans over 500 tabs")) return 1;

  return 0;
}
