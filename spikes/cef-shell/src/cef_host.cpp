#include "native_shell.h"
#include "tab_manager.h"
#include "new_tab_html.h"
#include "temporary_profile.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>

#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_parser.h"
#include "include/cef_sandbox_win.h"
#include "include/cef_scheme.h"
#include "include/wrapper/cef_stream_resource_handler.h"

extern "C" bool nort_navigation_input_valid(const std::uint8_t* data, std::size_t length);

namespace {
constexpr char kStartPage[] = "https://nort.invalid/";

class StartPageFactory final : public CefSchemeHandlerFactory {
 public:
  CefRefPtr<CefResourceHandler> Create(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame,
                                       const CefString&, CefRefPtr<CefRequest> request) override {
    const bool allowed = frame && frame->IsMain() &&
        request->GetResourceType() == RT_MAIN_FRAME &&
        request->GetMethod() == "GET" && request->GetURL() == kStartPage;
    static char not_found[] = "Not found";
    CefResponse::HeaderMap headers;
    headers.emplace("Content-Security-Policy",
        "default-src 'none'; style-src 'unsafe-inline'; "
        "form-action https://duckduckgo.com; frame-ancestors 'none'; base-uri 'none'");
    headers.emplace("Referrer-Policy", "no-referrer");
    headers.emplace("X-Content-Type-Options", "nosniff");
    headers.emplace("Cache-Control", "no-store");
    return new CefStreamResourceHandler(allowed ? 200 : 404, allowed ? "OK" : "Not Found",
        allowed ? "text/html" : "text/plain", std::move(headers),
        CefStreamReader::CreateForData(allowed ? kNewTabHtml : not_found,
            allowed ? sizeof(kNewTabHtml) - 1 : sizeof(not_found) - 1));
  }
  IMPLEMENT_REFCOUNTING(StartPageFactory);
};

bool IsDiagnosticUrl(const CefURLParts& parts) {
  const auto scheme = CefString(&parts.scheme);
  const auto host = CefString(&parts.host);
  return scheme == "chrome" && CefString(&parts.path) == "/" &&
         CefString(&parts.query).empty() &&
         (host == "sandbox" || host == "process-internals");
}

bool IsWebUrl(const CefURLParts& parts) {
  const auto scheme = CefString(&parts.scheme);
  return (scheme == "https" || scheme == "http") &&
         !CefString(&parts.host).empty() &&
         CefString(&parts.username).empty() && CefString(&parts.password).empty();
}

class CefHost final : public BrowserCommands,
                      public CefClient,
                      public CefLifeSpanHandler,
                      public CefDisplayHandler,
                      public CefLoadHandler,
                      public CefKeyboardHandler,
                      public CefJSDialogHandler,
                      public CefRequestHandler,
                      public CefDownloadHandler {
 public:
  CefHost() : shell_(*this) {}

  bool Start(HINSTANCE instance) {
    if (!shell_.Create(instance)) return false;
    if (!CreateTab(kStartPage)) {
      shell_.Destroy();
      return false;
    }
    ShowWindow(shell_.Window(), SW_SHOWNORMAL);
    return true;
  }

  void NewTab() override {
    if (shutting_down_) return;
    if (CreateTab(kStartPage)) {
      shell_.FocusAddress();
    } else {
      shell_.SetStatus(L"Could not open a tab");
    }
  }

  void CloseActiveTab() override {
    if (!shutting_down_) RequestActiveClose();
  }

  void CloseTab(std::size_t index) override {
    if (shutting_down_) return;
    const auto entry = browsers_.find(tabs_.IdAt(index));
    if (entry != browsers_.end() && entry->second.container) {
      entry->second.browser->GetHost()->CloseBrowser(false);
    }
  }

  void SelectTab(std::size_t index) override {
    if (!shutting_down_ && tabs_.Select(tabs_.IdAt(index))) RefreshActive(true);
  }

  void CycleTab(bool backwards) override {
    if (!shutting_down_ && tabs_.Cycle(backwards)) RefreshActive(true);
  }

  void FinishTabClose(int browser_id) override {
    auto entry = browsers_.find(browser_id);
    if (entry == browsers_.end() || !entry->second.container) return;
    const auto container = entry->second.container;
    entry->second.container = nullptr;
    DestroyWindow(container);
  }

  void ContinueWindowClose() override {
    if (shutting_down_) RequestActiveClose();
  }

  void Navigate(const std::wstring& address) override {
    const auto browser = ActiveBrowser();
    if (!browser) return;
    const auto input = CefString(address).ToString();
    if (!nort_navigation_input_valid(
            reinterpret_cast<const std::uint8_t*>(input.data()), input.size())) {
      shell_.SetStatus(L"Enter a valid web address");
      return;
    }
    const auto first = address.find_first_not_of(L" ");
    const auto last = address.find_last_not_of(L" ");
    if (first == std::wstring::npos) return;
    auto url = address.substr(first, last - first + 1);
    if (url.find(L"://") == std::wstring::npos) url.insert(0, L"https://");
    CefURLParts parts;
    if (!CefParseURL(url, parts) || (!IsWebUrl(parts) && !IsDiagnosticUrl(parts))) {
      shell_.SetStatus(L"Use an HTTP or HTTPS address");
      return;
    }
    if (const auto frame = browser->GetMainFrame()) {
      frame->LoadURL(CefString(&parts.spec));
    }
  }

  void Back() override {
    if (const auto browser = ActiveBrowser(); browser && browser->CanGoBack()) browser->GoBack();
  }

  void Forward() override {
    if (const auto browser = ActiveBrowser(); browser && browser->CanGoForward()) browser->GoForward();
  }

  void Reload() override {
    if (const auto browser = ActiveBrowser()) browser->Reload();
  }

  void Resize(const RECT& bounds) override {
    const int height = bounds.bottom - bounds.top;
    for (const auto& item : browsers_) {
      const auto& entry = item.second;
      if (!entry.container) continue;
      MoveWindow(entry.container, 0, bounds.top, bounds.right, height, TRUE);
      if (const auto child = entry.browser->GetHost()->GetWindowHandle()) {
        MoveWindow(child, 0, 0, bounds.right, height, TRUE);
      }
    }
  }

  void CloseWindow() override {
    if (shutting_down_) return;
    shutting_down_ = true;
    RequestActiveClose();
  }

  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
  CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }
  CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
  CefRefPtr<CefJSDialogHandler> GetJSDialogHandler() override { return this; }

  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override {
    if (!creating_parent_) return;
    const int id = browser->GetIdentifier();
    if (tabs_.Add(id)) browsers_.emplace(id, BrowserEntry{browser, creating_parent_});
  }

