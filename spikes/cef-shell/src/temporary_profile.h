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
  void Report(const char* operation, DWORD error) const;
  const std::filesystem::path& Path() const { return path_; }

 private:
  HANDLE parent_ = INVALID_HANDLE_VALUE;
  HANDLE identity_ = INVALID_HANDLE_VALUE;
  std::wstring name_;
  std::filesystem::path path_;
};
