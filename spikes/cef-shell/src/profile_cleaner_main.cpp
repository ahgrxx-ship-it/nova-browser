#include "temporary_profile.h"

#include <cstdint>
#include <cwchar>

int wmain(int argc, wchar_t** argv) {
  if (argc != 5) return ERROR_INVALID_PARAMETER;
  HANDLE handles[3]{};
  for (int i = 0; i < 3; ++i) {
    wchar_t* end = nullptr;
    const auto value = std::wcstoull(argv[i + 1], &end, 10);
    if (!value || !end || *end) return ERROR_INVALID_PARAMETER;
    handles[i] = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(value));
    DWORD flags = 0;
    if (!GetHandleInformation(handles[i], &flags) || !(flags & HANDLE_FLAG_INHERIT)) {
      return ERROR_INVALID_HANDLE;
    }
  }
  return static_cast<int>(TemporaryProfile::FinishDeferred(
      handles[0], handles[1], handles[2], argv[4]));
}
