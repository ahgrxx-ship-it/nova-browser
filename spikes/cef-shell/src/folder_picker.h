#pragma once

#include <windows.h>
#include <shlobj.h>
#include <wrl/client.h>

#include <string>

// One folder picker for both the download folder and the extension lab. CEF
// initializes COM on the browser UI thread before any shell command runs, so
// the shell item dialog is available here without another CoInitializeEx.
inline std::wstring PickFolder(HWND owner) {
  Microsoft::WRL::ComPtr<IFileOpenDialog> picker;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&picker)))) {
    return {};
  }
  DWORD options = 0;
  if (FAILED(picker->GetOptions(&options)) ||
      FAILED(picker->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM |
                                FOS_DONTADDTORECENT)) ||
      FAILED(picker->Show(owner))) {
    return {};
  }
  Microsoft::WRL::ComPtr<IShellItem> selected;
  PWSTR raw = nullptr;
  if (FAILED(picker->GetResult(&selected)) ||
      FAILED(selected->GetDisplayName(SIGDN_FILESYSPATH, &raw))) {
    return {};
  }
  std::wstring path(raw);
  CoTaskMemFree(raw);
  return path;
}
