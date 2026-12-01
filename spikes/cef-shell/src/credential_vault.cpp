#include "credential_vault.h"

#include <windows.h>
#include <wincrypt.h>
#include <winhttp.h>
#include <algorithm>
#include <string>

namespace nort::credentials {
namespace {
constexpr std::size_t kMaxSecret = 64 * 1024;
constexpr std::size_t kMaxEnvelope = 128 * 1024;

bool Context(std::wstring_view profile, std::wstring_view origin, std::wstring& result) {
  if (profile.empty() || profile.size() > 64 || origin.size() > 2048 ||
      !std::all_of(profile.begin(), profile.end(), [](wchar_t c) {
        return (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'-';
      })) return false;
  std::wstring url(origin);
  URL_COMPONENTS parts{};
  parts.dwStructSize = sizeof(parts);
  parts.dwSchemeLength = parts.dwHostNameLength = parts.dwUserNameLength =
      parts.dwPasswordLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = 1;
  if (url.find(L'\0') != std::wstring::npos ||
      !WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &parts) ||
      parts.nScheme != INTERNET_SCHEME_HTTPS || parts.dwHostNameLength == 0 ||
      parts.dwUserNameLength || parts.dwPasswordLength || parts.dwExtraInfoLength ||
      parts.dwUrlPathLength) return false;
  result = L"NORT credential envelope v1\n";
  result.append(profile);
  result += L'\n';
  result.append(origin);
  return true;
}

bool Transform(bool protect, std::wstring_view profile, std::wstring_view origin,
               std::span<const std::uint8_t> input, std::vector<std::uint8_t>& output) {
  if (!input.empty() && !output.empty()) {
    const auto source_address = reinterpret_cast<std::uintptr_t>(input.data());
    const auto output_address = reinterpret_cast<std::uintptr_t>(output.data());
    if (source_address >= output_address && source_address - output_address < output.size()) return false;
    if (output_address >= source_address && output_address - source_address < input.size()) return false;
  }
  Clear(output);
  std::wstring context;
  if (input.empty() || input.size() > (protect ? kMaxSecret : kMaxEnvelope) ||
      !Context(profile, origin, context)) return false;
  DATA_BLOB source{static_cast<DWORD>(input.size()), const_cast<BYTE*>(input.data())};
  DATA_BLOB entropy{static_cast<DWORD>(context.size() * sizeof(wchar_t)),
                    reinterpret_cast<BYTE*>(context.data())};
  DATA_BLOB decoded{};
  const bool ok = protect
      ? CryptProtectData(&source, L"NORT synthetic credential", &entropy, nullptr,
                         nullptr, CRYPTPROTECT_UI_FORBIDDEN, &decoded) != FALSE
      : CryptUnprotectData(&source, nullptr, &entropy, nullptr, nullptr,
                           CRYPTPROTECT_UI_FORBIDDEN, &decoded) != FALSE;
  if (!ok) return false;
  const bool bounded = decoded.cbData <= (protect ? kMaxEnvelope : kMaxSecret);
  try {
    if (bounded) output.assign(decoded.pbData, decoded.pbData + decoded.cbData);
  } catch (...) {
    SecureZeroMemory(decoded.pbData, decoded.cbData);
    LocalFree(decoded.pbData);
    return false;
  }
  SecureZeroMemory(decoded.pbData, decoded.cbData);
  LocalFree(decoded.pbData);
  return bounded;
}
}

void Clear(std::vector<std::uint8_t>& bytes) {
  if (!bytes.empty()) SecureZeroMemory(bytes.data(), bytes.size());
  bytes.clear();
}
bool ProtectSynthetic(std::wstring_view profile, std::wstring_view origin,
                      std::span<const std::uint8_t> input, std::vector<std::uint8_t>& output) {
  return Transform(true, profile, origin, input, output);
}
bool UnprotectSynthetic(std::wstring_view profile, std::wstring_view origin,
                        std::span<const std::uint8_t> input, std::vector<std::uint8_t>& output) {
  return Transform(false, profile, origin, input, output);
}
}
