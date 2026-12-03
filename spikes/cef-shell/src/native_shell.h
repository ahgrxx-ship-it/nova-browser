#pragma once

#include <windows.h>

#include <cstddef>
#include <map>
#include <string>
#include <vector>

class BrowserCommands {
 public:
  virtual ~BrowserCommands() = default;
  virtual void NewTab() = 0;
  virtual void CloseActiveTab() = 0;
  // Tab identifiers, never strip positions: a collapsed group hides rows, so
  // an index would address a different tab than the one the user clicked.
  virtual void CloseTab(int tab) = 0;
  virtual void SelectTab(int tab) = 0;
  virtual void CycleTab(bool backwards) = 0;
  virtual void ReopenClosedTab() = 0;
  virtual void SearchTabs() = 0;
  virtual void CommandCenter() = 0;
  virtual void ShowTabMenu(int tab, POINT screen) = 0;
  virtual void FinishTabClose(int browser_id) = 0;
  virtual void FinishShellDestroy() = 0;
  virtual void ContinueWindowClose() = 0;
  virtual void Navigate(const std::wstring& address) = 0;
  virtual void OpenHome() = 0;
  virtual void SuggestAddress(const std::wstring& query) = 0;
  virtual void Back() = 0;
  virtual void Forward() = 0;
  virtual void Reload() = 0;
  virtual void FocusContent() = 0;
  virtual void Resize(const RECT& bounds) = 0;
  virtual void CloseWindow() = 0;
  virtual void ToggleFavorite() = 0;
  virtual void OpenLibrary() = 0;
  virtual void OpenFavorites() = 0;
  virtual void OpenHistory() = 0;
  virtual void OpenDownloads() = 0;
  virtual void OpenSettings() = 0;
  virtual void StorageReply() = 0;
  virtual void RestoreIdle() = 0;
  virtual void ZoomIn() = 0;
  virtual void ZoomOut() = 0;
  virtual void ZoomReset() = 0;
  virtual void AboutNort() = 0;
  // M0071 GENESIS: batch tab actions. The tab model decides which tabs they
  // touch; the shell only forwards the identifier the user right-clicked.
  virtual void CloseOtherTabs(int tab) = 0;
  virtual void CloseTabsToRight(int tab) = 0;
  virtual void MoveTab(int tab, int position) = 0;
  // Moves the active tab of this window into a new top-level window of the
  // same process and profile. The command authority (CefHost) owns the
  // window registry, so the shell never creates a second browser model.
  virtual void DetachActiveTab() = 0;
  virtual void NewWindow() = 0;
  virtual bool OwnsContentFocus() const = 0;
  // Asks the process for another top-level window; false when it can not be
  // created. The shell never builds a second window itself.
  virtual bool AskForWindow() = 0;
};

class NativeShell {
 public:
  explicit NativeShell(BrowserCommands& browser) : browser_(browser) {}
  bool Create(HINSTANCE instance);
  HWND Window() const { return window_; }
  RECT ContentBounds() const;
  // The window that hosts a tab's CEF container. Transferring a tab between
  // windows only reparents this child; nothing in CEF is recreated.
  HWND ContentHost() const { return window_; }
  // The tab strip, which accepts links dragged out of a page.
  HWND TabStrip() const { return tabs_; }
  void SetWindowTitle(const std::wstring& text);
  enum class Transport { Unknown, Http, Https };
  void SetTransport(Transport state);
  void SetDownloadActivity(bool active);
  void EnableSettings() { EnableWindow(settings_, TRUE); }
  bool SettingsEnabled() const { return IsWindowEnabled(settings_) != FALSE; }
  // group_colors aligns with ids: -1 for an ungrouped tab, otherwise the
  // group's palette slot (0..kMaxGroupColor).
  void SetTabs(const std::vector<std::wstring>& titles, const std::vector<int>& ids,
               const std::vector<int>& group_colors = {},
               const std::vector<bool>& pinned = {});
  // Takes ownership of an HICON created for this tab. Null clears it.
  void SetTabIcon(int id, HICON icon);
  void SetTabTitle(int index, const std::wstring& title);
  // Updates the row of a tab by identifier. A tab hidden by a collapsed group
  // has no row; its title is rebuilt when the group is expanded.
  void SetTabTitleFor(int id, const std::wstring& title);
  void SetSelectedTab(int index);
  void SetAddress(const std::wstring& address, bool force = false);
  void FocusAddress();
  struct Suggestion { std::wstring title, url; };
  void SetSuggestions(const std::wstring& query, std::vector<Suggestion> rows);
  bool AddressEditing() const { return address_edited_; }
  // Test-only, numeric diagnostics. Never consumed by navigation or security policy.
  void NavigationDiagnostic(unsigned stage, bool home_ready, bool frame_valid);
  void SetHistory(bool can_go_back, bool can_go_forward);
  void SetLoading(bool loading);
  void SetTabLoading(int id, bool loading);
  void SetFavorite(bool enabled, bool saved);
  POINT LibraryAnchor() const;
  void SetStatus(const std::wstring& status);
  void PostTabClose(int browser_id);
  void PostWindowCloseContinuation();
  void PostAddressFocus();
  void PostRestoreWarm();
  void PostDestroyShell();
  bool PostShortcut(int key, bool control, bool shift, bool alt, bool repeat);
  void Destroy();

