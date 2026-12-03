#pragma once
#include "browser_data.h"
#include "slate_dialog.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

// Real consumer of the Rust privacy, recovery and maintenance backends. Every
// control maps to one FFI operation; nothing is simulated locally.
class PrivacyPanel {
 public:
  explicit PrivacyPanel(BrowserData& data) : data_(data) {}
  void Show(HWND owner, std::wstring host, std::function<void()> changed = {});
  bool Reply(std::uint32_t serial, CefRefPtr<CefDictionaryValue> reply);
 private:
  static INT_PTR CALLBACK Dialog(HWND, UINT, WPARAM, LPARAM);
  void Refresh();
  void SelectSite();
  void Apply(int kind);
  void Act(int id);
  void Update();
  void Populate(CefRefPtr<CefListValue> rows);
  void ShowPermissions(CefRefPtr<CefDictionaryValue> permissions);
  void SetPermission(int id, const wchar_t* english, const wchar_t* spanish, int value);
  BrowserData& data_;
  HWND window_ = nullptr;
  std::optional<slate::Theme> theme_;
  struct Site {
    std::wstring host;
    int visits = 0, bookmarks = 0, downloads = 0;
  };
  std::vector<Site> sites_;
  std::wstring host_;
  std::uint32_t request_ = 0, mutation_ = 0, stats_ = 0;
  int camera_ = 0, microphone_ = 0, location_ = 0, notifications_ = 0;
  bool have_site_ = false;
  bool failed_ = false;  // last inventory or act failed: show the way out
  std::function<void()> changed_;
};
