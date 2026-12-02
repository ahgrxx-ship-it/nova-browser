// Contracts for the extension folder configuration read before CefInitialize.
#include "extension_folders.h"

#include <cstdio>
#include <cstdlib>
#include <cwctype>
#include <filesystem>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool condition, const char* what) {
  if (condition) return;
  std::printf("FAIL %s\n", what);
  ++failures;
}

std::wstring Absolute(const std::wstring& leaf) {
  return (std::filesystem::current_path() / leaf).wstring();
}

struct TemporaryDirectory {
  std::filesystem::path path;
  TemporaryDirectory() {
    const auto leaf = std::wstring(L"nort-extensions-") +
        std::to_wstring(static_cast<unsigned long long>(std::rand()));
    path = std::filesystem::temp_directory_path() / std::filesystem::path(leaf);
    std::error_code error;
    std::filesystem::remove_all(path, error);
  }
  ~TemporaryDirectory() {
    std::error_code error;
    std::filesystem::remove_all(path, error);
  }
};

}  // namespace

int main() {
  using namespace nort::extensions;

  Check(Trim(L"  x\t\r") == L"x", "trim removes surrounding blanks");
  Check(Trim(L"   ") == L"", "trim of blanks is empty");

  const auto first = Absolute(L"ext-a");
  const auto second = Absolute(L"ext-b");
  Check(IsAbsolutePath(first), "an absolute path is accepted");
  Check(!IsAbsolutePath(L"relative/ext"), "a relative path is rejected");

  {
    std::vector<std::wstring> rejected;
    const auto accepted = Sanitize(
        {L" " + first + L" ", L"", L"#comment", second, first, L"relative"},
        &rejected);
    Check(accepted.size() == 2, "trimmed duplicates and blanks collapse");
    Check(accepted[0] == first && accepted[1] == second, "order of first use is kept");
    Check(rejected.size() == 1 && rejected[0] == L"relative",
          "the relative entry is reported once");
  }

  {
    auto upper = first;
    for (auto& unit : upper) unit = static_cast<wchar_t>(std::towupper(unit));
    const auto accepted = Sanitize({first, upper});
    Check(accepted.size() == 1, "duplicates ignore case");
  }

  {
    std::vector<std::wstring> many;
    for (int index = 0; index < 12; ++index) {
      many.push_back(Absolute(L"ext-" + std::to_wstring(index)));
    }
    std::vector<std::wstring> rejected;
    const auto accepted = Sanitize(many, &rejected);
    Check(accepted.size() == kFolderLimit, "the folder limit is enforced");
    Check(rejected.size() == 12 - kFolderLimit, "overflowing entries are reported");
  }

  {
    std::vector<std::wstring> rejected;
    Sanitize({Absolute(L"a,b")}, &rejected);
    Check(rejected.size() == 1, "a comma cannot split the load-extension value");
    rejected.clear();
    Sanitize({Absolute(std::wstring(1200, L'x'))}, &rejected);
    Check(rejected.size() == 1, "an overlong path is rejected");
    rejected.clear();
    Sanitize({Absolute(L"bad\nline")}, &rejected);
    Check(rejected.size() == 1, "a control character is rejected");
  }

  Check(SwitchValue({first, second}) == first + L"," + second,
        "the switch value joins folders with commas");
  Check(SwitchValue({}) == L"", "no folders produce no switch value");
  Check(SwitchValue({L"relative"}) == L"", "invalid folders never reach the switch");

  {
    const auto text = Serialize({first, second});
    std::vector<std::wstring> rejected;
    const auto parsed = Parse(text, &rejected);
    Check(parsed.size() == 2 && parsed[0] == first && parsed[1] == second,
          "serialised folders parse back unchanged");
    Check(rejected.empty(), "the serialised file has no rejected entry");
    Check(Parse(L"\r\n# note\r\n" + first + L"\r\n").size() == 1,
          "blank lines and comments are ignored");
  }

  {
    TemporaryDirectory temporary;
    const auto profile = temporary.path / L"Profile";
    Check(Load(profile).empty(), "a missing configuration reads as empty");
    Check(Save(profile, {first, second}), "saving creates the profile directory");
    const auto loaded = Load(profile);
    Check(loaded.size() == 2 && loaded[0] == first && loaded[1] == second,
          "a saved configuration round-trips");
    Check(Save(profile, {}), "an empty list can be saved");
    Check(Load(profile).empty(), "an empty list clears the configuration");
    std::vector<std::wstring> rejected;
    Check(!Save(profile, {L"relative"}), "an invalid folder is not written");
    Check(Save(profile, {first}), "a valid folder is still written");
    Check(!std::filesystem::exists(ConfigPath(profile).wstring() + L".tmp"),
          "no temporary file is left behind");
  }

  if (failures == 0) std::printf("extension_folders: all checks passed\n");
  return failures == 0 ? 0 : 1;
}
