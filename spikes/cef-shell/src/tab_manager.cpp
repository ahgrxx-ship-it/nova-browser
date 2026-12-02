#include "tab_manager.h"

#include <algorithm>
#include <cwctype>

namespace {
std::wstring Fold(std::wstring value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
  return value;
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
  const auto index = static_cast<std::size_t>(IndexOf(active_id_));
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
  tab.group = seed.group;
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

bool TabManager::SetPinned(int id, bool pinned) {
  const int index = IndexOf(id);
  if (index < 0) return false;
  TabState tab = std::move(tabs_[static_cast<std::size_t>(index)]);
  if (tab.pinned == pinned) {
    tabs_[static_cast<std::size_t>(index)] = std::move(tab);
    return true;
  }
  tab.pinned = pinned;
  tabs_.erase(tabs_.begin() + index);
  const auto pinned_end = std::count_if(tabs_.begin(), tabs_.end(),
      [](const TabState& candidate) { return candidate.pinned; });
  tabs_.insert(tabs_.begin() + pinned_end, std::move(tab));
  return true;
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

bool TabManager::AssignGroup(int id, int group) {
  auto* tab = Find(id);
  if (!tab || group < 0) return false;
  if (tab->group == group) return true;
  tab->group = group;
  return true;
}

int TabManager::GroupOf(int id) const {
  const auto* tab = Find(id);
  return tab ? tab->group : 0;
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

bool TabManager::SaveWorkspace(const std::wstring& name) {
  if (name.empty() || tabs_.empty() || tabs_.size() > kWorkspaceTabLimit) return false;
  auto found = std::find_if(workspaces_.begin(), workspaces_.end(),
      [&name](const Workspace& workspace) { return workspace.name == name; });
  if (found == workspaces_.end()) {
    if (workspaces_.size() >= kWorkspaceLimit) return false;
    workspaces_.push_back(Workspace{name, {}});
    found = workspaces_.end() - 1;
  }
  std::vector<TabSeed> seeds;
  seeds.reserve(tabs_.size());
  for (const auto& tab : tabs_) {
    if (tab.address.empty()) continue;  // NORT Home reopens from its address.
    seeds.push_back(TabSeed{tab.title, tab.address, tab.pinned, tab.group});
  }
  if (seeds.empty()) return false;
  found->tabs = std::move(seeds);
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
  return true;
}
