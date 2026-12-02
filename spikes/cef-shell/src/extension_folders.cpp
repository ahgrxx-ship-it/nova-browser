#include "extension_folders.h"

#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <fstream>
#include <iterator>
#include <system_error>

namespace nort::extensions {
namespace {

std::wstring Lower(std::wstring value) {
  for (auto& unit : value) unit = static_cast<wchar_t>(std::towlower(unit));
  return value;
}

bool HasControl(const std::wstring& path) {
  return std::any_of(path.begin(), path.end(), [](wchar_t unit) {
    return unit < 0x20 || (unit >= 0x7f && unit <= 0x9f);
  });
}

void Reject(std::vector<std::wstring>* rejected, const std::wstring& entry) {
  if (rejected) rejected->push_back(entry);
}

// UTF-8 rather than a locale-dependent code page: the file is written and read
// by NORT only, and tests compile this module on Linux too.
std::string Encode(const std::wstring& text) {
  std::string out;
  out.reserve(text.size());
  for (std::size_t index = 0; index < text.size(); ++index) {
    std::uint32_t code = static_cast<std::uint32_t>(text[index]);
    if constexpr (sizeof(wchar_t) == 2) {
      if (code >= 0xd800 && code <= 0xdbff && index + 1 < text.size()) {
        const std::uint32_t low = static_cast<std::uint32_t>(text[index + 1]);
        if (low >= 0xdc00 && low <= 0xdfff) {
          code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
          ++index;
        }
      }
    }
    if (code < 0x80) {
      out.push_back(static_cast<char>(code));
    } else if (code < 0x800) {
      out.push_back(static_cast<char>(0xc0 | (code >> 6)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
    } else if (code < 0x10000) {
      out.push_back(static_cast<char>(0xe0 | (code >> 12)));
      out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3f)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
    } else {
      out.push_back(static_cast<char>(0xf0 | (code >> 18)));
      out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3f)));
      out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3f)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
    }
  }
  return out;
}

std::wstring Decode(const std::string& bytes) {
  std::wstring out;
  out.reserve(bytes.size());
  for (std::size_t index = 0; index < bytes.size();) {
    const auto lead = static_cast<unsigned char>(bytes[index]);
    std::uint32_t code = 0;
    std::size_t length = 0;
    if (lead < 0x80) { code = lead; length = 1; }
    else if ((lead & 0xe0) == 0xc0) { code = lead & 0x1f; length = 2; }
    else if ((lead & 0xf0) == 0xe0) { code = lead & 0x0f; length = 3; }
    else if ((lead & 0xf8) == 0xf0) { code = lead & 0x07; length = 4; }
    else return out;  // Truncated or invalid: keep what was decoded so far.
    if (index + length > bytes.size()) return out;
    bool complete = true;
    for (std::size_t offset = 1; offset < length; ++offset) {
      const auto next = static_cast<unsigned char>(bytes[index + offset]);
      if ((next & 0xc0) != 0x80) { complete = false; break; }
      code = (code << 6) | (next & 0x3f);
    }
    if (!complete) return out;
    index += length;
    if constexpr (sizeof(wchar_t) == 2) {
      if (code > 0x10ffff) return out;
      if (code >= 0x10000) {
        code -= 0x10000;
        out.push_back(static_cast<wchar_t>(0xd800 + (code >> 10)));
        out.push_back(static_cast<wchar_t>(0xdc00 + (code & 0x3ff)));
      } else {
        out.push_back(static_cast<wchar_t>(code));
      }
    } else {
      out.push_back(static_cast<wchar_t>(code));
    }
  }
  return out;
}

}  // namespace

std::wstring Trim(std::wstring value) {
  const auto blank = [](wchar_t unit) { return unit == L' ' || unit == L'\t' || unit == L'\r'; };
  while (!value.empty() && blank(value.front())) value.erase(value.begin());
  while (!value.empty() && blank(value.back())) value.pop_back();
  return value;
}

