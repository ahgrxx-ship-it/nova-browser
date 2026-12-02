#include "site_icons.h"
#include "native_shell.h"
#include "include/cef_parser.h"
#include <algorithm>
#include <array>
#include <utility>

namespace {
HICON CopySmallIcon(CefRefPtr<CefImage> image) {
  if (!image || image->IsEmpty()) return nullptr;
  int width = 0, height = 0;
  const auto pixels = image->GetAsBitmap(1.0f, CEF_COLOR_TYPE_BGRA_8888,
                                        CEF_ALPHA_TYPE_PREMULTIPLIED, width, height);
  if (!pixels || width < 1 || width > 64 || height < 1 || height > 64) return nullptr;
  const size_t length = static_cast<size_t>(width) * height * 4;
  if (pixels->GetSize() != length) return nullptr;
  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = width;
  info.bmiHeader.biHeight = -height;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  void* bits = nullptr;
  const auto color = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!color) return nullptr;
  HICON result = nullptr;
  if (bits && pixels->GetData(bits, length, 0) == length) {
    const std::array<unsigned char, 512> mask_bits{};
    const auto mask = CreateBitmap(width, height, 1, 1, mask_bits.data());
    if (mask) {
      ICONINFO icon{};
      icon.fIcon = TRUE;
      icon.hbmColor = color;
      icon.hbmMask = mask;
      result = CreateIconIndirect(&icon);
      DeleteObject(mask);
    }
  }
  DeleteObject(color);
  return result;
}
}

class SiteIcons::Reply final : public CefDownloadImageCallback {
 public:
  Reply(std::weak_ptr<State> state, int id, unsigned long long ticket)
      : state_(std::move(state)), id_(id), ticket_(ticket) {}
  void OnDownloadImageFinished(const CefString&, int status, CefRefPtr<CefImage> image) override {
    auto state = state_.lock();
    if (!state || status < 200 || status >= 300) return;
    const auto it = state->tickets.find(id_);
    if (it == state->tickets.end() || it->second != ticket_) return;
    if (auto icon = CopySmallIcon(image)) state->shell.SetTabIcon(id_, icon);
  }
 private:
  std::weak_ptr<State> state_;
  int id_;
  unsigned long long ticket_;
  IMPLEMENT_REFCOUNTING(Reply);
};

SiteIcons::SiteIcons(NativeShell& shell) : state_(std::make_shared<State>(shell)) {}

void SiteIcons::Reset(int id) {
  state_->tickets.erase(id);
  state_->shell.SetTabIcon(id, nullptr);
}

void SiteIcons::Request(CefRefPtr<CefBrowser> browser, const std::vector<CefString>& candidates) {
  const int id = browser->GetIdentifier();
  if (state_->tickets.count(id)) return;
  const auto frame = browser->GetMainFrame();
  CefURLParts page;
  if (!frame || !CefParseURL(frame->GetURL(), page) || CefString(&page.scheme) != "https" ||
      CefString(&page.host) == "nort.invalid") return;
  const size_t limit = std::min<size_t>(8, candidates.size());
  for (size_t i = 0; i < limit; ++i) {
    const auto& candidate = candidates[i];
    CefURLParts icon;
    if (candidate.length() > 4096 || !CefParseURL(candidate, icon) ||
        CefString(&icon.scheme) != "https" || CefString(&icon.host).empty() ||
        CefString(&icon.host) == "nort.invalid" ||
        !CefString(&icon.username).empty() || !CefString(&icon.password).empty()) continue;
    const auto ticket = ++state_->next_ticket;
    state_->tickets.emplace(id, ticket);
    browser->GetHost()->DownloadImage(candidate, true, 16, false, new Reply(state_, id, ticket));
    return;
  }
}
