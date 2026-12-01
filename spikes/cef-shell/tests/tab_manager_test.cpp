#include "tab_manager.h"

#include <iostream>

namespace {
bool Check(bool success, const char* operation) {
  if (!success) std::cerr << operation << " failed\n";
  return success;
}
}  // namespace

int main() {
  {
    TabManager queue;
    queue.Add(1); queue.Find(1)->pending = true;
    queue.Add(2); queue.Find(2)->pending = true;
    queue.Add(3); queue.Find(3)->pending = true; queue.Find(3)->optimized = true;
    queue.Add(4);
    if (!Check(queue.NextPendingRestore({99,3,2},false)==2 &&
               queue.NextPendingRestore({},false)==0 &&
               queue.NextPendingRestore({},true)==1,
               "preferred restore before one optional neighbor; no manual-unload wake")) return 1;
    queue.Find(4)->loading=true;
    if (!Check(queue.NextPendingRestore({2},true)==0,"active navigation vetoes preloads")) return 1;
    queue.Find(4)->loading=false;
    if (!Check(queue.BindPending(2,5) && queue.NextPendingRestore({1},true)==0 &&
               queue.ActiveId()==4,"one background restore in flight; selection retained")) return 1;
    queue.Find(5)->restoring=false; queue.Find(5)->loading=true;
    if (!Check(queue.NextPendingRestore({1},true)==0,"HTTP load still blocks next creation")) return 1;
    queue.Find(5)->loading=false;
    if (!Check(queue.NextPendingRestore({2,1},false)==1 &&
               queue.Remove(1) && queue.NextPendingRestore({1,3},true)==0,
               "completed restore advances; stale and manually unloaded slots stay untouched")) return 1;
  }
  for (int count : {5, 10, 20}) {
    TabManager restored;
    for (int i = 0; i < count; ++i) {
      restored.Add(1000+i);
      auto* tab = restored.Find(1000+i);
      tab->pending = i != count/2;
      tab->title = L"retained title";
      tab->address = L"https://example.com/";
    }
    restored.Select(1000+count/2);
    if (!Check(restored.PendingCount() == count-1, "deferred restore count")) return 1;
    restored.Select(1000);
    if (!Check(restored.BindPending(1000,7) && restored.ActiveId()==7 &&
               restored.IdAt(0)==7 && restored.Find(7)->title==L"retained title" &&
               restored.Find(7)->address==L"https://example.com/" &&
               !restored.Find(7)->pending && !restored.BindPending(7,8) &&
               !restored.BindPending(1001,7), "materialize once without reorder or collision")) return 1;
    if (!Check(restored.Remove(1001) && restored.Tabs().size()==count-1 &&
               restored.ActiveId()==7, "close pending without disturbing loaded tab")) return 1;
  }
  TabManager parked;
  parked.Add(41);parked.Find(41)->title=L"keep";parked.Find(41)->address=L"https://example.com/?q=x#part";
  parked.Add(42);
  if(!Check(parked.Park(41,1000) && parked.IdAt(0)==1000 && parked.ActiveId()==42 &&
      parked.Find(1000)->pending && parked.Find(1000)->optimized &&
      parked.Find(1000)->title==L"keep" && !parked.Park(1000,1001) &&
      !parked.Park(42,1000) && parked.BindPending(1000,43) &&
      parked.Find(43)->address==L"https://example.com/?q=x#part" && parked.Find(43)->restoring,
      "park only closed view; retain metadata and materialize without reorder"))return 1;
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
