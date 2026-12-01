// White-box check of the security allowlist used before any ACL modification.
#include "../src/package_access.cpp"
#include <iostream>

int main() {
  if (!IsProgramFile(L"NORT.exe") || !IsProgramFile(L"NORT-Connected.exe") ||
      !IsProgramFile(L"nort-connected.EXE") || IsProgramFile(L"NORT-Connected.exe.bak") ||
      IsProgramFile(L"NORT-Other.exe") || IsProgramFile(L"../NORT.exe") ||
      IsProgramFile(L"NORT-Connected.exe:payload") || IsInstallerFile(L"unknown.exe")) {
    std::cerr << "Package program allowlist regression\n";
    return 1;
  }
  return 0;
}
