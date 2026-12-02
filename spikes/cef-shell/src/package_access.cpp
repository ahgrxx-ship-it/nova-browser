#include "package_access.h"
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <filesystem>
#include <string>
#include <vector>

namespace {
namespace fs = std::filesystem;
struct File {
  HANDLE handle;
  ~File() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
};
struct LocalMemory {
  void* ptr = nullptr;
  ~LocalMemory() { LocalFree(ptr); }
};
constexpr DWORD kReadExecute = FILE_GENERIC_READ | FILE_GENERIC_EXECUTE;

// Grant only non-inheritable RX on the opened package member. Reparse points
// and multiply linked files are excluded. Personal profile paths never enter
// this list. Existing explicit deny entries retain priority.
bool EnsureAccess(const fs::path& path, PSID sid, bool directory) {
  constexpr DWORD flags = FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS;
  const DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE;
  constexpr DWORD query = READ_CONTROL | FILE_READ_ATTRIBUTES;
  File file{CreateFileW(path.c_str(), query | WRITE_DAC, share, nullptr, OPEN_EXISTING, flags, nullptr)};
  const bool writable = file.handle != INVALID_HANDLE_VALUE;
  if (!writable) file.handle = CreateFileW(path.c_str(),query,share,nullptr,OPEN_EXISTING,flags,nullptr);
  BY_HANDLE_FILE_INFORMATION info{};
  if (file.handle == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(file.handle,&info) ||
      (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
      ((info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) != directory ||
      (!directory && info.nNumberOfLinks != 1)) return false;
  LocalMemory descriptor;
  PACL acl = nullptr;
  if (GetSecurityInfo(file.handle,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION,nullptr,nullptr,
                      &acl,nullptr,&descriptor.ptr) != ERROR_SUCCESS || !acl) return false;
  for (DWORD i=0; i<acl->AceCount; ++i) {
    void* raw = nullptr;
    if (!GetAce(acl,i,&raw)) return false;
    const auto* ace = static_cast<const ACCESS_ALLOWED_ACE*>(raw);
    if (ace->Header.AceType == ACCESS_ALLOWED_ACE_TYPE && !(ace->Header.AceFlags & INHERIT_ONLY_ACE) &&
        (ace->Mask & kReadExecute) == kReadExecute && EqualSid(sid,const_cast<DWORD*>(&ace->SidStart)))
      return true;
  }
  if (!writable) return false;
  EXPLICIT_ACCESSW entry{};
  entry.grfAccessPermissions=kReadExecute;
  entry.grfAccessMode=GRANT_ACCESS;
  entry.Trustee.TrusteeForm=TRUSTEE_IS_SID;
  entry.Trustee.TrusteeType=TRUSTEE_IS_GROUP;
  entry.Trustee.ptstrName=static_cast<LPWSTR>(sid);
  PACL updated=nullptr;
  if (SetEntriesInAclW(1,&entry,acl,&updated)!=ERROR_SUCCESS) return false;
  LocalMemory updated_owner{updated};
  return SetSecurityInfo(file.handle,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION,nullptr,
                         nullptr,updated,nullptr)==ERROR_SUCCESS;
}

bool IsProgramFile(const std::wstring& name) {
  static constexpr const wchar_t* members[] = {L"NORT.exe",L"NORT-Connected.exe",L"NORT.dll",L"libcef.dll",
    L"chrome_elf.dll",L"d3dcompiler_47.dll",L"dxcompiler.dll",L"icudtl.dat",L"resources.pak",
    L"chrome_100_percent.pak",L"chrome_200_percent.pak",L"v8_context_snapshot.bin",
    L"vulkan-1.dll",L"vk_swiftshader.dll",L"vk_swiftshader_icd.json",L"nort-profile-cleaner.exe",
    L"NORT-Connected.exe"};
  for (const auto member : members) if (_wcsicmp(name.c_str(),member)==0) return true;
  return false;
}
bool IsInstallerFile(const std::wstring& name) {
  if (name.size()!=12 || name.substr(0,5)!=L"unins") return false;
  for (size_t i=5;i<8;++i) if (name[i]<L'0'||name[i]>L'9') return false;
  return name.substr(8)==L".exe" || name.substr(8)==L".dat" || name.substr(8)==L".msg";
}
}

bool PrepareSandboxResources() {
  wchar_t module[32768]{};
  const DWORD size=GetModuleFileNameW(nullptr,module,32768);
  if (!size || size>=32768) return false;
  const auto root=fs::path(module).parent_path();
  const auto locales=root/L"locales";
  const auto attrs=GetFileAttributesW(locales.c_str());
  if (attrs==INVALID_FILE_ATTRIBUTES || (attrs&FILE_ATTRIBUTE_REPARSE_POINT)) return false;
  std::vector<fs::path> files;
  std::error_code ec;
  // A ZIP can be extracted anywhere. Refuse a mixed directory before touching
  // any access rules. Notices and uninstaller files need no sandbox grant.
  for (fs::directory_iterator it(root,ec),end; !ec && it!=end; it.increment(ec)) {
    const auto name=it->path().filename().wstring();
    if (IsProgramFile(name)) files.push_back(it->path());
    else if (name!=L"locales" && name!=L"Rust-licenses" && name!=L"NORT.portable" &&
             name!=L"NORT.liquid" &&
             name!=L"CEF-CREDITS.html" && name!=L"CEF-LICENSE.txt" && !IsInstallerFile(name))
      return false;
  }
  if (ec) return false;
  for (fs::directory_iterator it(locales,ec),end; !ec && it!=end; it.increment(ec)) {
    if (it->path().extension()!=L".pak") return false;
    files.push_back(it->path());
  }
  LocalMemory sid;
  if (ec || !ConvertStringSidToSidW(L"S-1-15-2-2",&sid.ptr)) return false;
  if (!EnsureAccess(root,sid.ptr,true) || !EnsureAccess(locales,sid.ptr,true)) return false;
  for (const auto& file: files) if (!EnsureAccess(file,sid.ptr,false)) return false;
  return true;
}
