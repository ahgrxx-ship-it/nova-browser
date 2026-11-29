#include "tab_manager.h"

bool TabManager::Add(int id) {
  if (id <= 0 || Find(id)) return false;
  tabs_.push_back(TabState{id});
  active_id_ = id;
  return true;
}

bool TabManager::Remove(int id) {
  const int index = IndexOf(id);
  if (index < 0) return false;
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


// Called only after CEF confirms the independent browser has actually closed.
bool TabManager::Park(int id, int placeholder) {
  auto* tab=Find(id);
  if(!tab || tab->pending || placeholder<=0 || Find(placeholder))return false;
  tab->id=placeholder;tab->pending=true;tab->optimized=true;
  tab->restoring=false;tab->loading=false;
  tab->can_go_back=false;tab->can_go_forward=false;
  tab->track_visit=false;tab->visit_written=false;tab->completed_url.clear();
  if(active_id_==id)active_id_=placeholder;
  return true;
}
