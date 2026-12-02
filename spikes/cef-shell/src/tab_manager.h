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
  int group = 0;  // 0 = ungrouped; stable identifier assigned by the shell
  bool muted = false;
  bool audible = false;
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

// Metadata retained for reopening, duplicating or restoring a tab without a
// live CEF browser. The shell owns browser creation; the manager never does.
struct TabSeed {
  std::wstring title;
  std::wstring address;
  bool pinned = false;
  int group = 0;
};

struct Workspace {
  std::wstring name;
  std::vector<TabSeed> tabs;
};

// GUI-thread state only. Browser instances and windows are owned by the CEF adapter.
class TabManager {
 public:
  static constexpr std::size_t kClosedLimit = 25;
  static constexpr std::size_t kWorkspaceLimit = 8;
  static constexpr std::size_t kWorkspaceTabLimit = 64;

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
  const TabState* Find(int id) const;
  const std::vector<TabState>& Tabs() const { return tabs_; }
  int ActiveId() const { return active_id_; }
  int IdAt(std::size_t index) const;
  int IndexOf(int id) const;

  // Pinned tabs stay contiguous at the front. Unpinning returns the tab to the
  // first unpinned position. Idempotent for the requested state.
  bool SetPinned(int id, bool pinned);
  // Copies metadata into a new pending tab right after the source and selects
  // it. The shell materializes the browser through BindPending.
  bool Duplicate(int source, int new_id);
  std::size_t ClosedCount() const { return closed_.size(); }
  // Restores the most recently closed tab as a pending tab and selects it.
  bool ReopenClosed(int id);
  // 0 removes the tab from its group. Groups never reorder tabs.
  bool AssignGroup(int id, int group);
  int GroupOf(int id) const;
  // Case-insensitive match over title and address, in tab order.
  std::vector<int> Search(const std::wstring& query) const;
  // Replaces an existing workspace with the current tab set, or adds one while
  // there is space. Pending tabs are included; their retained metadata is used.
  bool SaveWorkspace(const std::wstring& name);
  const std::vector<Workspace>& Workspaces() const { return workspaces_; }
  // Recreates a workspace as pending tabs and selects the first one. Returns
  // false for an unknown, empty or oversized workspace, or an identifier clash.
  bool OpenWorkspace(const std::wstring& name, int first_id, std::vector<int>* added);

  void SetMuted(int id, bool muted);
  void SetAudible(int id, bool audible);
  std::size_t AudibleCount() const;

 private:
  void RecordClosed(const TabState& tab);
  void InsertSeed(const TabSeed& seed, int id, bool pending);

  std::vector<TabState> tabs_;
  int active_id_ = 0;
  std::vector<TabSeed> closed_;  // oldest first, bounded by kClosedLimit
  std::vector<Workspace> workspaces_;
};
