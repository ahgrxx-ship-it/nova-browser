#pragma once

#include <windows.h>

#include <cstdint>
#include <limits>
#include <string>

#include "include/cef_values.h"

struct StorageWorker;

class BrowserData {
 public:
  // Values are the C ABI contract with policy/src/storage_ffi.rs. Keep the two
  // tables identical; tests/ffi_operations_test.py compares them.
  enum class Op : std::uint32_t {
    Check = 1, Toggle, Visit, Bookmarks, History, RemoveBookmark, RemoveVisit, ClearHistory,
    SaveSession, StartupSession, PreviousSession, SetRestore, PreviewImport, ApplyImport, CancelImport, Download, EditBookmark, Feather, ExportBookmarks, Suggest,
    PrivacyGet = 21, PrivacySet = 22, PrivacyInventory = 23, PrivacyClear = 24, Backup = 25,
    MaintenanceStats = 26, MaintenancePrune = 27, MaintenanceCompact = 28,
    ZoomGet = 29, ZoomSet = 30, PrivacyList = 31, MaintenanceAuto = 32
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
