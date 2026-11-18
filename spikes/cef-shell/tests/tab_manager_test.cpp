#include "tab_manager.h"

#include <iostream>

namespace {
bool Check(bool success, const char* operation) {
  if (!success) std::cerr << operation << " failed\n";
  return success;
}
}  // namespace

int main() {
  TabManager tabs;
  if (!Check(tabs.ActiveId() == 0 && !tabs.Cycle(false) && !tabs.Remove(1),
             "empty manager")) return 1;
  if (!Check(tabs.Add(41) && tabs.Add(9) && tabs.Add(55) &&
             !tabs.Add(9) && !tabs.Add(0), "unique browser identifiers")) return 1;
  if (!Check(tabs.ActiveId() == 55 && tabs.IdAt(0) == 41 &&
             tabs.IdAt(1) == 9 && tabs.IdAt(3) == 0 &&
             tabs.IndexOf(12) == -1, "ordered and bounded indices")) return 1;

  auto* first = tabs.Find(41);
  first->address = L"https://example.com/";
  first->title = L"Example Domain";
  first->can_go_back = true;
  tabs.Find(9)->address = L"https://www.wikipedia.org/";
  if (!Check(tabs.Cycle(false) && tabs.ActiveId() == 41 &&
             tabs.Find(tabs.ActiveId())->title == L"Example Domain" &&
             tabs.Find(tabs.ActiveId())->can_go_back &&
             tabs.Cycle(true) && tabs.ActiveId() == 55,
             "keyboard cycling and preserved independent state")) return 1;

  if (!Check(tabs.Select(9) && tabs.ActiveId() == 9 && !tabs.Select(0) &&
             tabs.Find(9)->address == L"https://www.wikipedia.org/" &&
             !tabs.Find(9)->can_go_back, "selection by stable id")) return 1;
  if (!Check(tabs.Remove(9) && tabs.ActiveId() == 55 &&
             tabs.Remove(55) && tabs.ActiveId() == 41 &&
             tabs.Find(41)->address == L"https://example.com/", "neighbor after close")) return 1;
  if (!Check(tabs.Add(72) && tabs.Remove(41) && tabs.ActiveId() == 72 &&
             tabs.Remove(72) && tabs.ActiveId() == 0 && tabs.Tabs().empty(),
             "background close and final close")) return 1;
}
