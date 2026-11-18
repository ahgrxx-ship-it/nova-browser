#pragma once

#include <windows.h>

#include <cstddef>
#include <string>
#include <vector>

class BrowserCommands {
 public:
  virtual ~BrowserCommands() = default;
  virtual void NewTab() = 0;
  virtual void CloseActiveTab() = 0;
  virtual void SelectTab(std::size_t index) = 0;
  virtual void CycleTab(bool backwards) = 0;
  virtual void FinishTabClose(int browser_id) = 0;
  virtual void ContinueWindowClose() = 0;
  virtual void Navigate(const std::wstring& address) = 0;
  virtual void Back() = 0;
  virtual void Forward() = 0;
  virtual void Reload() = 0;
  virtual void Resize(const RECT& bounds) = 0;
  virtual void CloseWindow() = 0;
};

class NativeShell {
 public:
  explicit NativeShell(BrowserCommands& browser) : browser_(browser) {}
  bool Create(HINSTANCE instance);
  HWND Window() const { return window_; }
  RECT ContentBounds() const;
  void SetTabs(const std::vector<std::wstring>& titles);
  void SetTabTitle(int index, const std::wstring& title);
  void SetSelectedTab(int index);
  void SetAddress(const std::wstring& address);
  void FocusAddress();
  void SetHistory(bool can_go_back, bool can_go_forward);
  void SetStatus(const std::wstring& status);
  void PostTabClose(int browser_id);
  void PostWindowCloseContinuation();
  void PostAddressFocus();
  bool PostShortcut(int key, bool control, bool shift, bool alt, bool repeat);
  void Destroy();

 private:
  static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam,
                                     LPARAM lparam);
  static LRESULT CALLBACK AddressProc(HWND window, UINT message, WPARAM wparam,
                                      LPARAM lparam);
  static LRESULT CALLBACK MessageHook(int code, WPARAM wparam, LPARAM lparam);
  LRESULT HandleMessage(UINT message, WPARAM wparam, LPARAM lparam);
  bool CreateControls();
  void SubmitAddress();
  void Layout();

  BrowserCommands& browser_;
  HWND window_ = nullptr;
  HWND tabs_ = nullptr;
  HWND new_tab_ = nullptr;
  HWND back_ = nullptr;
  HWND forward_ = nullptr;
  HWND reload_ = nullptr;
  HWND address_ = nullptr;
  HWND go_ = nullptr;
  HHOOK key_hook_ = nullptr;
  WNDPROC original_address_proc_ = nullptr;
};