  bool DoClose(CefRefPtr<CefBrowser> browser) override {
    // A child tab must never trigger CEF's default WM_CLOSE on the whole shell.
    shell_.PostTabClose(browser->GetIdentifier());
    return true;
  }

  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override {
    const int id = browser->GetIdentifier();
    const auto entry = browsers_.find(id);
    if (entry == browsers_.end()) return;
    const bool was_active = id == tabs_.ActiveId();
    const HWND container = entry->second.container;
    browsers_.erase(entry);
    tabs_.Remove(id);
    if (container) DestroyWindow(container);
    if (browsers_.empty()) {
      shell_.Destroy();
      CefQuitMessageLoop();
      return;
    }
    RefreshTabs();
    if (shutting_down_) shell_.PostWindowCloseContinuation();
    else if (was_active) shell_.PostAddressFocus();
  }

  bool OnBeforeUnloadDialog(CefRefPtr<CefBrowser>, const CefString&, bool is_reload,
                            CefRefPtr<CefJSDialogCallback> callback) override {
    const bool allow = MessageBoxW(shell_.Window(),
        L"This page asks for confirmation before leaving. Continue?",
        L"NORT Browser", MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) == IDOK;
    if (!allow && !is_reload) shutting_down_ = false;
    callback->Continue(allow, CefString());
    return true;
  }

