#pragma once
#include "browser_data.h"
#include "native_shell.h"
#include "slate_dialog.h"
#include "include/cef_download_handler.h"
#include <map>
#include <vector>

class DownloadManager {
 public:
  DownloadManager(NativeShell& shell, BrowserData& data) : shell_(shell), data_(data) {}
  ~DownloadManager();
  void Show();
  bool Offer(int browser_id, CefRefPtr<CefDownloadItem> item, const CefString& suggested,
             CefRefPtr<CefBeforeDownloadCallback> accept);
  void Update(CefRefPtr<CefDownloadItem> item, CefRefPtr<CefDownloadItemCallback> control);
  void CloseBrowser(int id);
  bool HasTransfers(int id = -1) const {
    for (const auto& entry : live_) {
      if ((id == -1 || entry.second.browser_id == id) && entry.second.phase != Phase::Finishing) return true;
    }
    return false;
  }
  void Reply(CefRefPtr<CefDictionaryValue> reply);

 private:
  enum class Phase { Offered, Preparing, Receiving, Finishing };
  struct Transfer {
    int browser_id;
    std::wstring name, origin, stage;
    std::string record;
    Phase phase = Phase::Offered;
    std::int64_t received = 0, total = -1, speed = 0;
    CefRefPtr<CefBeforeDownloadCallback> accept;
    CefRefPtr<CefDownloadItemCallback> control;
    bool canceled = false;
  };
  struct Row {
    std::int64_t key;
    std::wstring name, detail, path;
  };
  static INT_PTR CALLBACK DialogProc(HWND, UINT, WPARAM, LPARAM);
  void Refresh();
  void Buttons();
  void Action(int command);
  void Finish(std::int64_t key, const char* state);
  void Query();
  std::uint32_t Send(const char* command, std::int64_t key, const char* field = nullptr,
                     const CefString& value = {});
  NativeShell& shell_;
  BrowserData& data_;
  HWND panel_ = nullptr;
  slate::Theme theme_;
  std::map<std::int64_t,Transfer> live_;
  std::vector<Row> rows_;
  CefRefPtr<CefListValue> history_;
  std::vector<std::string> cursors_;
  std::wstring folder_, error_;
  std::uint32_t query_ = 0;
  bool options_ready_ = false;
  ULONGLONG last_draw_ = 0;
};
