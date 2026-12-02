#pragma once

#include <windows.h>

#include <filesystem>
#include <string>

class TemporaryProfile {
 public:
  TemporaryProfile() = default;
  ~TemporaryProfile();
  TemporaryProfile(const TemporaryProfile&) = delete;
  TemporaryProfile& operator=(const TemporaryProfile&) = delete;

  DWORD Create();
  DWORD Clean();
  DWORD Defer() const;
  static DWORD FinishDeferred(HANDLE parent, HANDLE identity, HANDLE process,
                              const std::wstring& name);
  void Report(const char* operation, DWORD error, bool persist = true) const;
  const std::filesystem::path& Path() const { return path_; }

 private:
  HANDLE parent_ = INVALID_HANDLE_VALUE;
  HANDLE identity_ = INVALID_HANDLE_VALUE;
  std::wstring name_;
  std::filesystem::path path_;
};
