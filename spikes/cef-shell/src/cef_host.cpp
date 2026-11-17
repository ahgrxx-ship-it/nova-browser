#include "native_shell.h"
#include "temporary_profile.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cwctype>
#include <string>

#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_parser.h"
#include "include/cef_sandbox_win.h"

extern "C" bool nort_navigation_input_valid(const std::uint8_t* data, std::size_t length);

namespace {
constexpr char kStartPage[] = "https://example.com/";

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
                      public CefRequestHandler,
                      public CefDownloadHandler {
 public:
  CefHost() : shell_(*this) {}

  bool Start(HINSTANCE instance) {
    if (!shell_.Create(instance)) return false;
    CefWindowInfo window;
    const auto bounds = shell_.ContentBounds();
    window.SetAsChild(shell_.Window(), CefRect(0, bounds.top, bounds.right,
                                             bounds.bottom - bounds.top));
    window.runtime_style = CEF_RUNTIME_STYLE_ALLOY;
    if (!CefBrowserHost::CreateBrowserSync(window, this, kStartPage,
                                           CefBrowserSettings(), nullptr, nullptr)) {
      shell_.Destroy();
      return false;
    }
    ShowWindow(shell_.Window(), SW_SHOWNORMAL);
    return true;
  }

  void Navigate(const std::wstring& address) override {
    if (!browser_) return;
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
    browser_->GetMainFrame()->LoadURL(CefString(&parts.spec));
  }

  void Back() override {
    if (browser_ && browser_->CanGoBack()) browser_->GoBack();
  }

  void Forward() override {
    if (browser_ && browser_->CanGoForward()) browser_->GoForward();
  }

  void Reload() override {
    if (browser_) browser_->Reload();
  }

  void Resize(const RECT& bounds) override {
    if (!browser_) return;
    if (const auto window = browser_->GetHost()->GetWindowHandle()) {
      MoveWindow(window, 0, bounds.top, bounds.right, bounds.bottom - bounds.top, TRUE);
    }
  }

  bool CanClose() override {
    return !browser_ || browser_->GetHost()->TryCloseBrowser();
  }

  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
  CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }

  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override {
    browser_ = browser;
    Resize(shell_.ContentBounds());
  }

  void OnBeforeClose(CefRefPtr<CefBrowser>) override {
    browser_ = nullptr;
    CefQuitMessageLoop();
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
    if (!frame->IsMain()) return false;
    CefURLParts parts;
    return !CefParseURL(request->GetURL(), parts) ||
           (!IsWebUrl(parts) && !IsDiagnosticUrl(parts));
  }

  void OnAddressChange(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame,
                       const CefString& url) override {
    if (frame->IsMain()) shell_.SetAddress(url.ToWString());
  }

  void OnTitleChange(CefRefPtr<CefBrowser>, const CefString& title) override {
    shell_.SetStatus(title.ToWString());
  }

  void OnLoadingStateChange(CefRefPtr<CefBrowser>, bool, bool can_go_back,
                            bool can_go_forward) override {
    shell_.SetHistory(can_go_back, can_go_forward);
  }

  void OnLoadError(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame, ErrorCode error,
                   const CefString& error_text, const CefString&) override {
    if (frame->IsMain() && error != ERR_ABORTED) {
      shell_.SetStatus(L"Navigation failed: " + error_text.ToWString());
    }
  }

 private:
  NativeShell shell_;
  CefRefPtr<CefBrowser> browser_;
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
    CefRefPtr<CefHost> host = new CefHost();
    started_ = host->Start(instance_);
    if (!started_) CefQuitMessageLoop();
  }

 private:
  HINSTANCE instance_;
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