  bool OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event,
                     CefEventHandle, bool*) override {
    if (browser->GetIdentifier() != tabs_.ActiveId() || event.type != KEYEVENT_RAWKEYDOWN) {
      return false;
    }
    return shell_.PostShortcut(event.windows_key_code,
        (event.modifiers & EVENTFLAG_CONTROL_DOWN) != 0,
        (event.modifiers & EVENTFLAG_SHIFT_DOWN) != 0,
        (event.modifiers & EVENTFLAG_ALT_DOWN) != 0,
        (event.modifiers & EVENTFLAG_IS_REPEAT) != 0);
  }

  bool OnBeforePopup(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, int,
                     const CefString&, const CefString&,
                     CefLifeSpanHandler::WindowOpenDisposition,
                     bool, const CefPopupFeatures&, CefWindowInfo&,
                     CefRefPtr<CefClient>&, CefBrowserSettings&,
                     CefRefPtr<CefDictionaryValue>&, bool*) override {
    return true;
  }

  bool CanDownload(CefRefPtr<CefBrowser>, const CefString&, const CefString&) override {
    return false;
  }

  bool OnBeforeDownload(CefRefPtr<CefBrowser>, CefRefPtr<CefDownloadItem>,
                        const CefString&, CefRefPtr<CefBeforeDownloadCallback>) override {
    return true;
  }

  bool OnBeforeBrowse(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame,
                      CefRefPtr<CefRequest> request, bool, bool) override {
    if (!frame->IsMain() || request->GetURL() == "about:blank") return false;
    CefURLParts parts;
    return !CefParseURL(request->GetURL(), parts) ||
           (!IsWebUrl(parts) && !IsDiagnosticUrl(parts));
  }

  void OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                       const CefString& url) override {
    if (!frame->IsMain()) return;
    auto* tab = tabs_.Find(browser->GetIdentifier());
    if (!tab) return;
    const auto address = (url == kStartPage || url == "about:blank") ? std::wstring() : url.ToWString();
    if (tab->address == address) return;
    tab->address = address;
    if (tab->id == tabs_.ActiveId()) shell_.SetAddress(tab->address);
  }

  void OnTitleChange(CefRefPtr<CefBrowser> browser, const CefString& title) override {
    auto* tab = tabs_.Find(browser->GetIdentifier());
    if (!tab) return;
    const auto name = title.empty() || title == "about:blank" ? L"New tab" : title.ToWString();
    if (tab->title == name) return;
    tab->title = name;
    shell_.SetTabTitle(tabs_.IndexOf(tab->id), tab->title);
    if (tab->id == tabs_.ActiveId()) shell_.SetStatus(tab->title);
  }

  void OnLoadingStateChange(CefRefPtr<CefBrowser> browser, bool loading, bool can_go_back,
                            bool can_go_forward) override {
    auto* tab = tabs_.Find(browser->GetIdentifier());
    if (!tab) return;
    tab->loading = loading;
    tab->can_go_back = can_go_back;
    tab->can_go_forward = can_go_forward;
    if (tab->id == tabs_.ActiveId()) {
      shell_.SetHistory(can_go_back, can_go_forward);
      shell_.SetLoading(loading);
    }
  }

  void OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, ErrorCode error,
                   const CefString& error_text, const CefString&) override {
    if (frame->IsMain() && error != ERR_ABORTED && browser->GetIdentifier() == tabs_.ActiveId()) {
      shell_.SetStatus(L"Navigation failed: " + error_text.ToWString());
    }
  }

 private:
  struct BrowserEntry {
    CefRefPtr<CefBrowser> browser;
    HWND container;
  };

  bool CreateTab(const CefString& url) {
    const auto bounds = shell_.ContentBounds();
    const int height = bounds.bottom - bounds.top;
    creating_parent_ = CreateWindowExW(0, L"STATIC", nullptr,
        WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        0, bounds.top, bounds.right, height, shell_.Window(), nullptr,
        reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(shell_.Window(), GWLP_HINSTANCE)), nullptr);
    if (!creating_parent_) return false;

    CefWindowInfo window;
    window.SetAsChild(creating_parent_, CefRect(0, 0, bounds.right, height));
    window.runtime_style = CEF_RUNTIME_STYLE_ALLOY;
    const auto browser = CefBrowserHost::CreateBrowserSync(
        window, this, url, CefBrowserSettings(), nullptr, nullptr);
    const auto container = creating_parent_;
    creating_parent_ = nullptr;
    if (!browser) {
      DestroyWindow(container);
      return false;
    }
    RefreshTabs();
    return true;
  }

  CefRefPtr<CefBrowser> ActiveBrowser() const {
    const auto entry = browsers_.find(tabs_.ActiveId());
    return entry == browsers_.end() || !entry->second.container ? nullptr : entry->second.browser;
  }

  void RequestActiveClose() {
    if (const auto browser = ActiveBrowser()) browser->GetHost()->CloseBrowser(false);
  }

  void RefreshTabs() {
    std::vector<std::wstring> titles;
    titles.reserve(tabs_.Tabs().size());
    for (const auto& tab : tabs_.Tabs()) titles.push_back(tab.title);
    shell_.SetTabs(titles);
    RefreshActive(false);
  }

  void RefreshActive(bool focus_content) {
    const int id = tabs_.ActiveId();
    for (const auto& [browser_id, entry] : browsers_) {
      if (entry.container) ShowWindow(entry.container, browser_id == id ? SW_SHOWNA : SW_HIDE);
    }
    if (const auto* tab = tabs_.Find(id)) {
      shell_.SetSelectedTab(tabs_.IndexOf(id));
      shell_.SetAddress(tab->address);
      shell_.SetStatus(tab->title);
      shell_.SetHistory(tab->can_go_back, tab->can_go_forward);
      shell_.SetLoading(tab->loading);
    }
    if (focus_content) {
      if (const auto browser = ActiveBrowser()) browser->GetHost()->SetFocus(true);
    }
  }

  NativeShell shell_;
  TabManager tabs_;
  std::map<int, BrowserEntry> browsers_;
  HWND creating_parent_ = nullptr;
  bool shutting_down_ = false;
  IMPLEMENT_REFCOUNTING(CefHost);
};

