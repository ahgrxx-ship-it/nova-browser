#include "browser_data.h"

#include <shlobj.h>

#include <filesystem>
#include <limits>

#include "include/cef_parser.h"

extern "C" {
StorageWorker* nort_storage_start(const std::uint16_t* path, std::size_t length,
                                  void (*notify)(std::uintptr_t), std::uintptr_t context);
bool nort_storage_request(StorageWorker*, std::uint32_t operation, std::uint32_t serial,
                          std::int64_t key, const char* url, std::size_t url_length,
                          const char* title, std::size_t title_length);
bool nort_storage_poll(StorageWorker*, void (*read)(void*, const char*, std::size_t), void*);
void nort_storage_stop(StorageWorker*);
}

namespace {
std::filesystem::path DataDirectory() {
  // Smoke tests supply an absolute fixture root, outside the temporary CEF profile.
  const DWORD length = GetEnvironmentVariableW(L"NORT_TEST_STORAGE_ROOT", nullptr, 0);
  if (length) {
    std::wstring fixture(length, L'\0');
    const DWORD written = GetEnvironmentVariableW(L"NORT_TEST_STORAGE_ROOT", fixture.data(), length);
    if (!written || written >= length) return {};
    fixture.resize(written);
    const std::filesystem::path path(fixture);
    return path.is_absolute() ? path / L"NORT Browser" : std::filesystem::path();
  }
  PWSTR raw = nullptr;
  std::filesystem::path directory;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DONT_VERIFY, nullptr, &raw))) {
    directory = std::filesystem::path(raw) / L"NORT Browser";
  }
  CoTaskMemFree(raw);
  return directory;
}

void Notify(std::uintptr_t context) {
  PostMessageW(reinterpret_cast<HWND>(context), BrowserData::kReplyMessage, 0, 0);
}

void ReadReply(void* context, const char* data, std::size_t length) {
  const auto value = CefParseJSON(data, length, JSON_PARSER_RFC);
  if (value && value->GetType() == VTYPE_DICTIONARY) {
    *static_cast<CefRefPtr<CefDictionaryValue>*>(context) = value->GetDictionary();
  }
}
}  // namespace

BrowserData::~BrowserData() { Stop(); }

void BrowserData::Start(HWND window) {
  const auto path = DataDirectory().wstring();
  if (path.empty()) return;
  const std::u16string utf16(path.begin(), path.end());
  worker_ = nort_storage_start(reinterpret_cast<const std::uint16_t*>(utf16.data()), utf16.size(),
      Notify, reinterpret_cast<std::uintptr_t>(window));
}

void BrowserData::Stop() {
  nort_storage_stop(worker_);
  worker_ = nullptr;
}

std::uint32_t BrowserData::Send(Op op, const std::string& url, const std::string& title,
                                std::int64_t key) {
  if (serial_ == static_cast<std::uint32_t>(std::numeric_limits<int>::max())) serial_ = 0;
  ++serial_;
  return nort_storage_request(worker_, static_cast<std::uint32_t>(op), serial_, key,
      url.data(), url.size(), title.data(), title.size()) ? serial_ : 0;
}

CefRefPtr<CefDictionaryValue> BrowserData::Poll() {
  CefRefPtr<CefDictionaryValue> reply;
  nort_storage_poll(worker_, ReadReply, &reply);
  return reply;
}
