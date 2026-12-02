#pragma once

#include <string>

// Key under which NORT stores a site's history, downloads and permissions.
// policy/src/privacy.rs `host_of` lowercases ASCII, trims trailing dots and
// drops the brackets around an IPv6 literal, so every C++ lookup must derive
// the same key or a stored decision would not match the site that asked for it
// (for example the same server reached as "example.com." or "[::1]").
inline std::wstring NormalizedHostKey(const std::wstring& host) {
  std::wstring key = host;
  if (key.size() >= 2 && key.front() == L'[' && key.back() == L']') {
    key = key.substr(1, key.size() - 2);
  }
  while (!key.empty() && key.back() == L'.') key.pop_back();
  for (auto& unit : key) {
    // ASCII only, matching Rust's `to_ascii_lowercase`; the process locale must
    // not turn a Turkish dotted I into a different site.
    if (unit >= L'A' && unit <= L'Z') unit = static_cast<wchar_t>(unit - L'A' + L'a');
  }
  return key;
}
