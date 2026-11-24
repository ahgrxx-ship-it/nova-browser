#include "profiles.h"
#include <shlobj.h>
#include <vector>
#include <string>

namespace fs = std::filesystem;
namespace {
fs::path root, current;
std::wstring active;
constexpr auto kDefault = L"default";
bool temporary = false;

bool IsId(const std::wstring& id) {
  if (id == kDefault) return true;
  if (id.size() != 36) return false;
  for (size_t i = 0; i < id.size(); ++i) {
    wchar_t c = id[i];
    if (i == 8 || i == 13 || i == 18 || i == 23) { if (c != L'-') return false; }
    else if (!(c >= L'0' && c <= L'9') && !(c >= L'a' && c <= L'f')) return false;
  }
  return true;
}
fs::path Directory(const std::wstring& id) {
  return id == kDefault ? root : root / L"Profiles" / id;
}
std::wstring Value(const wchar_t* section, const wchar_t* key, const wchar_t* fallback) {
  wchar_t value[128]{};
  GetPrivateProfileStringW(section, key, fallback, value, 128, (root / L"profiles.ini").c_str());
  return value;
}
bool Write(const wchar_t* section, const wchar_t* key, const wchar_t* value) {
  return WritePrivateProfileStringW(section, key, value, (root / L"profiles.ini").c_str()) != FALSE;
}
struct Picker { std::vector<std::wstring> ids; };
void Add(HWND dialog, Picker& picker, const std::wstring& id) {
  auto name = Value(L"Names", id.c_str(), id == kDefault ? L"Personal" : L"");
  if (name.empty()) return;
  auto index = SendDlgItemMessageW(dialog, 111, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
  if (index < 0) return;
  picker.ids.push_back(id);
  if (id == active) SendDlgItemMessageW(dialog, 111, LB_SETCURSEL, index, 0);
}
INT_PTR CALLBACK Dialog(HWND dialog, UINT msg, WPARAM wp, LPARAM lp) {
  auto* picker = reinterpret_cast<Picker*>(GetWindowLongPtrW(dialog, DWLP_USER));
  if (msg == WM_INITDIALOG) {
    picker = reinterpret_cast<Picker*>(lp);
    SetWindowLongPtrW(dialog, DWLP_USER, lp);
    SendDlgItemMessageW(dialog, 112, EM_SETLIMITTEXT, 64, 0);
    Add(dialog, *picker, kDefault);
    std::error_code ec;
    for (auto& entry : fs::directory_iterator(root / L"Profiles", ec)) {
      auto id = entry.path().filename().wstring();
      if (IsId(id) && id != kDefault && entry.is_directory(ec)) Add(dialog, *picker, id);
    }
    return TRUE;
  }
  if (msg != WM_COMMAND || !picker) return FALSE;
  const int cmd = LOWORD(wp);
  if (cmd == IDCANCEL) { EndDialog(dialog, 0); return TRUE; }
  auto index = SendDlgItemMessageW(dialog, 111, LB_GETCURSEL, 0, 0);
  if (cmd == IDOK && index >= 0 && static_cast<size_t>(index) < picker->ids.size()) {
    if (Write(L"Startup", L"Profile", picker->ids[index].c_str())) EndDialog(dialog, 1);
    return TRUE;
  }
  if (cmd != 113 && cmd != 114) return FALSE;
  wchar_t name[65]{};
  if (!GetDlgItemTextW(dialog, 112, name, 65) || wcspbrk(name,L"\r\n")) return TRUE;
  if (cmd == 114 && index >= 0 && static_cast<size_t>(index) < picker->ids.size()) {
    if (Write(L"Names", picker->ids[index].c_str(), name)) {
      SendDlgItemMessageW(dialog,111,LB_DELETESTRING,index,0);
      SendDlgItemMessageW(dialog,111,LB_INSERTSTRING,index,reinterpret_cast<LPARAM>(name));
      SendDlgItemMessageW(dialog,111,LB_SETCURSEL,index,0);
    }
    return TRUE;
  }
  if (cmd == 113) {
    GUID guid{};
    wchar_t buffer[40]{};
    if (FAILED(CoCreateGuid(&guid)) || !StringFromGUID2(guid,buffer,40)) return TRUE;
    std::wstring id(buffer + 1, 36);
    for (auto& c : id) if (c >= L'A' && c <= L'F') c += L'a' - L'A';
    std::error_code ec;
    if (!fs::create_directories(Directory(id),ec) || !Write(L"Names",id.c_str(),name)) return TRUE;
    Add(dialog,*picker,id);
    SendDlgItemMessageW(dialog,111,LB_SETCURSEL,picker->ids.size()-1,0);
  }
  return TRUE;
}
}
bool ChooseNextProfile(HWND owner) {
  Picker picker;
  return DialogBoxParamW(GetModuleHandleW(L"NORT.dll"), MAKEINTRESOURCEW(110), owner,
                         Dialog, reinterpret_cast<LPARAM>(&picker)) == 1;
}
bool SelectStartupProfile() {
  wchar_t fixture[32768]{};
  DWORD n = GetEnvironmentVariableW(L"NORT_TEST_STORAGE_ROOT",fixture,32768);
  if (n) {
    if (n >= 32768 || !fs::path(fixture).is_absolute()) return false;
    root = fs::path(fixture) / L"NORT Browser";
  } else {
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local))) return false;
    wchar_t exe[32768]{};
    DWORD len = GetModuleFileNameW(nullptr,exe,32768);
    std::error_code ec;
    const bool portable = len && len < 32768 && fs::exists(fs::path(exe).parent_path()/L"NORT.portable",ec);
    root = fs::path(local) / (portable ? L"NORT Portable" : L"NORT Browser");
    CoTaskMemFree(local);
    if (!len || len >= 32768 || ec) return false;
  }
  std::error_code ec;
  fs::create_directories(root,ec);
  if (ec) return false;
  active = Value(L"Startup",L"Profile",kDefault);
  if (!IsId(active)) return false;
  if (!n && !fs::exists(root / L"profiles.ini",ec)) {
    ChooseNextProfile(nullptr);
    active = Value(L"Startup",L"Profile",kDefault);
  }
  if (!IsId(active)) return false;
  current = Directory(active);
  if (active != kDefault && !fs::is_directory(current,ec)) return false;
  wchar_t mode[8]{};
  temporary = n && GetEnvironmentVariableW(L"NORT_TEST_TEMPORARY_CEF",mode,8)==1 && mode[0]==L'1';
  return true;
}
const fs::path& CurrentProfile() { return current; }
bool UseTemporaryEngine() { return temporary; }
