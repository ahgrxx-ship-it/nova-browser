#include "tab_manager.h"

#include <algorithm>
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

  // Reopen closed tabs (Ctrl+Shift+T): last-in-first-out with retained metadata.
  {
    TabManager reopen;
    if (!Check(!reopen.ReopenClosed(500), "empty closed history")) return 1;
    reopen.Add(1);
    reopen.Find(1)->title = L"First";
    reopen.Find(1)->address = L"https://first.example/";
    reopen.Add(2);
    reopen.Find(2)->title = L"Second";
    reopen.Find(2)->address = L"https://second.example/";
    reopen.Find(2)->pinned = true;
    reopen.Find(2)->group = 4;
    if (!Check(reopen.Remove(2) && reopen.Remove(1) && reopen.ClosedCount() == 2,
               "close records history")) return 1;
    if (!Check(reopen.ReopenClosed(3) && reopen.ActiveId() == 3 &&
               reopen.Find(3)->address == L"https://first.example/" &&
               reopen.Find(3)->title == L"First" && reopen.Find(3)->pending &&
               reopen.ClosedCount() == 1, "reopen restores most recent close")) return 1;
    if (!Check(reopen.ReopenClosed(4) && reopen.Find(4)->pinned &&
               reopen.Find(4)->group == 4 && reopen.Find(4)->address == L"https://second.example/" &&
               reopen.IdAt(0) == 4 && reopen.ClosedCount() == 0,
               "reopen preserves pin, group and pinned order")) return 1;
    if (!Check(!reopen.ReopenClosed(4) && !reopen.ReopenClosed(0),
               "reopen rejects duplicate and invalid ids")) return 1;
    TabManager bounded;
    for (int i = 1; i <= 30; ++i) { bounded.Add(i); bounded.Remove(i); }
    if (!Check(bounded.ClosedCount() == TabManager::kClosedLimit,
               "closed history is bounded")) return 1;
  }

  // Pinned tabs are contiguous and first; unpinning returns them to the block.
  {
    TabManager pinned;
    pinned.Add(1); pinned.Add(2); pinned.Add(3);
    if (!Check(pinned.SetPinned(3, true) && pinned.IdAt(0) == 3 &&
               pinned.SetPinned(2, true) && pinned.IdAt(0) == 3 &&
               pinned.IdAt(1) == 2 && pinned.IdAt(2) == 1 &&
               pinned.SetPinned(3, true), "pin keeps a contiguous prefix")) return 1;
    if (!Check(pinned.SetPinned(3, false) && pinned.IdAt(0) == 2 &&
               pinned.IdAt(1) == 3 && pinned.IdAt(2) == 1,
               "unpin returns to the first unpinned position")) return 1;
    pinned.Add(9);
    if (!Check(pinned.IdAt(0) == 2 && pinned.IdAt(3) == 9 && pinned.IdAt(2) == 1 &&
               !pinned.SetPinned(0, true), "new tabs join the unpinned block")) return 1;
  }

  // Duplicate copies metadata without a view; the shell binds the CEF browser.
  {
    TabManager dup;
    dup.Add(10); dup.Add(11);
    dup.Find(10)->address = L"https://example.com/a";
    dup.Find(10)->title = L"A";
    dup.Find(10)->pinned = true;
    dup.Find(10)->group = 2;
    if (!Check(dup.Duplicate(10, 12) && dup.ActiveId() == 12 && dup.IdAt(1) == 12 &&
               dup.Find(12)->address == L"https://example.com/a" &&
               dup.Find(12)->title == L"A" && dup.Find(12)->pinned &&
               dup.Find(12)->group == 2 && dup.Find(12)->pending &&
               !dup.Find(12)->can_go_back, "duplicate retains metadata and selects")) return 1;
    if (!Check(!dup.Duplicate(99, 13) && !dup.Duplicate(10, 12) &&
               !dup.Duplicate(10, 0) && !dup.Duplicate(12, 14),
               "duplicate rejects unknown, colliding and pending sources")) return 1;
  }

  // Groups and tab search feed the picker without reordering tabs.
  {
    TabManager grouped;
    grouped.Add(1); grouped.Add(2); grouped.Add(3);
    grouped.Find(1)->title = L"Docs";
    grouped.Find(1)->address = L"https://docs.example/";
    grouped.Find(2)->title = L"News";
    grouped.Find(2)->address = L"https://news.example/";
    if (!Check(grouped.AssignGroup(2, 7) && grouped.GroupOf(2) == 7 &&
               grouped.GroupOf(1) == 0 && grouped.AssignGroup(2, 0) &&
               grouped.GroupOf(2) == 0 && !grouped.AssignGroup(9, 1) &&
               !grouped.AssignGroup(1, -1), "group assignment and removal")) return 1;
    grouped.AssignGroup(2, 3);
    const auto docs = grouped.Search(L"DOCS");
    if (!Check(docs.size() == 1 && docs.front() == 1 &&
               grouped.Search(L"news.example").size() == 1 &&
               grouped.Search(L"").size() == 3 && grouped.Search(L"missing").empty(),
               "case-insensitive tab search")) return 1;
  }

  // Workspaces snapshot the current tabs and reopen them as pending tabs.
  {
    TabManager spaces;
    spaces.Add(1); spaces.Add(2);
    spaces.Find(1)->title = L"One";
    spaces.Find(1)->address = L"https://one.example/";
    spaces.Find(2)->title = L"Two";
    spaces.Find(2)->address = L"https://two.example/";
    spaces.Find(2)->pinned = true;
    if (!Check(spaces.SaveWorkspace(L"Research") &&
               spaces.Workspaces().size() == 1 &&
               spaces.Workspaces().front().name == L"Research" &&
               spaces.Workspaces().front().tabs.size() == 2,
               "save workspace snapshot")) return 1;
    std::vector<int> added;
    if (!Check(spaces.OpenWorkspace(L"Research", 100, &added) &&
               added.size() == 2 && spaces.ActiveId() == 100 &&
               spaces.Find(101)->pinned && spaces.Find(101)->address == L"https://two.example/" &&
               spaces.Find(100)->pending && spaces.ClosedCount() == 0,
               "open workspace recreates pending tabs")) return 1;
    if (!Check(!spaces.OpenWorkspace(L"Missing", 200, &added) &&
               !spaces.OpenWorkspace(L"Research", 101, &added) &&
               !spaces.OpenWorkspace(L"Research", 0, &added) &&
               !spaces.SaveWorkspace(L""), "workspace rejects clashes and empty names")) return 1;
    spaces.Find(1)->address = L"https://changed.example/";
    if (!Check(spaces.SaveWorkspace(L"Research") &&
               spaces.Workspaces().size() == 1,
               "saving an existing workspace replaces it")) return 1;
    const auto stored = spaces.Workspaces().front().tabs;
    if (!Check(std::any_of(stored.begin(), stored.end(), [](const TabSeed& seed) {
                 return seed.address == L"https://changed.example/";
               }), "replacement stores the current tab set")) return 1;
    for (int i = 2; i <= 9; ++i)
      spaces.SaveWorkspace(L"W" + std::to_wstring(i));
    if (!Check(spaces.Workspaces().size() == TabManager::kWorkspaceLimit,
               "workspace count is bounded")) return 1;
  }

  // Audio state gates helpers only; mute never fabricates audibility.
  {
    TabManager audio;
    audio.Add(1); audio.Add(2);
    audio.SetAudible(1, true);
    audio.SetAudible(2, true);
    audio.SetMuted(2, true);
    if (!Check(audio.AudibleCount() == 1 && audio.Find(1)->audible &&
               !audio.Find(1)->muted && audio.Find(2)->muted,
               "audible count excludes muted tabs")) return 1;
    audio.SetMuted(9, true);
    audio.SetAudible(9, true);
    if (!Check(!audio.Find(9), "audio updates ignore unknown tabs")) return 1;
  }
}
