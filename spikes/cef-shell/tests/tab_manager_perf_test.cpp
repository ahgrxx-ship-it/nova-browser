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

bool Under(long long millis, long long limit, const std::wstring& label) {
  std::wcout << label << L": " << millis << L" ms (limit " << limit << L")\n";
  return millis <= limit;
}

// Measures the operations that run on the GUI thread every time the tab strip
// changes. The limits grow with the tab count, so a regression shows up as a
// superlinear jump rather than a fixed budget.
bool Run(int tab_count) {
  TabManager tabs;
  for (int id = 1; id <= tab_count; ++id) {
    if (!tabs.Add(id)) return false;
    auto* tab = tabs.Find(id);
    tab->title = L"Tab " + std::to_wstring(id);
    tab->address = L"https://example.com/page/" + std::to_wstring(id);
  }
  int expected = 0;
  for (int id = 1; id <= tab_count; ++id) {
    const auto address = L"https://example.com/page/" + std::to_wstring(id);
    if (address.find(L"page/49") != std::wstring::npos) ++expected;
  }

  auto start = Clock::now();
  for (int iteration = 0; iteration < 200; ++iteration) {
    if (static_cast<int>(tabs.Search(L"page/49").size()) != expected) return false;
  }
  const long long search_ms = Millis(start);
  if (!Under(search_ms, 200 + tab_count / 2, std::to_wstring(tab_count) + L" tabs: 200 searches"))
    return false;

  start = Clock::now();
  for (int step = 0; step < 100; ++step) {
    if (!tabs.Move(1 + step, static_cast<std::size_t>(tab_count - 1))) return false;
  }
  const long long move_ms = Millis(start);
  if (!Under(move_ms, 200 + tab_count, std::to_wstring(tab_count) + L" tabs: 100 reorders"))
    return false;

  start = Clock::now();
  tabs.SortByTitle();
  const long long sort_ms = Millis(start);
  if (!Under(sort_ms, 100 + tab_count / 2, std::to_wstring(tab_count) + L" tabs: title sort"))
    return false;

  start = Clock::now();
  for (int iteration = 0; iteration < 20; ++iteration) {
    if (!tabs.Duplicates().empty()) return false;
  }
  const long long duplicates_ms = Millis(start);
  if (!Under(duplicates_ms, 100 + tab_count, std::to_wstring(tab_count) + L" tabs: 20 duplicate scans"))
    return false;

  return true;
}
}  // namespace

int main() {
  for (const int count : {100, 500, 1000}) {
    if (!Run(count)) {
      std::wcerr << L"performance check failed at " << count << L" tabs\n";
      return 1;
    }
  }
  return 0;
}
