#pragma once

#include <windows.h>

#include <cstdint>
#include <limits>
#include <string>

#include "include/cef_values.h"

struct StorageWorker;

class BrowserData {
 public:
  enum class Op : std::uint32_t {
    Check = 1, Toggle, Visit, Bookmarks, History, RemoveBookmark, RemoveVisit, ClearHistory,
    SaveSession, StartupSession, PreviousSession, SetRestore, PreviewImport, ApplyImport, CancelImport, Download, EditBookmark, Feather, ExportBookmarks, Suggest
  };
  static constexpr UINT kReplyMessage = WM_APP + 5;
  static constexpr std::int64_t kFirstPage = std::numeric_limits<std::int64_t>::max();

  ~BrowserData();
  BrowserData() = default;
  BrowserData(const BrowserData&) = delete;
  BrowserData& operator=(const BrowserData&) = delete;
  void Start(HWND window);
  void Stop();
  std::uint32_t Send(Op op, const std::string& url = {}, const std::string& title = {},
                     std::int64_t key = kFirstPage);
  CefRefPtr<CefDictionaryValue> Poll();

 private:
  StorageWorker* worker_ = nullptr;
  std::uint32_t serial_ = 0;
  HWND test_window_ = nullptr;
  UINT_PTR check_requests_ = 0;
};
