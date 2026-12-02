#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>
#include "include/cef_browser.h"

class NativeShell;

// Owned by the browser host on the CEF UI thread. Each document may request
// a single small icon; late replies cannot target a different tab/document.
class SiteIcons {
 public:
  explicit SiteIcons(NativeShell& shell);
  void Reset(int id);
  void Request(CefRefPtr<CefBrowser> browser, const std::vector<CefString>& candidates);

 private:
  struct State {
    explicit State(NativeShell& owner) : shell(owner) {}
    NativeShell& shell;
    std::map<int, unsigned long long> tickets;
    unsigned long long next_ticket = 0;
  };
  class Reply;
  std::shared_ptr<State> state_;
};