bool IsAbsolutePath(const std::wstring& path) {
  if (path.empty()) return false;
  return std::filesystem::path(path).is_absolute();
}

std::vector<std::wstring> Sanitize(const std::vector<std::wstring>& requested,
                                   std::vector<std::wstring>* rejected) {
  std::vector<std::wstring> accepted;
  std::vector<std::wstring> seen;
  for (const auto& entry : requested) {
    const auto path = Trim(entry);
    if (path.empty() || path.front() == L'#') continue;
    if (path.size() > kPathLimit || !IsAbsolutePath(path) || HasControl(path) ||
        path.find(L',') != std::wstring::npos) {
      Reject(rejected, path);
      continue;
    }
    // Windows paths are case-insensitive; comparing folded forms keeps one
    // entry when the same folder is added with another capitalisation.
    const auto folded = Lower(path);
    if (std::find(seen.begin(), seen.end(), folded) != seen.end()) continue;
    if (accepted.size() >= kFolderLimit) {
      Reject(rejected, path);
      continue;
    }
    seen.push_back(folded);
    accepted.push_back(path);
  }
  return accepted;
}

std::vector<std::wstring> Parse(const std::wstring& text,
                                std::vector<std::wstring>* rejected) {
  std::vector<std::wstring> lines;
  std::wstring current;
  for (const wchar_t unit : text) {
    if (unit == L'\n') {
      lines.push_back(Trim(std::move(current)));
      current.clear();
    } else {
      current.push_back(unit);
    }
  }
  lines.push_back(Trim(std::move(current)));
  return Sanitize(lines, rejected);
}

std::wstring Serialize(const std::vector<std::wstring>& folders) {
  std::wstring text = L"# NORT extension folders: one absolute path per line.\r\n";
  text += L"# Applied on the next start. Delete a line to stop loading it.\r\n";
  for (const auto& folder : folders) {
    text += folder;
    text += L"\r\n";
  }
  return text;
}

std::wstring SwitchValue(const std::vector<std::wstring>& folders) {
  std::wstring value;
  for (const auto& folder : Sanitize(folders)) {
    if (!value.empty()) value.push_back(L',');
    value += folder;
  }
  return value;
}

std::filesystem::path ConfigPath(const std::filesystem::path& profile) {
  return profile / kConfigName;
}

std::vector<std::wstring> Load(const std::filesystem::path& profile,
                               std::vector<std::wstring>* rejected) {
  const auto path = ConfigPath(profile);
  std::error_code error;
  const auto size = std::filesystem::file_size(path, error);
  if (error || size == 0 || size > kFileLimit) return {};
  std::ifstream file(path, std::ios::binary);
  if (!file) return {};
  const std::string bytes((std::istreambuf_iterator<char>(file)),
                          std::istreambuf_iterator<char>());
  if (!file.good() && !file.eof()) return {};
  return Parse(Decode(bytes), rejected);
}

bool Save(const std::filesystem::path& profile, const std::vector<std::wstring>& folders) {
  std::vector<std::wstring> rejected;
  const auto accepted = Sanitize(folders, &rejected);
  // Refuse instead of silently dropping a folder the caller asked to keep.
  if (!rejected.empty() || profile.empty()) return false;
  std::error_code error;
  std::filesystem::create_directories(profile, error);
  const auto text = Encode(Serialize(accepted));
  if (text.size() > kFileLimit) return false;
  const auto path = ConfigPath(profile);
  // Write beside the target and replace it, so an interrupted save cannot
  // leave a half-written configuration that drops every folder.
  const auto temporary = path.wstring() + L".tmp";
  {
    std::ofstream file(std::filesystem::path(temporary), std::ios::binary | std::ios::trunc);
    if (!file) return false;
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!file) return false;
  }
  std::filesystem::rename(std::filesystem::path(temporary), path, error);
  if (error) {
    std::filesystem::remove(std::filesystem::path(temporary), error);
    return false;
  }
  return true;
}

}  // namespace nort::extensions
