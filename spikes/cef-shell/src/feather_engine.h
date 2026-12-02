#pragma once
#include "browser_data.h"
#include "slate_dialog.h"
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

// Browser-owned observation and UI only; Rust owns admission and sampling policy.
class FeatherEngine {
 public:
  explicit FeatherEngine(BrowserData& data) : data_(data) {}
  ~FeatherEngine();
  void Start(HWND owner);
  bool Reply(std::uint32_t serial, CefRefPtr<CefDictionaryValue> reply);
  struct TabRow { int id; std::wstring label; };
  void Show(std::function<std::wstring()> tab_stats,
            std::function<std::vector<TabRow>()> rows, std::function<std::wstring(int)> optimize);
  bool GameSense() const { return game_sense_.load(); }
  bool Excluded(const std::wstring& host) const;
  bool WarmNeighbor() const;
  bool BackgroundRestoreReady() const;
 private:
  struct ProcessSample {
    DWORD pid=0;
    std::uint64_t private_bytes=0, working_set=0, created=0, ticks=0;
    double cpu=0;
    bool cpu_valid=false;
  };
  struct Sample {
    std::uint64_t private_bytes=0, working_set=0, total=0, available=0, commit=0;
    unsigned processes=0, missing=0, interval=0, pressure=3;
    DWORD eco_error=0; bool eco=false;
    double cpu=0;
    bool valid=false, cpu_valid=false, commit_valid=false;
    ULONGLONG sampled_at=0;
    std::vector<ProcessSample> details;
  };
  void Observe();
  void Refresh();
  void Save();
  void UpdateGameChoice();
  void Wake();
  static INT_PTR CALLBACK Dialog(HWND,UINT,WPARAM,LPARAM);
  static INT_PTR CALLBACK TabsDialog(HWND,UINT,WPARAM,LPARAM);
  void RefreshTabs();
  BrowserData& data_;
  HWND owner_=nullptr, panel_=nullptr, tabs_panel_=nullptr;
  slate::Theme theme_, tabs_theme_;
  std::thread thread_;
  mutable std::mutex mutex_;
  std::condition_variable wake_;
  Sample sample_;
  bool stopping_=false;
  unsigned generation_=0;
  std::atomic_uint mode_{0};
  std::atomic_bool showing_{false}, game_sense_{false};
  std::function<std::vector<TabRow>()> tab_rows_;
  std::function<std::wstring(int)> optimize_;
  std::vector<TabRow> shown_tabs_;
  std::uint32_t request_=0;
  bool ready_=false, game_choice_=false;
  std::vector<std::wstring> excluded_;
  std::function<std::wstring()> tab_stats_;
  std::wstring last_stats_, error_;
  std::vector<std::wstring> last_process_lines_;
};
