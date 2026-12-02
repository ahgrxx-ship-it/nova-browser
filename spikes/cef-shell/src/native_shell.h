#pragma once
#include "page_commands.h"

#include <windows.h>

#include <cstddef>
#include <map>
#include <string>
#include <vector>

class BrowserCommands {
 public:
  // Shared native contract for Eclipse/Horizon. Invoke on the CEF UI thread.
  // false means unavailable; callers must disable or report the action.
  virtual bool ExecutePageCommand(nort::atlas::PageCommand command) = 0;
  virtual bool SearchPage(const std::wstring& text, bool forward,
                          bool match_case, bool next) = 0;
  virtual void StopPageSearch() = 0;
  virtual std::optional<int> PageZoomPercent() const = 0;
  virtual ~BrowserCommands() = default;
  virtual void NewTab() = 0;
  virtual void CloseActiveTab() = 0;
  virtual void CloseTab(std::size_t index) = 0;
  virtual void SelectTab(std::size_t index) = 0;
  virtual void CycleTab(bool backwards) = 0;
  virtual void ReopenClosedTab() = 0;
  virtual void SearchTabs() = 0;
  virtual void FinishTabClose(int browser_id) = 0;
  virtual void ContinueWindowClose() = 0;
  virtual void Navigate(const std::wstring& address) = 0;
  virtual void SuggestAddress(const std::wstring& query) = 0;
  virtual void Back() = 0;
  virtual void Forward() = 0;
  virtual void Reload() = 0;
  virtual void FocusContent() = 0;
  virtual void Resize(const RECT& bounds) = 0;
  virtual void CloseWindow() = 0;
  virtual void ToggleFavorite() = 0;
  virtual void OpenLibrary() = 0;
  virtual void OpenDownloads() = 0;
  virtual void OpenSettings() = 0;
  virtual void StorageReply() = 0;
  virtual void RestoreIdle() = 0;
};

class NativeShell {
 public:
  explicit NativeShell(BrowserCommands& browser) : browser_(browser) {}
  bool Create(HINSTANCE instance);
  HWND Window() const { return window_; }
  RECT ContentBounds() const;
  enum class Transport { Unknown, Http, Https };
  void SetTransport(Transport state);
  void SetDownloadActivity(bool active);
  void EnableSettings() { EnableWindow(settings_, TRUE); }
  bool SettingsEnabled() const { return IsWindowEnabled(settings_) != FALSE; }
  void SetTabs(const std::vector<std::wstring>& titles, const std::vector<int>& ids);
  // Takes ownership of an HICON created for this tab. Null clears it.
  void SetTabIcon(int id, HICON icon);
  void SetTabTitle(int index, const std::wstring& title);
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
  bool PostShortcut(int key, bool control, bool shift, bool alt, bool repeat);
  void Destroy();

  // Sidebar
  void ToggleSidebar();
  void SetSidebarVisible(bool visible);
  bool SidebarVisible() const { return sidebar_visible_; }
  void SetSidebarPosition(bool right);

 private:
  static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam,
                                     LPARAM lparam);
  static LRESULT CALLBACK AddressProc(HWND window, UINT message, WPARAM wparam,
                                      LPARAM lparam);
  static LRESULT CALLBACK SidebarProc(HWND window, UINT message, WPARAM wparam,
                                      LPARAM lparam, UINT_PTR, DWORD_PTR);
  static LRESULT CALLBACK MessageHook(int code, WPARAM wparam, LPARAM lparam);
  LRESULT HandleMessage(UINT message, WPARAM wparam, LPARAM lparam);
  static LRESULT CALLBACK SurfaceProc(HWND window, UINT message, WPARAM wparam,
      LPARAM lparam, UINT_PTR id, DWORD_PTR data);
  bool CreateControls();
  bool CreateSidebar();
  int Px(int value) const;
  void UpdateTheme();
  void UpdateFont();
  void DrawTabs(HWND window);
  void DrawSidebar(HDC dc);
  void DrawButton(const DRAWITEMSTRUCT& item);
  void SubmitAddress();
  void HideSuggestions();
  void ScheduleSuggestions();
  bool AcceptSuggestion();
  void Layout();
  void LayoutSidebar();
  void LayoutAddressEdit(const RECT& field);
  RECT AddressBounds() const;
  void ShowTabList();
  bool AdvanceToolbarFocus(HWND current, bool backwards);
  void PaintTransport(HDC dc, const RECT& field);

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
  bool address_edited_ = false;
  std::wstring committed_address_;
  Transport transport_ = Transport::Unknown;
  bool downloads_active_ = false;
  UINT dpi_ = 96;
  bool high_contrast_ = false;
  bool system_backdrop_ = false;
  bool loading_ = false;
  bool favorite_saved_ = false;
  int pressed_close_ = -1;
  int hover_tab_ = -1;
  bool hover_close_ = false;
  HFONT font_ = nullptr;
  HBRUSH field_brush_ = nullptr;
  HHOOK key_hook_ = nullptr;
  WNDPROC original_address_proc_ = nullptr;

  // Sidebar
  HWND sidebar_ = nullptr;
  std::vector<HWND> sidebar_buttons_;
  bool sidebar_visible_ = true;
  bool sidebar_right_ = false;
  enum class SidebarItem { Home, Favorites, History, Downloads, Extensions, Performance, Sync, Profile, Settings };
  static constexpr int kSidebarWidth = 52;
};
