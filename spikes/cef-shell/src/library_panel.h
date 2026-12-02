#pragma once
#include "browser_data.h"
#include "slate_dialog.h"
#include <functional>
#include <optional>
#include <vector>

class LibraryPanel {
 public:
  explicit LibraryPanel(BrowserData& data) : data_(data) {}
  void Show(HWND owner, bool history, std::function<void(std::wstring)> open,
            std::function<void()> changed);
  bool Reply(std::uint32_t serial, CefRefPtr<CefDictionaryValue> reply);
 private:
  static INT_PTR CALLBACK Dialog(HWND, UINT, WPARAM, LPARAM);
  static LRESULT CALLBACK Keyboard(int, WPARAM, LPARAM);
  void Query();
  void UpdateButtons();
  void SelectAction(int id);
  void Populate(CefRefPtr<CefListValue> rows);
  BrowserData& data_;
  HWND window_ = nullptr;
  HHOOK hook_ = nullptr;
  std::optional<slate::Theme> theme_;
  bool history_ = false;
  bool more_ = false;
  bool exporting_ = false;
  std::uint32_t request_ = 0, mutation_ = 0;
  std::wstring search_;
  struct Entry { std::int64_t id; std::wstring url, title, detail, day, folder; };
  std::vector<Entry> entries_;
  std::vector<std::int64_t> cursors_;
  std::function<void(std::wstring)> open_;
  std::function<void()> changed_;
};
