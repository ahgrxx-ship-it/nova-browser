#include "browser_data.h"
#include "profiles.h"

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
  if (GetEnvironmentVariableW(L"NORT_TEST_STORAGE_ROOT",nullptr,0)) {
    test_window_ = window;
    SetPropW(test_window_,L"NORT.TestBookmarkChecks",reinterpret_cast<HANDLE>(1));
  }
  const auto path = CurrentProfile().wstring();
  if (path.empty()) return;
  const std::u16string utf16(path.begin(), path.end());
  worker_ = nort_storage_start(reinterpret_cast<const std::uint16_t*>(utf16.data()), utf16.size(),
      Notify, reinterpret_cast<std::uintptr_t>(window));
}

void BrowserData::Stop() {
  nort_storage_stop(worker_);
  worker_ = nullptr;
  test_window_ = nullptr;
}

std::uint32_t BrowserData::Send(Op op, const std::string& url, const std::string& title,
                                std::int64_t key) {
  if (serial_ == static_cast<std::uint32_t>(std::numeric_limits<int>::max())) serial_ = 0;
  ++serial_;
  const bool accepted = nort_storage_request(worker_, static_cast<std::uint32_t>(op), serial_, key,
      url.data(), url.size(), title.data(), title.size());
  // Scalar count only in isolated test profiles. No URL or browsing data is
  // exposed, and the application never reads this property to make decisions.
  if (accepted && test_window_ && op == Op::Check) {
    if (check_requests_ < std::numeric_limits<UINT_PTR>::max()-1) ++check_requests_;
    SetPropW(test_window_,L"NORT.TestBookmarkChecks",reinterpret_cast<HANDLE>(check_requests_+1));
  }
  return accepted ? serial_ : 0;
}

CefRefPtr<CefDictionaryValue> BrowserData::Poll() {
  CefRefPtr<CefDictionaryValue> reply;
  nort_storage_poll(worker_, ReadReply, &reply);
  return reply;
}
