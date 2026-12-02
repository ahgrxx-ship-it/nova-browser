#include "temporary_profile.h"

#include <winioctl.h>

#include <cstring>
#include <fstream>
#include <iostream>

namespace {
bool Check(bool condition, const char* name) {
  if (!condition) std::cerr << name << " failed\n";
  return condition;
}

bool WriteFixture(const std::filesystem::path& path) {
  std::ofstream file(path);
  file << "fixture";
  return static_cast<bool>(file);
}

bool CreateJunction(const std::filesystem::path& link,
                    const std::filesystem::path& target) {
  if (!CreateDirectoryW(link.c_str(), nullptr)) return false;
  const HANDLE handle = CreateFileW(link.c_str(), GENERIC_WRITE, 0, nullptr,
      OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
      nullptr);
  if (handle == INVALID_HANDLE_VALUE) return false;
  struct MountPoint {
    DWORD tag;
    WORD data_length;
    WORD reserved;
    WORD substitute_offset;
    WORD substitute_length;
    WORD print_offset;
    WORD print_length;
    wchar_t paths[4096];
  } data{};
  const auto device_path = L"\\??\\" + target.wstring();
  if (device_path.size() >= 4095) {
    CloseHandle(handle);
    return false;
  }
  data.tag = IO_REPARSE_TAG_MOUNT_POINT;
  data.substitute_length = static_cast<WORD>(device_path.size() * sizeof(wchar_t));
  data.print_offset = data.substitute_length + sizeof(wchar_t);
  data.data_length = static_cast<WORD>(8 + data.print_offset + sizeof(wchar_t));
  std::memcpy(data.paths, device_path.data(), data.substitute_length);
  DWORD returned = 0;
  const BOOL success = DeviceIoControl(handle, FSCTL_SET_REPARSE_POINT, &data,
      static_cast<DWORD>(8 + data.data_length), nullptr, 0, &returned, nullptr);
  CloseHandle(handle);
  return success != FALSE;
}
}  // namespace

int main() {
  if (!Check(TemporaryProfile().Clean() == ERROR_INVALID_HANDLE, "unowned")) return 1;

  TemporaryProfile first, second;
  if (!Check(first.Create() == 0 && second.Create() == 0, "create exclusive pair")) return 1;
  if (!Check(first.Path() != second.Path(), "distinct session directories")) return 1;
  const auto keep = second.Path() / L"keep.txt";
  const auto file = first.Path() / L"session.txt";
  if (!Check(WriteFixture(file) && WriteFixture(keep), "write fixtures")) return 1;

  const HANDLE locked = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ,
      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (!Check(locked != INVALID_HANDLE_VALUE, "lock fixture")) return 1;
  const DWORD error = first.Clean();
  const bool preserved = std::filesystem::exists(file);
  CloseHandle(locked);
  if (!Check(error == ERROR_SHARING_VIOLATION && preserved, "persistent lock")) return 1;
  first.Report("test cleanup", error);
  const auto diagnostic = std::filesystem::path(first.Path().wstring() + L".test cleanup.diagnostic.txt");
  std::ifstream report(diagnostic);
  std::string line;
  std::getline(report, line);
  report.close();
  if (!Check(line.find("error=32") != std::string::npos, "persist Win32 diagnostic")) return 1;
  if (!Check(DeleteFileW(diagnostic.c_str()) != FALSE, "remove owned test diagnostic")) return 1;

  const auto junction = first.Path() / L"external";
  if (!Check(CreateJunction(junction, second.Path()), "create fixture junction")) return 1;
  if (!Check(first.Clean() == ERROR_REPARSE_POINT_ENCOUNTERED, "refuse junction")) return 1;
  if (!Check(std::filesystem::exists(junction) && std::filesystem::exists(keep) &&
             std::filesystem::exists(file), "preserve junction and both profiles")) return 1;
  if (!Check(RemoveDirectoryW(junction.c_str()) != FALSE, "detach test junction")) return 1;

  const auto original = first.Path();
  const auto moved = std::filesystem::path(original.wstring() + L".moved");
  if (!Check(MoveFileW(original.c_str(), moved.c_str()) &&
             CreateDirectoryW(original.c_str(), nullptr), "replace profile entry")) return 1;
  if (!Check(first.Clean() == ERROR_INVALID_OWNER &&
             std::filesystem::exists(original) &&
             std::filesystem::exists(moved / L"session.txt"), "refuse impostor entry")) return 1;
  if (!Check(RemoveDirectoryW(original.c_str()) &&
             MoveFileW(moved.c_str(), original.c_str()), "restore test fixture")) return 1;

  if (!Check(first.Clean() == 0 && !std::filesystem::exists(original) &&
             std::filesystem::exists(keep), "remove only owned profile")) return 1;
  if (!Check(second.Clean() == 0 && !std::filesystem::exists(second.Path()),
             "clean second session separately")) return 1;
  return 0;
}
