#include "temporary_profile.h"

#include <objbase.h>
#include <winternl.h>

#include <array>
#include <cstdint>
#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

namespace {
constexpr DWORD kShareAll = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
constexpr DWORD kSharePinned = FILE_SHARE_READ;

class Handle {
 public:
  explicit Handle(HANDLE value = INVALID_HANDLE_VALUE) : value_(value) {}
  ~Handle() { if (value_ != INVALID_HANDLE_VALUE) CloseHandle(value_); }
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
  Handle(Handle&& other) noexcept : value_(other.Release()) {}
  HANDLE Get() const { return value_; }
  HANDLE Release() { return std::exchange(value_, INVALID_HANDLE_VALUE); }
  void Reset(HANDLE value) {
    if (value_ != INVALID_HANDLE_VALUE) CloseHandle(value_);
    value_ = value;
  }

 private:
  HANDLE value_;
};

DWORD OpenRelative(HANDLE parent, std::wstring_view name, ACCESS_MASK access,
                   ULONG sharing, ULONG disposition, ULONG options, HANDLE& result) {
  UNICODE_STRING leaf{};
  leaf.Buffer = const_cast<wchar_t*>(name.data());
  leaf.Length = static_cast<USHORT>(name.size() * sizeof(wchar_t));
  leaf.MaximumLength = leaf.Length;
  OBJECT_ATTRIBUTES attributes{};
  attributes.Length = sizeof(attributes);
  attributes.RootDirectory = parent;
  attributes.ObjectName = &leaf;
  IO_STATUS_BLOCK io{};
  // Open only the entry under this parent handle, never its reparse target.
  const auto status = NtCreateFile(
      &result, access | SYNCHRONIZE, &attributes, &io, nullptr,
      FILE_ATTRIBUTE_NORMAL, sharing, disposition,
      options | FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT, nullptr, 0);
  return status < 0 ? RtlNtStatusToDosError(status) : ERROR_SUCCESS;
}

DWORD Inspect(HANDLE handle, BY_HANDLE_FILE_INFORMATION& info) {
  if (!GetFileInformationByHandle(handle, &info)) return GetLastError();
  if ((info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
    return ERROR_REPARSE_POINT_ENCOUNTERED;
  }
  return ERROR_SUCCESS;
}

struct Entry {
  Handle handle;
  std::vector<Entry> children;
};

DWORD Collect(Entry& parent, unsigned depth, size_t& count) {
  if (depth >= 64) return ERROR_DIRECTORY;
  alignas(FILE_FULL_DIR_INFO) std::array<unsigned char, 8192> buffer{};
  auto query = FileFullDirectoryRestartInfo;
  while (GetFileInformationByHandleEx(parent.handle.Get(), query, buffer.data(),
                                      static_cast<DWORD>(buffer.size()))) {
    query = FileFullDirectoryInfo;
    const auto* item = reinterpret_cast<const FILE_FULL_DIR_INFO*>(buffer.data());
    while (true) {
      const std::wstring_view name(item->FileName, item->FileNameLength / sizeof(wchar_t));
      if (name != L"." && name != L"..") {
        if (name.empty() || name.find_first_of(L"\\/:") != std::wstring_view::npos ||
            ++count > 16384) {
          return ERROR_INVALID_NAME;
        }
        HANDLE raw = INVALID_HANDLE_VALUE;
        const DWORD opened = OpenRelative(parent.handle.Get(), name,
            DELETE | FILE_READ_ATTRIBUTES | FILE_LIST_DIRECTORY, kSharePinned,
            FILE_OPEN, 0, raw);
        if (opened) return opened;
        Entry child{Handle(raw), {}};
        BY_HANDLE_FILE_INFORMATION info{};
        if (const DWORD error = Inspect(raw, info)) return error;
        if ((info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
          if (const DWORD error = Collect(child, depth + 1, count)) return error;
        } else if (info.nNumberOfLinks != 1) {
          return ERROR_ACCESS_DENIED;
        }
        parent.children.push_back(std::move(child));
      }
      if (!item->NextEntryOffset) break;
      item = reinterpret_cast<const FILE_FULL_DIR_INFO*>(
          reinterpret_cast<const unsigned char*>(item) + item->NextEntryOffset);
    }
  }
  const DWORD error = GetLastError();
  return error == ERROR_NO_MORE_FILES ? ERROR_SUCCESS : error;
}

DWORD DeleteTree(Entry& entry) {
  for (auto& child : entry.children) {
    if (const DWORD error = DeleteTree(child)) return error;
  }
  FILE_DISPOSITION_INFO disposition{TRUE};
  if (!SetFileInformationByHandle(entry.handle.Get(), FileDispositionInfo,
                                  &disposition, sizeof(disposition))) {
    return GetLastError();
  }
  // Finalize each deletion before trying to delete its parent.
  CloseHandle(entry.handle.Release());
  return ERROR_SUCCESS;
}

DWORD CleanOnce(HANDLE parent, HANDLE original, const std::wstring& name) {
  HANDLE raw = INVALID_HANDLE_VALUE;
  const DWORD opened = OpenRelative(parent, name,
      DELETE | FILE_READ_ATTRIBUTES | FILE_LIST_DIRECTORY, kSharePinned,
      FILE_OPEN, FILE_DIRECTORY_FILE, raw);
  if (opened) return opened;
  Entry root{Handle(raw), {}};
  BY_HANDLE_FILE_INFORMATION expected{}, actual{};
  if (const DWORD error = Inspect(original, expected)) return error;
  if (const DWORD error = Inspect(raw, actual)) return error;
  if (expected.dwVolumeSerialNumber != actual.dwVolumeSerialNumber ||
      expected.nFileIndexHigh != actual.nFileIndexHigh ||
      expected.nFileIndexLow != actual.nFileIndexLow) {
    return ERROR_INVALID_OWNER;
  }
  size_t count = 0;
  if (const DWORD error = Collect(root, 0, count)) return error;
  return DeleteTree(root);
}
}  // namespace

TemporaryProfile::~TemporaryProfile() {
  if (identity_ != INVALID_HANDLE_VALUE) CloseHandle(identity_);
  if (parent_ != INVALID_HANDLE_VALUE) CloseHandle(parent_);
}

DWORD TemporaryProfile::Create() {
  if (parent_ != INVALID_HANDLE_VALUE) return ERROR_ALREADY_EXISTS;
  std::error_code error;
  const auto temp = std::filesystem::temp_directory_path(error);
  if (error) return static_cast<DWORD>(error.value());
  parent_ = CreateFileW(temp.c_str(), FILE_READ_ATTRIBUTES | FILE_TRAVERSE |
                         FILE_ADD_SUBDIRECTORY | FILE_ADD_FILE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                         OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS |
                         FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
  if (parent_ == INVALID_HANDLE_VALUE) return GetLastError();
  BY_HANDLE_FILE_INFORMATION info{};
  if (const DWORD code = Inspect(parent_, info)) return code;

  GUID id{};
  wchar_t guid[40]{};
  if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, guid, ARRAYSIZE(guid))) {
    return ERROR_GEN_FAILURE;
  }
  name_ = std::wstring(L"nort-cef-") + guid;
  const DWORD result = OpenRelative(parent_, name_, FILE_READ_ATTRIBUTES, kShareAll,
      FILE_CREATE, FILE_DIRECTORY_FILE, identity_);
  if (!result) path_ = temp / name_;
  return result;
}

DWORD TemporaryProfile::Clean() {
  if (identity_ == INVALID_HANDLE_VALUE) return ERROR_INVALID_HANDLE;
  constexpr std::array<DWORD, 4> delays{0, 50, 100, 200};
  DWORD error = ERROR_SUCCESS;
  for (const DWORD delay : delays) {
    if (delay) Sleep(delay);
    error = CleanOnce(parent_, identity_, name_);
    if (error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION) break;
  }
  if (!error) CloseHandle(std::exchange(identity_, INVALID_HANDLE_VALUE));
  return error;
}

void TemporaryProfile::Report(const char* operation, DWORD error, bool persist) const {
  std::string line = std::string("NORT ") + operation + " error=" +
                     std::to_string(error) + "\r\n";
  OutputDebugStringA(line.c_str());
  const auto stderr_handle = GetStdHandle(STD_ERROR_HANDLE);
  DWORD written = 0;
  if (stderr_handle && stderr_handle != INVALID_HANDLE_VALUE) {
    WriteFile(stderr_handle, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
  }
  if (!persist || name_.empty()) return;
  HANDLE raw = INVALID_HANDLE_VALUE;
  const std::string_view stage(operation);
  const auto diagnostic = name_ + L"." + std::wstring(stage.begin(), stage.end()) +
                          L".diagnostic.txt";
  if (OpenRelative(parent_, diagnostic, FILE_APPEND_DATA,
                   FILE_SHARE_READ, FILE_CREATE, FILE_NON_DIRECTORY_FILE, raw) == ERROR_SUCCESS) {
    const Handle log(raw);
    WriteFile(log.Get(), line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
  }
}

DWORD TemporaryProfile::Defer() const {
  if (identity_ == INVALID_HANDLE_VALUE) return ERROR_INVALID_HANDLE;
  const auto self = GetCurrentProcess();
  const Handle process(OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION,
                                   FALSE, GetCurrentProcessId()));
  if (!process.Get()) return GetLastError();

  std::array<Handle, 3> duplicates;
  const std::array<HANDLE, 3> original{parent_, identity_, process.Get()};
  std::array<HANDLE, 3> inherited{};
  for (size_t i = 0; i < inherited.size(); ++i) {
    HANDLE copy = INVALID_HANDLE_VALUE;
    if (!DuplicateHandle(self, original[i], self, &copy, 0, TRUE,
                         DUPLICATE_SAME_ACCESS)) {
      return GetLastError();
    }
    duplicates[i].Reset(copy);
    inherited[i] = copy;
  }

  std::array<wchar_t, MAX_PATH> module{};
  const DWORD length = GetModuleFileNameW(nullptr, module.data(),
                                         static_cast<DWORD>(module.size()));
  if (!length || length >= module.size()) return ERROR_BAD_PATHNAME;
  const auto helper = std::filesystem::path(module.data()).parent_path() /
                      L"nort-profile-cleaner.exe";
  auto command = L"\"" + helper.wstring() + L"\"";
  for (const auto handle : inherited) {
    command += L" " + std::to_wstring(reinterpret_cast<std::uintptr_t>(handle));
  }
  command += L" " + name_;

  SIZE_T size = 0;
  InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
  if (!size) return GetLastError();
  std::vector<std::byte> storage(size);
  const auto attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
  if (!InitializeProcThreadAttributeList(attributes, 1, 0, &size)) return GetLastError();
  if (!UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                 inherited.data(), sizeof(inherited), nullptr, nullptr)) {
    const DWORD error = GetLastError();
    DeleteProcThreadAttributeList(attributes);
    return error;
  }

  STARTUPINFOEXW startup{};
  startup.StartupInfo.cb = sizeof(startup);
  startup.lpAttributeList = attributes;
  PROCESS_INFORMATION child{};
  const BOOL launched = CreateProcessW(helper.c_str(), command.data(), nullptr, nullptr,
      TRUE, CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr,
      &startup.StartupInfo, &child);
  const DWORD error = launched ? ERROR_SUCCESS : GetLastError();
  DeleteProcThreadAttributeList(attributes);
  if (launched) {
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
  }
  return error;
}

DWORD TemporaryProfile::FinishDeferred(HANDLE parent, HANDLE identity, HANDLE process,
                                       const std::wstring& name) {
  GUID id{};
  if (name.size() != 47 || name.compare(0, 9, L"nort-cef-") != 0 ||
      FAILED(CLSIDFromString(name.c_str() + 9, &id)) || !GetProcessId(process)) {
    return ERROR_INVALID_PARAMETER;
  }
  const Handle browser(process);
  TemporaryProfile profile;
  profile.parent_ = parent;
  profile.identity_ = identity;
  profile.name_ = name;
  const DWORD waiting = WaitForSingleObject(browser.Get(), 15000);
  const DWORD error = waiting == WAIT_OBJECT_0 ? profile.Clean() :
                      (waiting == WAIT_FAILED ? GetLastError() : waiting);
  if (error) profile.Report("deferred profile cleanup", error);
  return error;
}
