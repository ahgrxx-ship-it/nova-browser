#include "host_key.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(const std::wstring& input, const std::wstring& expected) {
  const auto actual = NormalizedHostKey(input);
  if (actual == expected) return;
  std::printf("FAIL %ls -> expected %ls\n", input.c_str(), expected.c_str());
  ++failures;
}

}  // namespace

int main() {
  Check(L"example.com", L"example.com");
  Check(L"Example.COM", L"example.com");
  Check(L"example.com.", L"example.com");
  Check(L"example.com...", L"example.com");
  Check(L"WWW.Example.COM.", L"www.example.com");
  Check(L"[::1]", L"::1");
  Check(L"[2001:DB8::1]", L"2001:db8::1");
  Check(L"", L"");
  Check(L".", L"");
  Check(L"[", L"[");
  Check(L"\u0130stanbul.example", L"\u0130stanbul.example");  // no locale folding
  Check(L"sub.example.com:8443", L"sub.example.com:8443");  // CEF never adds a port
  if (failures == 0) std::printf("host_key: all checks passed\n");
  return failures == 0 ? 0 : 1;
}
