#pragma once

#include <windows.h>

#include <string>

class BrowserCommands {
 public:
  virtual ~BrowserCommands() = default;
  virtual void Navigate(const std::wstring& address) = 0;
  virtual void Back() = 0;
  virtual void Forward() = 0;
  virtual void Reload() = 0;
  virtual void Resize(const RECT& bounds) = 0;
  virtual bool CanClose() = 0;
};

class NativeShell {
 public:
  explicit NativeShell(BrowserCommands& browser) : browser_(browser) {}
  bool Create(HINSTANCE instance);
  HWND Window() const { return window_; }
  RECT ContentBounds() const;
  void SetAddress(const std::wstring& address);
  void SetHistory(bool can_go_back, bool can_go_forward);
  void SetStatus(const std::wstring& status);
  void Destroy();

 private:
  static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam,
                                     LPARAM lparam);
  static LRESULT CALLBACK AddressProc(HWND window, UINT message, WPARAM wparam,
                                      LPARAM lparam);
  LRESULT HandleMessage(UINT message, WPARAM wparam, LPARAM lparam);
  bool CreateControls();
  void SubmitAddress();
  void Layout();

  BrowserCommands& browser_;
  HWND window_ = nullptr;
  HWND back_ = nullptr;
  HWND forward_ = nullptr;
  HWND reload_ = nullptr;
  HWND address_ = nullptr;
  HWND go_ = nullptr;
  WNDPROC original_address_proc_ = nullptr;
};