class PrototypeApp final : public CefApp, public CefBrowserProcessHandler {
 public:
  explicit PrototypeApp(HINSTANCE instance) : instance_(instance) {}

  bool Started() const { return started_; }

  CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override { return this; }

  void OnBeforeCommandLineProcessing(const CefString& process_type,
                                     CefRefPtr<CefCommandLine> command_line) override {
    if (process_type.empty()) {
      command_line->AppendSwitch("site-per-process");
      auto features = command_line->GetSwitchValue("enable-features").ToString();
      if (!features.empty()) features += ",";
      command_line->AppendSwitchWithValue("enable-features", features + "NetworkServiceSandbox");
    }
  }

  void OnContextInitialized() override {
    host_ = new CefHost();
    started_ = CefRegisterSchemeHandlerFactory("https", "nort.invalid", new StartPageFactory()) &&
               host_->Start(instance_);
    if (!started_) CefQuitMessageLoop();
  }

 private:
  HINSTANCE instance_;
  CefRefPtr<CefHost> host_;
  bool started_ = false;
  IMPLEMENT_REFCOUNTING(PrototypeApp);
};
}  // namespace

CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE instance, LPWSTR, int, void* sandbox_info,
                                    cef_version_info_t*) {
  if (!sandbox_info) return 1;

  const CefMainArgs args(instance);
  const int subprocess_result = CefExecuteProcess(args, nullptr, sandbox_info);
  if (subprocess_result >= 0) return subprocess_result;

  TemporaryProfile profile;
  if (const DWORD error = profile.Create()) {
    profile.Report("profile creation", error);
    return 1;
  }

  const auto clean = [&profile] {
    const DWORD error = profile.Clean();
    if (!error) return;
    if (error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION) {
      if (const DWORD launch_error = profile.Defer()) {
        profile.Report("profile cleaner startup", launch_error);
      } else {
        profile.Report("profile cleanup deferred", error, false);
        return;
      }
    }
    profile.Report("profile cleanup", error);
  };

  CefSettings settings;
  settings.command_line_args_disabled = true;
  CefString(&settings.root_cache_path) = profile.Path().wstring();
  // Chromium's file logger can outlive CefShutdown. Keep it out of the
  // profile deletion path. NORT records startup and cleanup failures itself.
  settings.log_severity = LOGSEVERITY_DISABLE;
  CefRefPtr<PrototypeApp> app = new PrototypeApp(instance);
  if (!CefInitialize(args, settings, app, sandbox_info)) {
    const int exit_code = CefGetExitCode();
    app = nullptr;
    if (exit_code) profile.Report("CEF initialization", static_cast<DWORD>(exit_code));
    clean();
    return exit_code;
  }

  CefRunMessageLoop();
  const bool started = app->Started();
  app = nullptr;
  CefShutdown();
  if (!started) profile.Report("window startup", ERROR_GEN_FAILURE);
  clean();
  return started ? 0 : 1;
}
