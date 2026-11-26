#pragma once

#include <cstddef>
#include <string>
#include <vector>

struct TabState {
  int id;
  std::wstring title = L"New tab";
  std::wstring address;
  bool pending = false;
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
  std::size_t PendingCount() const;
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
