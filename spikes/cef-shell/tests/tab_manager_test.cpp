#include "tab_manager.h"

#include <algorithm>
#include <iostream>
#include <limits>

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
    if (!Check(restored.PendingCount() == static_cast<std::size_t>(count) - 1,
               "deferred restore count")) return 1;
    restored.Select(1000);
    if (!Check(restored.BindPending(1000,7) && restored.ActiveId()==7 &&
               restored.IdAt(0)==7 && restored.Find(7)->title==L"retained title" &&
               restored.Find(7)->address==L"https://example.com/" &&
               !restored.Find(7)->pending && !restored.BindPending(7,8) &&
               !restored.BindPending(1001,7), "materialize once without reorder or collision")) return 1;
    if (!Check(restored.Remove(1001) &&
               restored.Tabs().size() == static_cast<std::size_t>(count) - 1 &&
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
    // Reference a group that actually exists: a seed never revives a dangling id.
    const int kept = reopen.CreateGroup(L"Kept", 0);
    reopen.Find(2)->group = kept;
    if (!Check(reopen.Remove(2) && reopen.Remove(1) && reopen.ClosedCount() == 2,
               "close records history")) return 1;
    if (!Check(reopen.ReopenClosed(3) && reopen.ActiveId() == 3 &&
               reopen.Find(3)->address == L"https://first.example/" &&
               reopen.Find(3)->title == L"First" && reopen.Find(3)->pending &&
               reopen.ClosedCount() == 1, "reopen restores most recent close")) return 1;
    if (!Check(reopen.ReopenClosed(4) && reopen.Find(4)->pinned &&
               reopen.Find(4)->group == kept && reopen.Find(4)->address == L"https://second.example/" &&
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
#if defined(_WIN32)
    grouped.Find(3)->title = L"\u00d1AND\u00da";
    if (!Check(grouped.Search(L"\u00f1and\u00fa").size() == 1,
               "accented search folds with the thread locale")) return 1;
#endif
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
    const auto tabs_before_overflow = spaces.Tabs().size();
    if (!Check(!spaces.OpenWorkspace(L"Research", std::numeric_limits<int>::max(), &added) &&
               spaces.Tabs().size() == tabs_before_overflow,
               "workspace rejects identifier overflow")) return 1;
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

  // Group registry: names, colors, collapse, removal without closing tabs.
  {
    TabManager groups;
    groups.Add(1); groups.Add(2); groups.Add(3);
    const int research = groups.CreateGroup(L"Research", 3);
    const int media = groups.CreateGroup(L"", 99);
    if (!Check(research > 0 && media > 0 && research != media &&
               groups.FindGroup(media)->name == L"Group " + std::to_wstring(media) &&
               groups.FindGroup(media)->color == TabManager::kMaxGroupColor,
               "group creation defaults and color clamping")) return 1;
    if (!Check(groups.AssignGroupTo({1, 2}, research) && groups.GroupOf(1) == research &&
               groups.GroupOf(2) == research && groups.GroupOf(3) == 0,
               "batch group assignment")) return 1;
    if (!Check(groups.RenameGroup(research, L"Papers") &&
               groups.FindGroup(research)->name == L"Papers" &&
               groups.SetGroupColor(research, 5) && groups.FindGroup(research)->color == 5 &&
               groups.SetGroupCollapsed(research, true) &&
               groups.FindGroup(research)->collapsed && !groups.RenameGroup(999, L"x") &&
               !groups.RenameGroup(research, L""), "group metadata updates")) return 1;
    if (!Check(groups.RemoveGroup(research) && groups.GroupOf(1) == 0 &&
               groups.GroupOf(2) == 0 && groups.Tabs().size() == 3 &&
               !groups.RemoveGroup(research), "removing a group keeps its tabs")) return 1;
    for (int index = 0; index < 24; ++index) groups.CreateGroup(L"G", 1);
    if (!Check(groups.CreateGroup(L"overflow", 1) == 0,
               "group count is bounded")) return 1;
  }

  // Names are bounded and clean: the session snapshot rejects a longer or
  // control-laden name, so creating one here would lose every saved group.
  {
    TabManager names;
    names.Add(1);
    const int group = names.CreateGroup(L"Ok", 1);
    if (!Check(!names.RenameGroup(group, std::wstring(81, L'x')),
               "a group name over the limit is refused")) return 1;
    if (!Check(!names.RenameGroup(group, L"bad\nname"),
               "a control character is refused in a group name")) return 1;
    if (!Check(!names.SaveWorkspace(std::wstring(81, L'w')),
               "a workspace name over the limit is refused")) return 1;
    if (!Check(names.SaveWorkspace(L"ok"), "a valid workspace name is stored")) return 1;
    if (!Check(!names.RenameWorkspace(L"ok", L"bad\tname"),
               "a control character is refused in a workspace name")) return 1;
    const auto long_title = std::wstring(200, L'z');
    const int generated = names.CreateGroup(long_title, 3);
    if (!Check(generated > 0 && names.FindGroup(generated)->name.size() <= 80,
               "an unusable title falls back to a bounded group name")) return 1;
  }

  // A collapsed group hides its tabs from the strip but keeps them alive, and
  // the active tab always stays reachable even when its own group is folded.
  {
    TabManager folding;
    folding.Add(1); folding.Add(2); folding.Add(3);
    const int group = folding.CreateGroup(L"Fold", 2);
    folding.AssignGroupTo({1, 2}, group);
    if (!Check(folding.VisibleTabs() == std::vector<int>({1, 2, 3}),
               "expanded groups keep every tab visible")) return 1;
    folding.SetGroupCollapsed(group, true);
    if (!Check(folding.VisibleTabs() == std::vector<int>({3}),
               "a collapsed group hides its tabs")) return 1;
    folding.Select(2);
    if (!Check(folding.VisibleTabs() == std::vector<int>({2, 3}),
               "the active tab stays visible inside a collapsed group")) return 1;
    folding.SetGroupCollapsed(group, false);
    if (!Check(folding.VisibleTabs() == std::vector<int>({1, 2, 3}),
               "expanding a group reveals its tabs again")) return 1;
    folding.SetGroupCollapsed(group, true);
    if (!Check(folding.RemoveGroup(group) && folding.VisibleTabs().size() == 3,
               "deleting a collapsed group releases its hidden tabs")) return 1;
  }

  // Saved group registry and workspaces return from a session snapshot.
  {
    TabManager saved;
    saved.Add(1); saved.Add(2);
    const std::vector<TabGroup> saved_groups{
        TabGroup{7, L"Research", 2, true}, TabGroup{9, L"Media", 4, false}};
    if (!Check(saved.RestoreGroups(saved_groups),
               "restore a saved group registry")) return 1;
    if (!Check(saved.FindGroup(7)->collapsed && saved.FindGroup(9)->color == 4 &&
               saved.CreateGroup(L"Next", 0) == 10,
               "restored groups keep ids and continue numbering")) return 1;
    if (!Check(saved.AssignGroup(1, 7) && saved.GroupOf(1) == 7,
               "assign a restored group")) return 1;
    const std::vector<Workspace> saved_workspaces{
        Workspace{L"Study", WorkspaceKind::Study,
                  {TabSeed{L"A", L"https://a.example/", true, 7}}}};
    if (!Check(saved.RestoreWorkspaces(saved_workspaces) &&
               saved.Workspaces().size() == 1 && saved.Workspaces()[0].tabs[0].group == 7,
               "restore a saved workspace")) return 1;
    std::vector<int> added;
    if (!Check(saved.OpenWorkspace(L"Study", 40, &added) && added.size() == 1 &&
               saved.Find(40)->pinned && saved.GroupOf(40) == 7,
               "a restored workspace opens with its pinned grouped tab")) return 1;
    TabManager bad;
    bad.Add(1);
    const std::vector<TabGroup> invalid_id{TabGroup{0, L"x", 1, false}};
    const std::vector<TabGroup> invalid_name{TabGroup{5, L"", 1, false}};
    const std::vector<TabGroup> duplicate_ids{
        TabGroup{5, L"x", 1, false}, TabGroup{5, L"y", 1, false}};
    const std::vector<TabGroup> too_many_groups(25, TabGroup{1, L"g", 0, false});
    if (!Check(!bad.RestoreGroups(invalid_id) &&
               !bad.RestoreGroups(invalid_name) &&
               !bad.RestoreGroups(duplicate_ids) &&
               !bad.RestoreGroups(too_many_groups) &&
               bad.Groups().empty(),
               "malformed group registries are rejected without mutating")) return 1;
    const std::vector<Workspace> unnamed_workspace{
        Workspace{L"", WorkspaceKind::Custom, {}}};
    const std::vector<Workspace> empty_workspace{
        Workspace{L"Empty", WorkspaceKind::Custom, {}}};
    const std::vector<Workspace> duplicate_workspaces{
        Workspace{L"Dup", WorkspaceKind::Custom, {TabSeed{}}},
        Workspace{L"Dup", WorkspaceKind::Custom, {TabSeed{}}}};
    if (!Check(!bad.RestoreWorkspaces(unnamed_workspace) &&
               !bad.RestoreWorkspaces(empty_workspace) &&
               !bad.RestoreWorkspaces(duplicate_workspaces) &&
               bad.Workspaces().empty(),
               "malformed workspaces are rejected without mutating")) return 1;
  }

  // A deleted group never reappears through a workspace or a closed tab.
  {
    TabManager spaces;
    spaces.Add(1);
    const int temporary = spaces.CreateGroup(L"Temp", 1);
    spaces.AssignGroup(1, temporary);
    if (!Check(spaces.SaveWorkspace(L"Space"), "save a grouped workspace")) return 1;
    spaces.Remove(1);  // The closed tab keeps its group seed until removal.
    if (!Check(spaces.RemoveGroup(temporary) &&
               spaces.Workspaces()[0].tabs[0].group == 0,
               "deleting a group clears saved workspace seeds")) return 1;
    if (!Check(spaces.ReopenClosed(2) && spaces.GroupOf(2) == 0,
               "a reopened tab never revives a deleted group")) return 1;
  }

  // Ordering respects the pinned block and is reversible.
  {
    TabManager order;
    order.Add(1); order.Add(2); order.Add(3);
    if (!Check(order.Move(3, 0) && order.IdAt(0) == 3 && order.IdAt(1) == 1 &&
               order.Undo() && order.IdAt(0) == 1 && order.IdAt(2) == 3,
               "move and undo inside the unpinned block")) return 1;
    order.SetPinned(2, true);
    if (!Check(order.IdAt(0) == 2 && order.Move(2, 2) && order.IdAt(0) == 2 &&
               order.Move(1, 0) && order.IdAt(1) == 1,
               "pinned tabs cannot leave or accept unpinned positions")) return 1;
    TabManager sorted;
    sorted.Add(1); sorted.Add(2); sorted.Add(3); sorted.Add(4);
    sorted.Find(1)->title = L"Zulu"; sorted.Find(1)->address = L"https://z.example/";
    sorted.Find(2)->title = L"alpha"; sorted.Find(2)->address = L"https://a.example/";
    sorted.Find(3)->title = L"Beta"; sorted.Find(3)->address = L"https://b.example/";
    sorted.Find(4)->title = L"Pinned"; sorted.Find(4)->address = L"https://p.example/";
    sorted.SetPinned(4, true);
    sorted.SortByTitle();
    std::vector<int> titles;
    for (const auto& tab : sorted.Tabs()) titles.push_back(tab.id);
    if (!Check(titles == std::vector<int>({4, 2, 3, 1}), "title sort keeps pinned first")) return 1;
    sorted.SortByAddress();
    titles.clear();
    for (const auto& tab : sorted.Tabs()) titles.push_back(tab.id);
    if (!Check(titles == std::vector<int>({4, 2, 3, 1}), "address sort is stable")) return 1;
  }

  // Selection survives rebinding and drops closed or unknown identifiers.
  {
    TabManager selection;
    selection.Add(1); selection.Add(2); selection.Add(3);
    selection.SetSelection({2, 9, 2, 1});
    if (!Check(selection.Selected().size() == 2 && selection.Selected()[0] == 2 &&
               selection.Selected()[1] == 1, "selection filters duplicates and unknown ids")) return 1;
    selection.ToggleSelection(2);
    selection.ToggleSelection(3);
    if (!Check(selection.Selected() == std::vector<int>({1, 3}), "selection toggles")) return 1;
    selection.Remove(3);
    if (!Check(selection.Selected() == std::vector<int>({1}), "close prunes selection")) return 1;
    selection.Find(1)->pending = true;
    if (!Check(selection.BindPending(1, 7) && selection.Selected() == std::vector<int>({7}),
               "bind keeps selection on the real browser id")) return 1;
    selection.ClearSelection();
    if (!Check(selection.Selected().empty(), "selection can be cleared")) return 1;
  }

  // Duplicate detection normalizes case, trailing slashes and fragments.
  {
    TabManager duplicates;
    duplicates.Add(1); duplicates.Add(2); duplicates.Add(3); duplicates.Add(4);
    duplicates.Add(5);
    duplicates.Find(1)->address = L"https://example.com/Page";
    duplicates.Find(2)->address = L"https://example.com/page/";
    duplicates.Find(3)->address = L"https://example.com/page#section";
    duplicates.Find(4)->address = L"https://other.example/";
    if (!Check(duplicates.Duplicates() == std::vector<int>({2, 3}),
               "duplicates are later repeats of the same address")) return 1;
    duplicates.Find(5)->address.clear();
    if (!Check(duplicates.Duplicates() == std::vector<int>({2, 3}),
               "home tabs are not duplicates")) return 1;
  }

  // Undo covers pin, group and order; stale entries are skipped.
  {
    TabManager undo;
    undo.Add(1); undo.Add(2); undo.Add(3);
    if (!Check(!undo.Undo(), "empty undo")) return 1;
    undo.SetPinned(2, true);
    undo.AssignGroup(2, 4);
    undo.Move(3, 1);
    if (!Check(undo.Undo() && undo.Undo() && undo.Undo() &&
               !undo.Find(2)->pinned && undo.GroupOf(2) == 0 && undo.IdAt(2) == 3,
               "undo reverts order, group and pin")) return 1;
    undo.SetPinned(1, true);
    undo.Remove(1);
    if (!Check(!undo.Undo(), "undo skips closed tabs")) return 1;
  }

  // Workspace lifecycle: kinds, rename, delete and bounded recovery.
  {
    TabManager spaces;
    spaces.Add(1); spaces.Add(2);
    spaces.Find(1)->address = L"https://study.example/";
    spaces.Find(2)->address = L"https://work.example/";
    if (!Check(spaces.SaveWorkspace(L"Study", WorkspaceKind::Study) &&
               spaces.Workspaces().front().kind == WorkspaceKind::Study &&
               spaces.SaveWorkspace(L"Study", WorkspaceKind::Work) &&
               spaces.Workspaces().front().kind == WorkspaceKind::Work,
               "workspace kind is stored and updated")) return 1;
    if (!Check(spaces.RenameWorkspace(L"Study", L"Focus") &&
               spaces.Workspaces().front().name == L"Focus" &&
               !spaces.RenameWorkspace(L"Focus", L"Focus") &&
               !spaces.RenameWorkspace(L"Missing", L"Other"), "workspace rename")) return 1;
    if (!Check(spaces.DeleteWorkspace(L"Focus") && spaces.Workspaces().empty() &&
               spaces.ClosedWorkspaceCount() == 1 && spaces.RestoreClosedWorkspace() &&
               spaces.Workspaces().size() == 1 && spaces.ClosedWorkspaceCount() == 0 &&
               !spaces.RestoreClosedWorkspace(), "workspace delete and recovery")) return 1;
    if (!Check(!spaces.SaveWorkspace(L""), "empty workspace name is rejected")) return 1;
  }

  // Unknown identifiers are rejected instead of corrupting state.
  {
    TabManager invalid;
    invalid.Add(1);
    if (!Check(!invalid.Move(9, 0) && !invalid.SetPinned(9, true) &&
               !invalid.Duplicate(9, 4) && !invalid.AssignGroup(9, 1) &&
               !invalid.AssignGroup(1, -1) && !invalid.Park(9, -1) &&
               !invalid.BindPending(9, 5), "unknown tab operations are rejected")) return 1;
    invalid.Find(1)->pending = true;
    if (!Check(!invalid.Duplicate(1, 2), "pending tabs are not duplicated")) return 1;
    if (!Check(!invalid.Cycle(false), "cycling needs two tabs")) return 1;
  }

  // Batch grouping reports a change only when a tab actually moves.
  {
    TabManager batch;
    batch.Add(1); batch.Add(2); batch.Add(3);
    const int group = batch.CreateGroup(L"Work", 2);
    if (!Check(group > 0 && batch.AssignGroupTo({1, 2}, group),
               "batch grouping changes ungrouped tabs")) return 1;
    if (!Check(!batch.AssignGroupTo({1, 2, 9}, group),
               "batch grouping is idempotent for unknown and grouped tabs")) return 1;
    if (!Check(batch.AssignGroupTo({3}, group) && batch.AssignGroupTo({3}, 0),
               "batch grouping can clear a group")) return 1;
    if (!Check(batch.RemoveGroup(group) && batch.GroupOf(1) == 0,
               "removing a group ungroups its tabs")) return 1;
  }

  // M0071: a dragged tab resolves to an anchor the manager owns, so the shell
  // never reproduces the pinned-block rules itself.
  {
    TabManager drag;
    for (int id = 1; id <= 5; ++id) drag.Add(id);
    drag.SetPinned(2, true);
    drag.SetPinned(1, true);
    // Order: 2,1 pinned; 3,4,5 unpinned. Pinning moves a tab to the end of
    // the pinned block, so pinning 2 then 1 leaves 2 first.
    // Dropping an unpinned tab over the pinned block lands it on the first
    // unpinned tab, never in front of a pinned one.
    if (!Check(drag.DropAnchor(5, 0) == 2, "unpinned drop over the pinned block keeps the block")) return 1;
    // Unpinned tabs start at position 2; the clamp keeps a pinned block intact.
    if (!Check(drag.DropAnchor(3, 2) == 0, "dropping a tab on itself asks for no move")) return 1;
    if (!Check(drag.DropAnchor(5, 2) == 3, "an unpinned tab lands on the first of its block")) return 1;
    if (!Check(drag.DropAnchor(5, 3) == 4, "position maps to the tab currently there")) return 1;
    if (!Check(drag.DropAnchor(5, 99) == 0, "past the end asks for the block end")) return 1;
    if (!Check(drag.DropAnchor(1, 2) == 0, "a pinned tab never anchors outside the pinned block")) return 1;
    if (!Check(drag.DropAnchor(2, 1) == 1, "a pinned tab anchors inside the pinned block")) return 1;
    if (!Check(drag.DropAnchor(99, 0) == 0, "unknown tabs have no anchor")) return 1;
    if (!Check(drag.Move(5, 2) && drag.IdAt(2) == 5, "the anchor move reorders the strip")) return 1;
  }

  // Undo is bounded and skips entries whose tab no longer exists.
  {
    TabManager bounded;
    for (int id = 1; id <= static_cast<int>(TabManager::kUndoLimit) + 5; ++id) {
      bounded.Add(id);
      bounded.SetPinned(id, true);
    }
    if (!Check(bounded.UndoCount() == TabManager::kUndoLimit,
               "undo history is bounded")) return 1;
    bounded.Remove(bounded.Tabs().back().id);
    const auto before = bounded.UndoCount();
    if (!Check(bounded.Undo() && bounded.UndoCount() < before,
               "undo skips a closed tab and continues")) return 1;
  }
}
