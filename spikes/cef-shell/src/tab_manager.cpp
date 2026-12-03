#include "tab_manager.h"

#include <algorithm>
#include <cwctype>
#include <limits>
#include <unordered_map>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {
std::wstring Fold(std::wstring value) {
#if defined(_WIN32)
  // CharLowerBuffW follows the thread locale, so accented capitals (Ñ, Á,
  // Ü) fold correctly in search; std::towlower stays in the "C" locale.
  if (!value.empty()) {
    CharLowerBuffW(value.data(), static_cast<DWORD>(value.size()));
  }
  return value;
#else
  std::transform(value.begin(), value.end(), value.begin(),
                 [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
  return value;
#endif
}

std::size_t PinnedCount(const std::vector<TabState>& tabs) {
  return static_cast<std::size_t>(std::count_if(
      tabs.begin(), tabs.end(), [](const TabState& tab) { return tab.pinned; }));
}
}  // namespace

bool TabManager::Add(int id) {
  if (id <= 0 || Find(id)) return false;
  InsertSeed(TabSeed{}, id, false);
  active_id_ = id;
  return true;
}

bool TabManager::Remove(int id) {
  const int index = IndexOf(id);
  if (index < 0) return false;
  RecordClosed(tabs_[static_cast<std::size_t>(index)]);
  tabs_.erase(tabs_.begin() + index);
  selected_.erase(std::remove(selected_.begin(), selected_.end(), id), selected_.end());
  if (active_id_ == id) {
    active_id_ = IdAt(index);
    if (!active_id_ && !tabs_.empty()) active_id_ = tabs_.back().id;
  }
  return true;
}

bool TabManager::Select(int id) {
  if (!Find(id) || active_id_ == id) return false;
  active_id_ = id;
  return true;
}

bool TabManager::Cycle(bool backwards) {
  if (tabs_.size() < 2) return false;
  const int current = IndexOf(active_id_);
  if (current < 0) return false;
  const auto index = static_cast<std::size_t>(current);
  const auto step = backwards ? tabs_.size() - 1 : 1;
  return Select(IdAt((index + step) % tabs_.size()));
}

TabState* TabManager::Find(int id) {
  const int index = IndexOf(id);
  return index < 0 ? nullptr : &tabs_[index];
}

const TabState* TabManager::Find(int id) const {
  const int index = IndexOf(id);
  return index < 0 ? nullptr : &tabs_[static_cast<std::size_t>(index)];
}

int TabManager::IdAt(std::size_t index) const {
  return index < tabs_.size() ? tabs_[index].id : 0;
}

int TabManager::IndexOf(int id) const {
  for (std::size_t index = 0; index < tabs_.size(); ++index) {
    if (tabs_[index].id == id) return static_cast<int>(index);
  }
  return -1;
}

// Replace only the identifier, preserving order and metadata. No duplicate view.
bool TabManager::BindPending(int placeholder, int browser_id) {
  auto* tab = Find(placeholder);
  if (!tab || !tab->pending || browser_id <= 0 || Find(browser_id)) return false;
  tab->id = browser_id;
  tab->pending = false;
  tab->restoring = true;
  if (active_id_ == placeholder) active_id_ = browser_id;
  for (auto& selected : selected_) {
    if (selected == placeholder) selected = browser_id;
  }
  return true;
}

std::size_t TabManager::PendingCount() const {
  std::size_t count = 0;
  for (const auto& tab : tabs_) if (tab.pending) ++count;
  return count;
}

int TabManager::NextPendingRestore(const std::vector<int>& preferred, bool allow_neighbor) const {
  for (const auto& tab : tabs_)
    if (!tab.pending && (tab.loading || tab.restoring)) return 0;
  for (const int id : preferred) {
    const int index = IndexOf(id);
    if (index >= 0 && tabs_[index].pending && !tabs_[index].optimized) return id;
  }
  if (allow_neighbor)
    for (const auto& tab : tabs_)
      if (tab.pending && !tab.optimized) return tab.id;
  return 0;
}

void TabManager::InsertSeed(const TabSeed& seed, int id, bool pending) {
  TabState tab{};
  tab.id = id;
  tab.title = seed.title.empty() ? L"New tab" : seed.title;
  tab.address = seed.address;
  tab.pinned = seed.pinned;
  // A seed may outlive its group (a closed tab, a saved workspace): never let a
  // tab point at a group that is not in the registry.
  tab.group = seed.group != 0 && FindGroup(seed.group) ? seed.group : 0;
  tab.pending = pending;
  std::size_t position = tabs_.size();
  if (seed.pinned) {
    position = 0;
    while (position < tabs_.size() && tabs_[position].pinned) ++position;
  }
  tabs_.insert(tabs_.begin() + static_cast<std::ptrdiff_t>(position), std::move(tab));
}

void TabManager::RecordClosed(const TabState& tab) {
  closed_.push_back(TabSeed{tab.title, tab.address, tab.pinned, tab.group});
  if (closed_.size() > kClosedLimit) closed_.erase(closed_.begin());
}

void TabManager::RecordUndo(UndoEntry entry) {
  undo_.push_back(entry);
  if (undo_.size() > kUndoLimit) undo_.erase(undo_.begin());
}

bool TabManager::SetPinnedInternal(int id, bool pinned, bool record) {
  const int index = IndexOf(id);
  if (index < 0) return false;
  auto& current = tabs_[static_cast<std::size_t>(index)];
  if (current.pinned == pinned) return true;
  if (record) RecordUndo(UndoEntry{UndoKind::Pin, id, current.pinned ? 1 : 0, 0});
  TabState tab = std::move(current);
  tab.pinned = pinned;
  tabs_.erase(tabs_.begin() + index);
  const auto pinned_end = PinnedCount(tabs_);
  tabs_.insert(tabs_.begin() + static_cast<std::ptrdiff_t>(pinned_end), std::move(tab));
  return true;
}

bool TabManager::SetPinned(int id, bool pinned) {
  return SetPinnedInternal(id, pinned, true);
}

bool TabManager::Duplicate(int source, int new_id) {
  const int index = IndexOf(source);
  if (index < 0 || new_id <= 0 || Find(new_id)) return false;
  const TabState& original = tabs_[static_cast<std::size_t>(index)];
  if (original.pending) return false;
  TabState copy = original;
  copy.id = new_id;
  copy.pending = true;  // The shell creates the CEF browser and binds it.
  copy.optimized = false;
  copy.restoring = false;
  copy.loading = false;
  copy.can_go_back = false;
  copy.can_go_forward = false;
  copy.beforeunload_protected = false;
  copy.muted = false;
  copy.audible = false;
  copy.track_visit = false;
  copy.visit_written = false;
  copy.completed_url.clear();
  copy.visit_title.clear();
  copy.last_interaction = 0;
  tabs_.insert(tabs_.begin() + index + 1, std::move(copy));
  active_id_ = new_id;
  return true;
}

bool TabManager::ReopenClosed(int id) {
  if (closed_.empty() || id <= 0 || Find(id)) return false;
  TabSeed seed = std::move(closed_.back());
  closed_.pop_back();
  InsertSeed(seed, id, true);
  active_id_ = id;
  return true;
}

bool TabManager::ValidName(const std::wstring& name) {
  return !name.empty() && name.size() <= kMaxNameLength &&
         std::none_of(name.begin(), name.end(),
                      [](wchar_t unit) { return unit < 0x20 || unit == 0x7f; });
}

int TabManager::CreateGroup(std::wstring name, int color) {
  if (groups_.size() >= kGroupLimit) return 0;
  TabGroup group;
  group.id = next_group_id_++;
  if (!ValidName(name)) name = L"Group " + std::to_wstring(group.id);
  group.name = std::move(name);
  group.color = std::clamp(color, 0, kMaxGroupColor);
  groups_.push_back(std::move(group));
  return groups_.back().id;
}

bool TabManager::RenameGroup(int id, std::wstring name) {
  if (!ValidName(name)) return false;
  for (auto& group : groups_) {
    if (group.id != id) continue;
    group.name = std::move(name);
    return true;
  }
  return false;
}

bool TabManager::SetGroupColor(int id, int color) {
  for (auto& group : groups_) {
    if (group.id != id) continue;
    group.color = std::clamp(color, 0, kMaxGroupColor);
    return true;
  }
  return false;
}

bool TabManager::SetGroupCollapsed(int id, bool collapsed) {
  for (auto& group : groups_) {
    if (group.id != id) continue;
    group.collapsed = collapsed;
    return true;
  }
  return false;
}

std::vector<int> TabManager::VisibleTabs() const {
  std::vector<int> visible;
  visible.reserve(tabs_.size());
  for (const auto& tab : tabs_) {
    if (tab.group != 0 && tab.id != active_id_) {
      const auto* group = FindGroup(tab.group);
      // An assignment to a missing group is hidden nowhere: show it rather
      // than lose access to a tab whose registry entry was deleted.
      if (group && group->collapsed) continue;
    }
    visible.push_back(tab.id);
  }
  return visible;
}

bool TabManager::RemoveGroup(int id) {
  const auto found = std::find_if(groups_.begin(), groups_.end(),
      [id](const TabGroup& group) { return group.id == id; });
  if (found == groups_.end()) return false;
  for (auto& tab : tabs_) {
    if (tab.group == id) tab.group = 0;
  }
  for (auto& seed : closed_) {
    if (seed.group == id) seed.group = 0;
  }
  // Saved and closed workspaces must not resurrect a deleted group id.
  for (auto* spaces : {&workspaces_, &closed_workspaces_}) {
    for (auto& workspace : *spaces) {
      for (auto& seed : workspace.tabs) {
        if (seed.group == id) seed.group = 0;
      }
    }
  }
  groups_.erase(found);
  return true;
}

bool TabManager::RestoreGroups(const std::vector<TabGroup>& groups) {
  if (groups.size() > kGroupLimit) return false;
  std::vector<TabGroup> restored;
  restored.reserve(groups.size());
  for (const auto& group : groups) {
    if (group.id <= 0 || !ValidName(group.name)) return false;
    if (std::any_of(restored.begin(), restored.end(),
                    [&group](const TabGroup& saved) { return saved.id == group.id; })) {
      return false;
    }
    TabGroup copy = group;
    copy.color = std::clamp(copy.color, 0, kMaxGroupColor);
    restored.push_back(std::move(copy));
  }
  groups_ = std::move(restored);
  next_group_id_ = 1;
  for (const auto& group : groups_) {
    next_group_id_ = std::max(next_group_id_, group.id + 1);
  }
  for (auto& tab : tabs_) {
    if (tab.group != 0 && !FindGroup(tab.group)) tab.group = 0;
  }
  return true;
}

bool TabManager::RestoreWorkspaces(std::vector<Workspace> workspaces) {
  if (workspaces.size() > kWorkspaceLimit) return false;
  for (std::size_t index = 0; index < workspaces.size(); ++index) {
    auto& workspace = workspaces[index];
    if (!ValidName(workspace.name) || workspace.tabs.empty() ||
        workspace.tabs.size() > kWorkspaceTabLimit) {
      return false;
    }
    for (std::size_t other = 0; other < index; ++other) {
      if (workspaces[other].name == workspace.name) return false;
    }
    for (auto& tab : workspace.tabs) {
      if (tab.group != 0 && !FindGroup(tab.group)) tab.group = 0;
    }
  }
  workspaces_ = std::move(workspaces);
  closed_workspaces_.clear();
  return true;
}

const TabGroup* TabManager::FindGroup(int id) const {
  for (const auto& group : groups_) {
    if (group.id == id) return &group;
  }
  return nullptr;
}

bool TabManager::AssignGroup(int id, int group) {
  auto* tab = Find(id);
  if (!tab || group < 0) return false;
  if (tab->group == group) return true;
  RecordUndo(UndoEntry{UndoKind::Group, id, tab->group, 0});
  tab->group = group;
  return true;
}

bool TabManager::AssignGroupTo(const std::vector<int>& ids, int group) {
  if (group < 0) return false;
  bool changed = false;
  for (const int id : ids) {
    const auto* tab = Find(id);
    if (!tab || tab->group == group) continue;  // Unknown or already there.
    if (AssignGroup(id, group)) changed = true;
  }
  return changed;
}

int TabManager::GroupOf(int id) const {
  const auto* tab = Find(id);
  return tab ? tab->group : 0;
}

bool TabManager::MoveInternal(int id, std::size_t index, bool record) {
  const int from = IndexOf(id);
  if (from < 0) return false;
  const auto pinned = PinnedCount(tabs_);
  const bool in_pinned = tabs_[static_cast<std::size_t>(from)].pinned;
  const std::size_t begin = in_pinned ? 0 : pinned;
  const std::size_t end = in_pinned ? pinned : tabs_.size();
  if (end <= begin) return false;
  const std::size_t target = std::min(std::max(index, begin), end - 1);
  if (target == static_cast<std::size_t>(from)) return true;
  if (record) RecordUndo(UndoEntry{UndoKind::Move, id, 0, static_cast<std::size_t>(from)});
  TabState tab = std::move(tabs_[static_cast<std::size_t>(from)]);
  tabs_.erase(tabs_.begin() + from);
  tabs_.insert(tabs_.begin() + static_cast<std::ptrdiff_t>(target), std::move(tab));
  return true;
}

bool TabManager::Move(int id, std::size_t index) {
  return MoveInternal(id, index, true);
}

int TabManager::DropAnchor(int id, std::size_t position) const {
  const int from = IndexOf(id);
  if (from < 0) return 0;
  // Positions are given in the strip the user sees, which is the manager's own
  // tab order. The anchor is the tab that would take the dragged tab's place,
  // so a pinned tab is only ever dropped inside the pinned block and an
  // unpinned one never lands in front of it.
  const auto pinned = PinnedCount(tabs_);
  const bool in_pinned = tabs_[static_cast<std::size_t>(from)].pinned;
  const std::size_t begin = in_pinned ? 0 : pinned;
  const std::size_t end = in_pinned ? pinned : tabs_.size();
  if (end <= begin) return 0;
  const std::size_t target = std::min(position, end);
  if (target >= end) return 0;  // past the last member: move to the block end
  if (static_cast<std::size_t>(from) == target) return 0;
  return tabs_[target].id;
}

void TabManager::SortBlock(std::size_t begin, std::size_t end, bool by_title) {
  if (end <= begin || end > tabs_.size()) return;
  std::stable_sort(tabs_.begin() + static_cast<std::ptrdiff_t>(begin),
                   tabs_.begin() + static_cast<std::ptrdiff_t>(end),
                   [by_title](const TabState& left, const TabState& right) {
                     const auto a = Fold(by_title ? left.title : left.address);
                     const auto b = Fold(by_title ? right.title : right.address);
                     return a == b ? left.id < right.id : a < b;
                   });
}

void TabManager::SortByTitle() {
  const auto pinned = PinnedCount(tabs_);
  SortBlock(0, pinned, true);
  SortBlock(pinned, tabs_.size(), true);
}

void TabManager::SortByAddress() {
  const auto pinned = PinnedCount(tabs_);
  SortBlock(0, pinned, false);
  SortBlock(pinned, tabs_.size(), false);
}

void TabManager::SetSelection(std::vector<int> ids) {
  selected_.clear();
  for (const int id : ids) {
    if (!Find(id)) continue;
    if (std::find(selected_.begin(), selected_.end(), id) == selected_.end())
      selected_.push_back(id);
  }
}

void TabManager::ToggleSelection(int id) {
  if (!Find(id)) return;
  const auto found = std::find(selected_.begin(), selected_.end(), id);
  if (found == selected_.end()) selected_.push_back(id);
  else selected_.erase(found);
}

void TabManager::ClearSelection() {
  selected_.clear();
}

std::vector<int> TabManager::Duplicates() const {
  std::unordered_map<std::wstring, int> seen;
  std::vector<int> duplicates;
  for (const auto& tab : tabs_) {
    const auto address = NormalizedAddress(tab.address);
    if (address.empty()) continue;
    const auto inserted = seen.emplace(address, tab.id).second;
    if (!inserted) duplicates.push_back(tab.id);
  }
  return duplicates;
}

std::wstring TabManager::NormalizedAddress(const std::wstring& address) {
  auto value = Fold(address);
  const auto fragment = value.find(L'#');
  if (fragment != std::wstring::npos) value.erase(fragment);
  while (!value.empty() && value.back() == L'/') value.pop_back();
  return value;
}

std::vector<int> TabManager::Search(const std::wstring& query) const {
  const auto needle = Fold(query);
  std::vector<int> matches;
  for (const auto& tab : tabs_) {
    if (needle.empty() || Fold(tab.title).find(needle) != std::wstring::npos ||
        Fold(tab.address).find(needle) != std::wstring::npos) {
      matches.push_back(tab.id);
    }
  }
  return matches;
}

bool TabManager::SaveWorkspace(const std::wstring& name, WorkspaceKind kind) {
  if (!ValidName(name) || tabs_.empty() || tabs_.size() > kWorkspaceTabLimit) return false;
  auto found = std::find_if(workspaces_.begin(), workspaces_.end(),
      [&name](const Workspace& workspace) { return workspace.name == name; });
  if (found == workspaces_.end()) {
    if (workspaces_.size() >= kWorkspaceLimit) return false;
    workspaces_.push_back(Workspace{name, kind, {}});
    found = workspaces_.end() - 1;
  } else {
    found->kind = kind;
  }
  std::vector<TabSeed> seeds;
  seeds.reserve(tabs_.size());
  for (const auto& tab : tabs_) {
    seeds.push_back(TabSeed{tab.title, tab.address, tab.pinned, tab.group});
  }
  if (seeds.empty()) return false;
  found->tabs = std::move(seeds);
  return true;
}

bool TabManager::RenameWorkspace(const std::wstring& from, const std::wstring& to) {
  if (!ValidName(to) || from == to) return false;
  const auto source = std::find_if(workspaces_.begin(), workspaces_.end(),
      [&from](const Workspace& workspace) { return workspace.name == from; });
  if (source == workspaces_.end()) return false;
  const bool taken = std::any_of(workspaces_.begin(), workspaces_.end(),
      [&to](const Workspace& workspace) { return workspace.name == to; });
  if (taken) return false;
  source->name = to;
  return true;
}

bool TabManager::DeleteWorkspace(const std::wstring& name) {
  const auto found = std::find_if(workspaces_.begin(), workspaces_.end(),
      [&name](const Workspace& workspace) { return workspace.name == name; });
  if (found == workspaces_.end()) return false;
  closed_workspaces_.push_back(*found);
  if (closed_workspaces_.size() > kClosedWorkspaceLimit) closed_workspaces_.erase(
      closed_workspaces_.begin());
  workspaces_.erase(found);
  return true;
}

bool TabManager::RestoreClosedWorkspace() {
  if (closed_workspaces_.empty()) return false;
  Workspace workspace = std::move(closed_workspaces_.back());
  closed_workspaces_.pop_back();
  const bool taken = std::any_of(workspaces_.begin(), workspaces_.end(),
      [&workspace](const Workspace& existing) { return existing.name == workspace.name; });
  if (taken || workspaces_.size() >= kWorkspaceLimit) return false;
  workspaces_.push_back(std::move(workspace));
  return true;
}

bool TabManager::OpenWorkspace(const std::wstring& name, int first_id,
                               std::vector<int>* added) {
  const auto found = std::find_if(workspaces_.begin(), workspaces_.end(),
      [&name](const Workspace& workspace) { return workspace.name == name; });
  if (found == workspaces_.end() || found->tabs.empty() ||
      found->tabs.size() > kWorkspaceTabLimit || first_id <= 0) {
    return false;
  }
  // Identifiers are assigned as first_id + index; refuse to wrap into negatives.
  if (first_id > std::numeric_limits<int>::max() - static_cast<int>(found->tabs.size())) {
    return false;
  }
  for (std::size_t index = 0; index < found->tabs.size(); ++index) {
    const int id = first_id + static_cast<int>(index);
    if (id <= 0 || Find(id)) return false;
  }
  const auto seeds = found->tabs;  // OpenWorkspace may be called on a match.
  for (std::size_t index = 0; index < seeds.size(); ++index) {
    const int id = first_id + static_cast<int>(index);
    InsertSeed(seeds[index], id, true);
    if (added) added->push_back(id);
  }
  active_id_ = first_id;
  return true;
}

bool TabManager::Undo() {
  while (!undo_.empty()) {
    const auto entry = undo_.back();
    undo_.pop_back();
    if (!Find(entry.id)) continue;  // Closed tabs are handled by ReopenClosed.
    switch (entry.kind) {
      case UndoKind::Pin:
        return SetPinnedInternal(entry.id, entry.value != 0, false);
      case UndoKind::Group:
        Find(entry.id)->group = entry.value;
        return true;
      case UndoKind::Move:
        return MoveInternal(entry.id, entry.index, false);
    }
  }
  return false;
}

void TabManager::SetMuted(int id, bool muted) {
  if (auto* tab = Find(id)) tab->muted = muted;
}

void TabManager::SetAudible(int id, bool audible) {
  if (auto* tab = Find(id)) tab->audible = audible;
}

std::size_t TabManager::AudibleCount() const {
  return static_cast<std::size_t>(std::count_if(tabs_.begin(), tabs_.end(),
      [](const TabState& tab) { return tab.audible && !tab.muted; }));
}

// Called only after CEF confirms the independent browser has actually closed.
bool TabManager::Park(int id, int placeholder) {
  auto* tab = Find(id);
  if (!tab || tab->pending || placeholder <= 0 || Find(placeholder)) return false;
  tab->id = placeholder;
  tab->pending = true;
  tab->optimized = true;
  tab->restoring = false;
  tab->loading = false;
  tab->can_go_back = false;
  tab->can_go_forward = false;
  tab->track_visit = false;
  tab->visit_written = false;
  tab->completed_url.clear();
  if (active_id_ == id) active_id_ = placeholder;
  for (auto& selected : selected_) {
    if (selected == id) selected = placeholder;
  }
  return true;
}
