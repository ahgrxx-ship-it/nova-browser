#pragma once

#include <windows.h>

#include <functional>
#include <string>
#include <vector>

// Native find bar for the Alloy runtime, where Chromium's own find bubble is
// not available. It owns no page state: it forwards the query to
// CefBrowserHost::Find through the existing Atlas FindInPage API.
class FindBar {
 public:
  using Search = std::function<void(const std::wstring& text, bool forward,
                                    bool match_case, bool next)>;

  FindBar() = default;
  ~FindBar();
  FindBar(const FindBar&) = delete;
  FindBar& operator=(const FindBar&) = delete;

  void Show(HWND owner, Search search);
  void Hide();
  bool Visible() const;
  // Repeats the last query; F3/Shift+F3 keep working while the bar is closed.
  bool FindNext(bool forward);
  // Fed by CefFindHandler::OnFindResult through the CEF adapter.
  void SetResult(int active, int count);

 private:
  static LRESULT CALLBACK Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
  static LRESULT CALLBACK EditProc(HWND window, UINT message, WPARAM wparam,
                                   LPARAM lparam, UINT_PTR, DWORD_PTR data);
  bool CreateControls();
  void Position();
  void Submit(bool forward);
  int Px(int value) const;

  HWND window_ = nullptr;
  HWND owner_ = nullptr;
  HWND edit_ = nullptr;
  HWND status_ = nullptr;
  HWND previous_ = nullptr;
  HWND next_ = nullptr;
  HWND close_ = nullptr;
  HWND previous_focus_ = nullptr;
  HFONT font_ = nullptr;
  UINT dpi_ = 96;
  std::wstring last_;
  Search search_;
};

struct TabSearchRow {
  int id = 0;
  int index = 0;
  std::wstring title;
  std::wstring url;
};

// Typed tab picker (Ctrl+Shift+A). Matching is delegated to TabManager::Search
// through the load callback so the shell keeps the only tab model.
class TabSearch {
 public:
  using Load = std::function<std::vector<TabSearchRow>(const std::wstring& query)>;
  using Choose = std::function<void(int id)>;

  TabSearch() = default;
  ~TabSearch();
  TabSearch(const TabSearch&) = delete;
  TabSearch& operator=(const TabSearch&) = delete;

  void Show(HWND owner, Load load, Choose choose);
  void Hide();
  bool Visible() const;
  // Re-runs the load callback with the current query. Used when an asynchronous
  // source (history, favorites) answers while the picker is open.
  void Reload();

 private:
  static LRESULT CALLBACK Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
  static LRESULT CALLBACK EditProc(HWND window, UINT message, WPARAM wparam,
                                   LPARAM lparam, UINT_PTR, DWORD_PTR data);
  bool CreateControls();
  void Position();
  void Refresh();
  void ChooseSelected();
  void MoveSelection(int direction);
  int Px(int value) const;

  HWND window_ = nullptr;
  HWND owner_ = nullptr;
  HWND edit_ = nullptr;
  HWND list_ = nullptr;
  HWND previous_focus_ = nullptr;
  HFONT font_ = nullptr;
  UINT dpi_ = 96;
  std::vector<TabSearchRow> rows_;
  Load load_;
  Choose choose_;
};
