#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct TabState {
  int id;
  std::wstring title = L"New tab";
  std::wstring address;
  bool pending = false;
  bool optimized = false;
  bool beforeunload_protected = false;
  bool pinned = false;
  std::uint64_t last_interaction = 0;
  bool restoring = false;
  bool loading = false;
  bool can_go_back = false;
  bool can_go_forward = false;
  bool track_visit = false;
  bool visit_written = false;
  std::string completed_url;
  std::string visit_title;
};

// GUI-thread state only. Browser instances and windows are owned by the CEF adapter.
class TabManager {
 public:
  bool Add(int id);
  bool Remove(int id);
  bool BindPending(int placeholder, int browser_id);
  bool Park(int browser_id, int placeholder);
  std::size_t PendingCount() const;
  // One background restore at a time; demand activation is not restricted here.
  int NextPendingRestore(const std::vector<int>& preferred, bool allow_neighbor) const;
  bool Select(int id);
  bool Cycle(bool backwards);
  TabState* Find(int id);
  const std::vector<TabState>& Tabs() const { return tabs_; }
  int ActiveId() const { return active_id_; }
  int IdAt(std::size_t index) const;
  int IndexOf(int id) const;

 private:
  std::vector<TabState> tabs_;
  int active_id_ = 0;
};
