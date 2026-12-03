#pragma once
#include "browser_data.h"
#include "slate_dialog.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

// History and favorites share one surface. The panel presents what the storage
// worker returns: grouped display rows, a selection model and honest empty
// states. It never invents an entry or edits local data by itself.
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
  void Rebuild();
  void RemoveNext();
  void SetStatus(const std::wstring& text, bool error = false);
  void ClearSearch();
  bool Selected(std::vector<std::int64_t>& ids) const;
  BrowserData& data_;
  HWND window_ = nullptr;
  HHOOK hook_ = nullptr;
  std::optional<slate::Theme> theme_;
  bool history_ = false;
  bool more_ = false;
  bool exporting_ = false;
  bool loading_ = false;
  bool error_ = false;
  std::wstring status_;
  std::uint32_t request_ = 0, mutation_ = 0;
  std::wstring search_;
  struct Entry {
    std::int64_t id;
    std::wstring url, title, detail, day, folder, host;
  };
  std::vector<Entry> entries_;
  // Display rows interleave group headers with entries. A list box item index
  // only means something through this table, never as an entry index.
  struct Display {
    bool group = false;
    std::size_t entry = 0;
    std::wstring label;
  };
  std::vector<Display> display_;
  std::vector<std::int64_t> cursors_;
  std::vector<std::int64_t> remove_queue_;
  std::function<void(std::wstring)> open_;
  std::function<void()> changed_;
};
