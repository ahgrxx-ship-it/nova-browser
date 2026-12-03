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
  int group = 0;  // 0 = ungrouped; identifier owned by TabManager::groups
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

struct TabGroup {
  int id = 0;
  std::wstring name;
  int color = 0;  // 0..8 palette slot; rendering belongs to the shell
  bool collapsed = false;
};

enum class WorkspaceKind { Study, Work, Gaming, Personal, Custom };

struct Workspace {
  std::wstring name;
  WorkspaceKind kind = WorkspaceKind::Custom;
  std::vector<TabSeed> tabs;
};

// GUI-thread state only. Browser instances and windows are owned by the CEF adapter.
class TabManager {
 public:
  static constexpr std::size_t kClosedLimit = 25;
  static constexpr std::size_t kWorkspaceLimit = 8;
  static constexpr std::size_t kWorkspaceTabLimit = 64;
  static constexpr std::size_t kClosedWorkspaceLimit = 5;
  static constexpr std::size_t kGroupLimit = 24;
  static constexpr std::size_t kUndoLimit = 20;
  static constexpr int kMaxGroupColor = 8;
  // Group and workspace names travel through the session snapshot, which
  // rejects anything longer; a longer name created here would silently drop
  // the whole registry on the next start.
  static constexpr std::size_t kMaxNameLength = 80;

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

  // Groups are metadata only: assigning never reorders tabs. Collapsed groups
  // are hidden by the shell; TabManager still owns their tabs.
  int CreateGroup(std::wstring name, int color);
  bool RenameGroup(int id, std::wstring name);
  bool SetGroupColor(int id, int color);
  bool SetGroupCollapsed(int id, bool collapsed);
  bool RemoveGroup(int id);  // Tabs become ungrouped; they are never closed.
  // Restores saved metadata after a restart without creating browsers. Rejects
  // malformed sets (bad ids, empty names, too many entries) and drops tab
  // assignments whose group is not in the saved registry.
  bool RestoreGroups(const std::vector<TabGroup>& groups);
  bool RestoreWorkspaces(std::vector<Workspace> workspaces);
  const TabGroup* FindGroup(int id) const;
  const std::vector<TabGroup>& Groups() const { return groups_; }
  // Identifiers the tab strip should render, in tab order: every tab whose
  // group is expanded, plus the active tab even when its group is collapsed, so
  // the page the user is looking at can always be found and closed.
  std::vector<int> VisibleTabs() const;
  bool AssignGroup(int id, int group);
  bool AssignGroupTo(const std::vector<int>& ids, int group);
  int GroupOf(int id) const;

  // Reorders inside the tab's own block (pinned or unpinned) and is reversible.
  bool Move(int id, std::size_t index);
  // Identifier of the tab a dragged tab would land on when the pointer is over
  // a strip position. The answer is expressed as an anchor so the shell never
  // has to reproduce the pinned block rules: move |id| before |anchor|, or to
  // the end when |anchor| is 0.
  int DropAnchor(int id, std::size_t position) const;
  void SortByTitle();
  void SortByAddress();

  // Multiple selection for batch actions. Only existing identifiers survive.
  void SetSelection(std::vector<int> ids);
  void ToggleSelection(int id);
  void ClearSelection();
  const std::vector<int>& Selected() const { return selected_; }

  // Identifiers of tabs that repeat an earlier address (later duplicates only).
  std::vector<int> Duplicates() const;

  // Case-insensitive match over title and address, in tab order.
  std::vector<int> Search(const std::wstring& query) const;

  // Replaces an existing workspace with the current tab set, or adds one while
  // there is space. Pending tabs are included; their retained metadata is used.
  bool SaveWorkspace(const std::wstring& name, WorkspaceKind kind = WorkspaceKind::Custom);
  bool RenameWorkspace(const std::wstring& from, const std::wstring& to);
  // Moves the workspace to a bounded closed list so it can be recovered.
  bool DeleteWorkspace(const std::wstring& name);
  bool RestoreClosedWorkspace();
  std::size_t ClosedWorkspaceCount() const { return closed_workspaces_.size(); }
  const std::vector<Workspace>& Workspaces() const { return workspaces_; }
  // Recreates a workspace as pending tabs and selects the first one. Returns
  // false for an unknown, empty or oversized workspace, or an identifier clash.
  bool OpenWorkspace(const std::wstring& name, int first_id, std::vector<int>* added);

  // Reverts the last reversible mutation (pin, group or order).
  bool Undo();
  std::size_t UndoCount() const { return undo_.size(); }

  void SetMuted(int id, bool muted);
  void SetAudible(int id, bool audible);
  std::size_t AudibleCount() const;

 private:
  enum class UndoKind { Pin, Group, Move };
  struct UndoEntry {
    UndoKind kind = UndoKind::Pin;
    int id = 0;
    int value = 0;
    std::size_t index = 0;
  };

  void RecordClosed(const TabState& tab);
  void InsertSeed(const TabSeed& seed, int id, bool pending);
  bool MoveInternal(int id, std::size_t index, bool record);
  bool SetPinnedInternal(int id, bool pinned, bool record);
  void RecordUndo(UndoEntry entry);
  void SortBlock(std::size_t begin, std::size_t end, bool by_title);
  static std::wstring NormalizedAddress(const std::wstring& address);
  static bool ValidName(const std::wstring& name);

  std::vector<TabState> tabs_;
  int active_id_ = 0;
  std::vector<TabSeed> closed_;  // oldest first, bounded by kClosedLimit
  std::vector<TabGroup> groups_;
  int next_group_id_ = 1;
  std::vector<Workspace> workspaces_;
  std::vector<Workspace> closed_workspaces_;
  std::vector<int> selected_;
  std::vector<UndoEntry> undo_;
};