  // F11: borderless monitor-sized window, restoring the previous frame on exit.
  void ToggleFullscreen();

 private:
  static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam,
                                     LPARAM lparam);
  static LRESULT CALLBACK AddressProc(HWND window, UINT message, WPARAM wparam,
                                      LPARAM lparam);
  static LRESULT CALLBACK MessageHook(int code, WPARAM wparam, LPARAM lparam);
  LRESULT HandleMessage(UINT message, WPARAM wparam, LPARAM lparam);
  static LRESULT CALLBACK SurfaceProc(HWND window, UINT message, WPARAM wparam,
      LPARAM lparam, UINT_PTR id, DWORD_PTR data);
  bool CreateControls();
  int Px(int value) const;
  void UpdateTheme();
  void UpdateFont();
  void DrawTabs(HWND window);
  // Where tab N sits on the strip, in the strip's own coordinates. One answer
  // for paint, hit testing and the drop rail, so they cannot disagree.
  RECT TabSlotRect(HWND window, int index) const;
  void DrawButton(const DRAWITEMSTRUCT& item);
  void SubmitAddress();
  void HideSuggestions();
  void ScheduleSuggestions();
  bool AcceptSuggestion();
  void Layout(bool force = false);
  void LayoutAddressEdit(const RECT& field);
  RECT AddressBounds() const;
  void ShowTabList();
  bool AdvanceToolbarFocus(HWND current, bool backwards);
  void PaintTransport(HDC dc, const RECT& field);
  // M0088 MONOCHROME motion. The strip is a still image no longer: a clock runs
  // only while something moves, and it never gates a command.
  void TickMotion();
  float ReorderProgress(ULONGLONG now) const;
  int RowShiftFor(int id, ULONGLONG now) const;
  float LiftProgress(ULONGLONG now) const;

  BrowserCommands& browser_;
  HWND window_ = nullptr;
  HWND veil_ = nullptr;
  HWND tabs_ = nullptr;
  HWND new_tab_ = nullptr;
  HWND back_ = nullptr;
  HWND forward_ = nullptr;
  HWND reload_ = nullptr;
  HWND address_ = nullptr;
  HWND go_ = nullptr;
  HWND favorite_ = nullptr;
  HWND library_ = nullptr;
  HWND downloads_ = nullptr;
  HWND settings_ = nullptr;
  HWND overflow_ = nullptr;
  HWND tips_ = nullptr;
  HWND suggestions_ = nullptr;
  std::vector<Suggestion> suggestion_rows_;
  bool suggestions_allowed_ = false, setting_address_ = false;
  std::map<int, HICON> site_icons_;
  std::map<int, bool> loading_tabs_;
  std::map<int, int> group_colors_;
  // What the strip currently shows, so a refresh that only renames a tab does
  // not rebuild the control and relayout the window.
  std::vector<int> strip_ids_;
  std::vector<std::wstring> strip_titles_;
  std::vector<int> strip_colors_;
  // Everything Layout reacts to; an identical signature means the window row is
  // already in place and running the geometry again would only move it.
  RECT layout_bounds_{};
  int layout_count_ = -1;
  UINT layout_dpi_ = 0;
  int layout_transport_ = -1;
  // The slot width the last layout chose. Motion uses it so a sliding row lands
  // exactly on the slot it is travelling to.
  int layout_slot_width_ = 0;
  bool layout_valid_ = false;
  std::wstring status_title_;
  bool can_go_back_ = false, can_go_forward_ = false;
  bool address_edited_ = false;
  std::wstring committed_address_;
  Transport transport_ = Transport::Unknown;
  bool downloads_active_ = false;
  UINT dpi_ = 96;
  bool high_contrast_ = false;
  bool loading_ = false;
  bool favorite_saved_ = false;
  int pressed_close_ = -1;
  int drag_tab_ = -1;
  bool dragging_ = false;
  int drop_index_ = -1;
  // Which strip rows are pinned, aligned with the strip's own order.
  std::vector<bool> strip_pinned_;
  // M0088 MONOCHROME motion. The strip is a still image no longer: a clock runs
  // only while something moves, and it never gates a command.
  std::vector<int> motion_previous_ids_;
  ULONGLONG motion_reorder_start_ = 0;
  int motion_reorder_duration_ = 0;
  bool motion_timer_ = false;
  // The row the plate is travelling from, and where it is going: the lift is
  // drawn on the way, so switching tabs reads as the plate moving.
  int lift_from_ = -1;
  int lift_to_ = -1;
  ULONGLONG lift_start_ = 0;
  int lift_duration_ = 0;
  // Rows that appeared since the last refresh, and how far their entrance is.
  std::map<int, ULONGLONG> appear_start_;
  std::map<int, ULONGLONG> settle_start_;
  std::vector<int> settling_ids_;
  int drop_index_prev_ = -1;
  ULONGLONG rail_start_ = 0;
  POINT drag_origin_{};
  int TabIdAt(int index) const;
  int hover_tab_ = -1;
  bool hover_close_ = false;
  HFONT font_ = nullptr;
  HBRUSH field_brush_ = nullptr;
  HHOOK key_hook_ = nullptr;
  WNDPROC original_address_proc_ = nullptr;

  bool fullscreen_ = false;
  LONG_PTR window_style_ = 0;
  RECT window_rect_{};
};
