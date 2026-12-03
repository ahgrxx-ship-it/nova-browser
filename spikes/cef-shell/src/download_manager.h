#pragma once
#include "browser_data.h"
#include "native_shell.h"
#include "slate_dialog.h"
#include "include/cef_download_handler.h"
#include <functional>
#include <map>
#include <vector>

class DownloadManager {
 public:
  DownloadManager(NativeShell& shell, BrowserData& data) : shell_(shell), data_(data) {}
  ~DownloadManager();
  void Show();
  void ChooseFolder();
  bool Offer(int browser_id, CefRefPtr<CefDownloadItem> item, const CefString& suggested,
             CefRefPtr<CefBeforeDownloadCallback> accept);
  void Update(CefRefPtr<CefDownloadItem> item, CefRefPtr<CefDownloadItemCallback> control);
  void CloseBrowser(int id);
  void CancelAndThen(int id, std::function<void()> on_done);
  bool ClosePending(int id) const { return waiting_close_.count(-1) || waiting_close_.count(id); }
  bool HasTransfers(int id = -1) const {
    for (const auto& entry : live_) {
      if (id == -1 || entry.second.browser_id == id) return true;
    }
    return false;
  }
  void Reply(CefRefPtr<CefDictionaryValue> reply);
  void RetryFinalizations();

 private:
  enum class Phase { Offered, Preparing, Receiving, Finishing };
  struct Transfer {
    int browser_id;
    std::wstring name, origin, stage;
    std::string source, record;
    Phase phase = Phase::Offered;
    std::int64_t received = 0, total = -1, speed = 0;
    CefRefPtr<CefBeforeDownloadCallback> accept;
    CefRefPtr<CefDownloadItemCallback> control;
    bool canceled = false;
    bool cancel_sent = false;
    std::string unsent_result;
  };
  struct Row {
    std::int64_t key;
    std::wstring name, detail, path;
    // Rendered state: a determinate bar for an active transfer and one badge
    // with a word. -1 means no bar (queued, finished or historical rows).
    std::wstring badge;
    nort::mono::Tone tone = nort::mono::Tone::Neutral;
    int permille = -1;
  };
  static INT_PTR CALLBACK DialogProc(HWND, UINT, WPARAM, LPARAM);
  void Refresh();
  void Buttons();
  void Action(int command);
  void Finish(std::int64_t key, const char* state);
  void RequestCancel(std::int64_t key);
  void ResumeClose();
  void Query();
  std::uint32_t Send(const char* command, std::int64_t key, const char* field = nullptr,
                     const CefString& value = {});
  NativeShell& shell_;
  BrowserData& data_;
  HWND panel_ = nullptr;
  slate::Theme theme_;
  bool theme_ready_ = false;
  std::map<std::int64_t,Transfer> live_;
  std::map<int,std::function<void()>> waiting_close_;
  std::vector<Row> rows_;
  CefRefPtr<CefListValue> history_;
  std::vector<std::string> cursors_;
  std::wstring folder_, error_;
  std::uint32_t query_ = 0;
  bool options_ready_ = false;
  ULONGLONG last_draw_ = 0;
};
