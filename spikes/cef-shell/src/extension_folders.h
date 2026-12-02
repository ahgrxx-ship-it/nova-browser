#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

// Extension folders are launching configuration: Chromium only reads
// --load-extension before CefInitialize, which is earlier than the storage
// worker exists. They therefore live in a small profile file instead of the
// SQLite policy schema. Only absolute paths are accepted, no browsing data or
// credentials are stored here, and a saved change applies on the next start.
namespace nort::extensions {

inline constexpr std::size_t kFolderLimit = 8;
inline constexpr std::size_t kPathLimit = 1024;
inline constexpr wchar_t kConfigName[] = L"extensions.txt";
inline constexpr std::size_t kFileLimit = 64 * 1024;

// Trims ASCII spaces and tabs from both ends.
std::wstring Trim(std::wstring value);

// Absolute path on the host platform. A relative folder would resolve against
// whatever working directory Chromium happens to use.
bool IsAbsolutePath(const std::wstring& path);

// Trims, drops empty entries and comments, rejects relative paths, paths longer
// than kPathLimit, control characters and commas (the --load-extension list
// separator), removes case-insensitive duplicates and keeps at most
// kFolderLimit. Rejected entries are reported when the sink is not null.
std::vector<std::wstring> Sanitize(const std::vector<std::wstring>& requested,
                                   std::vector<std::wstring>* rejected = nullptr);

// One folder per line; blank lines and lines starting with '#' are ignored.
std::vector<std::wstring> Parse(const std::wstring& text,
                                std::vector<std::wstring>* rejected = nullptr);

std::wstring Serialize(const std::vector<std::wstring>& folders);

// Comma-joined value for Chromium's --load-extension switch. Empty when there
// is nothing valid to load, so the switch is never appended with no value.
std::wstring SwitchValue(const std::vector<std::wstring>& folders);

std::filesystem::path ConfigPath(const std::filesystem::path& profile);

// Missing or oversized configuration reads as "no extension folders".
std::vector<std::wstring> Load(const std::filesystem::path& profile,
                               std::vector<std::wstring>* rejected = nullptr);

// Validates again before writing and creates the profile directory if needed.
bool Save(const std::filesystem::path& profile, const std::vector<std::wstring>& folders);

}  // namespace nort::extensions
