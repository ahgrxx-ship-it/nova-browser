#include <windows.h>
#include <filesystem>
#include <string>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR arguments, int) {
  wchar_t executable[32768]{};
  const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
  if (!length || length >= 32768) return 1;
  const auto directory = std::filesystem::path(executable).parent_path();
  const auto browser = directory / L"NORT.exe";
  // Process-local environment is inherited only by the independent Connected run.
  if (!SetEnvironmentVariableW(L"NORT_CONNECTED", L"1")) return 1;
  std::wstring command = L"\"" + browser.wstring() + L"\"";
  if (arguments && std::wstring_view(arguments) == L"--google")
    command += L" \"https://accounts.google.com/\"";
  STARTUPINFOW startup{sizeof(startup)};
  PROCESS_INFORMATION process{};
  if (!CreateProcessW(browser.c_str(), command.data(), nullptr, nullptr, FALSE, 0,
                      nullptr, directory.c_str(), &startup, &process)) {
    MessageBoxW(nullptr, L"NORT Connected could not start.", L"NORT Connected", MB_OK | MB_ICONERROR);
    return 1;
  }
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  return 0;
}
