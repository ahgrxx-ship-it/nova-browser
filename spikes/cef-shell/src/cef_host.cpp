#include "native_shell.h"
#include "library_panel.h"
#include "main_menu.h"
#include "site_icons.h"
#include "browser_data.h"
#include "download_manager.h"
#include "extension_folders.h"
#include "feather_engine.h"
#include "folder_picker.h"
#include "privacy_panel.h"
#include "profiles.h"
#include "package_access.h"
#include "bookmark_import.h"
#include "tab_manager.h"
#include "text_prompt.h"
#include "new_tab_html.h"
#include "temporary_profile.h"
#include "trace_probe.h"
#include "cef_page_commands.h"
#include "find_bar.h"
#include "host_key.h"
#include "internal_navigation.h"
#include "permission_policy.h"
#include "session_shape.h"
#include "zoom_cache.h"
#include "link_menu.h"
#include "link_context_menu.h"

#include <shellapi.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cwctype>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_task_manager.h"
#include "include/cef_parser.h"
#include "include/cef_sandbox_win.h"
#include "include/cef_scheme.h"
#include "include/wrapper/cef_stream_resource_handler.h"

extern "C" std::uint32_t nort_feather_manual_block(std::uint32_t,std::uint64_t);
extern "C" bool nort_persistent_url_valid(const std::uint8_t*, std::size_t);
extern "C" bool nort_feather_restore_deferred(std::size_t, std::size_t, std::size_t);

extern "C" bool nort_navigation_input_valid(const std::uint8_t* data, std::size_t length);
extern "C" std::size_t nort_omnibox_resolve(const std::uint8_t*, std::size_t, bool, std::uint8_t*, std::size_t);

namespace {
bool UseChromeRuntime() {
  static const bool enabled=[] {
    wchar_t connected[2]{};
    if (GetEnvironmentVariableW(L"NORT_CONNECTED", connected, 2) == 1 && connected[0] == L'1') return true;
    wchar_t mode[2]{};
    return GetEnvironmentVariableW(L"NORT_EXPERIMENTAL_CHROME_STYLE",mode,2)==1 && mode[0]==L'1' &&
           GetEnvironmentVariableW(L"NORT_TEST_STORAGE_ROOT",nullptr,0)>1;
  }();
  return enabled;
}
constexpr char kStartPage[] = "https://nort.invalid/";

class StartPageFactory final : public CefSchemeHandlerFactory {
 public:
  CefRefPtr<CefResourceHandler> Create(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame,
                                       const CefString&, CefRefPtr<CefRequest> request) override {
    // CEF normally canonicalizes the trailing slash, but a restored session or
    // an external link may keep the bare origin; both must render Home.
    const auto main_url = request->GetURL();
    const bool home_url = main_url == kStartPage || main_url == "https://nort.invalid";
    const bool allowed = frame && frame->IsMain() &&
        request->GetResourceType() == RT_MAIN_FRAME &&
        request->GetMethod() == "GET" && home_url;
    static char not_found[] = "Not found";
    const bool script = frame && frame->IsMain() && request->GetMethod() == "GET" &&
        request->GetResourceType() == RT_SCRIPT && request->GetURL() == "https://nort.invalid/home.js";
    const bool google = UseGoogleSearch();
    const bool es = NortSpanish();
    char* home = es ? (google ? kEsGoogleTabHtml : kEsTabHtml) : (google ? kGoogleTabHtml : kNewTabHtml);
    char* body = allowed ? home : (script ? kHomeScript : not_found);
    CefResponse::HeaderMap headers;
    headers.emplace("Content-Security-Policy",
        "default-src 'none'; script-src 'self'; style-src 'unsafe-inline'; "
        "img-src 'self' data:; "
        "form-action https://duckduckgo.com https://www.google.com; frame-ancestors 'none'; base-uri 'none'");
    headers.emplace("Referrer-Policy", "no-referrer");
    headers.emplace("X-Content-Type-Options", "nosniff");
    headers.emplace("Cache-Control", "no-store");
    headers.emplace("Cross-Origin-Resource-Policy", "same-origin");
    return new CefStreamResourceHandler(allowed || script ? 200 : 404, allowed || script ? "OK" : "Not Found",
        allowed ? "text/html" : (script ? "text/javascript" : "text/plain"), std::move(headers),
        CefStreamReader::CreateForData(body, std::char_traits<char>::length(body)));
  }
  IMPLEMENT_REFCOUNTING(StartPageFactory);
};

bool IsDiagnosticUrl(const CefURLParts& parts) {
  return CefString(&parts.username).empty() && CefString(&parts.password).empty() &&
      CefString(&parts.port).empty() && nort::atlas::InternalPageAllowed(
          CefString(&parts.scheme).ToString(), CefString(&parts.host).ToString(),
          CefString(&parts.path).ToString(), CefString(&parts.query).ToString(),
          UseChromeRuntime());
}

bool IsProbeExtensionUrl(const CefURLParts& parts) {
  if(!UseChromeRuntime() || CefString(&parts.scheme)!="chrome-extension")return false;
  const auto id=CefString(&parts.host).ToString();
  return id.size()==32 && std::all_of(id.begin(),id.end(),[](char c){return c>='a' && c<='p';});
}

bool IsWebUrl(const CefURLParts& parts) {
  const auto scheme = CefString(&parts.scheme);
  return (scheme == "https" || scheme == "http") &&
         !CefString(&parts.host).empty() &&
         CefString(&parts.username).empty() && CefString(&parts.password).empty();
}

NativeShell::Transport VisibleTransport(CefRefPtr<CefBrowser> browser) {
  using Transport = NativeShell::Transport;
  if (!browser || browser->IsLoading()) return Transport::Unknown;
  const auto entry = browser->GetHost()->GetVisibleNavigationEntry();
  const auto frame = browser->GetMainFrame();
  if (!entry || !entry->IsValid() || !frame || entry->GetURL() != frame->GetURL())
    return Transport::Unknown;
  CefURLParts parts;
  if (!CefParseURL(entry->GetURL(), parts) || !IsWebUrl(parts) ||
      CefString(&parts.host) == "nort.invalid") return Transport::Unknown;
  if (CefString(&parts.scheme) == "http") return Transport::Http;
  const auto ssl = entry->GetSSLStatus();
  return ssl && ssl->IsSecureConnection() && ssl->GetCertStatus() == CERT_STATUS_NONE &&
      ssl->GetContentStatus() == SSL_CONTENT_NORMAL_CONTENT ? Transport::Https : Transport::Unknown;
}

std::string SavedUrl(const CefString& url) {
  CefURLParts parts;
  if (!CefParseURL(url, parts) || !IsWebUrl(parts) ||
      CefString(&parts.host) == "nort.invalid") return {};
  auto result = url.ToString();
  return nort_persistent_url_valid(reinterpret_cast<const std::uint8_t*>(result.data()),result.size())
      ? result : std::string();
}

std::int64_t RowId(const CefString& id) {
  const auto value = id.ToString();
  std::int64_t result = 0;
  const auto parsed = std::from_chars(value.data(), value.data() + value.size(), result);
  return parsed.ec == std::errc() && parsed.ptr == value.data() + value.size() ? result : 0;
}

std::wstring MenuLabel(std::wstring label) {
  if (label.size() > 66) {
    label.resize(66);
    if (label.back() >= 0xd800 && label.back() <= 0xdbff) label.pop_back();
    label += L"\u2026";
  }
  for (std::size_t index = 0; (index = label.find(L'&', index)) != std::wstring::npos; index += 2) {
    label.insert(index, 1, L'&');
  }
  return label;
}

class PrototypeApp;
// The application object is the one place that can build a window: it holds the
// instance handle and the browser process handler.
extern PrototypeApp* g_app;

class CefHost final : public BrowserCommands,
                      public CefClient,
                      public CefLifeSpanHandler,
                      public CefDisplayHandler,
                      public CefLoadHandler,
                      public CefKeyboardHandler,
                      public CefFindHandler,
                      public CefJSDialogHandler,
                      public CefRequestHandler,
                      public CefDownloadHandler,
                      public CefContextMenuHandler,
                      public CefDragHandler,
                      public CefPermissionHandler {
 public:
  CefHost() : shell_(*this) { windows_.push_back(this); }
  // One window closing never takes the process down while another one still
  // shows a page: the browser process quits when the registry empties.
  ~CefHost() { std::erase(windows_, this); }

  std::wstring start_probe_;
  bool Start(HINSTANCE instance) {
    if (!shell_.Create(instance)) { start_probe_ = L"shell-create"; return false; }
    data_.Start(shell_.Window());
    feather_.Start(shell_.Window());
    if (!CreateTab(kStartPage)) {
      start_probe_ = L"create-tab";
      shell_.Destroy();
      return false;
    }
    start_probe_ = L"";
    ShowWindow(shell_.Window(), SW_SHOWNORMAL);
    if (WelcomeRestorePreference(restore_on_start_) &&
        !data_.Send(BrowserData::Op::SetRestore, {}, {}, restore_on_start_ ? 1 : 2)) StorageError();
    startup_session_request_ = data_.Send(BrowserData::Op::StartupSession);
    if (!startup_session_request_) StorageError();
    if (ImportAtStartup()) ChooseBookmarkFile(shell_.Window(),data_);
    return true;
  }

  void OpenExternal(const std::wstring& address, bool new_tab, bool foreground = true) {
    if (shutting_down_) return;
    if (address.empty()) return;
    CefURLParts parts;
    const CefString raw(address);
    const auto utf8 = raw.ToString();
    if (!nort_navigation_input_valid(reinterpret_cast<const std::uint8_t*>(utf8.data()),utf8.size()) ||
        !CefParseURL(raw,parts) || !IsWebUrl(parts) || CefString(&parts.host)=="nort.invalid") return;
    if (foreground) {
      ShowWindow(shell_.Window(), IsIconic(shell_.Window()) ? SW_RESTORE : SW_SHOW);
      SetForegroundWindow(shell_.Window());
    }
    const int previous = tabs_.ActiveId();
    if (new_tab && !CreateTab(raw)) return;
    if (new_tab && !foreground && tabs_.Select(previous)) RefreshActive(false);
    if (!new_tab) {
      external_launch_ = true;
      Navigate(address);
    }
  }

  void ToggleFavorite() override {
    const auto* tab = tabs_.Find(tabs_.ActiveId());
    if (!tab) return;
    const CefString address(tab->address);
    const auto url = SavedUrl(address);
    if (url.empty() || favorite_request_ == 0) return;
    const auto title = url == address.ToString() ? CefString(tab->title).ToString() : url;
    favorite_request_ = data_.Send(BrowserData::Op::Toggle, url, title);
    shell_.SetFavorite(false, false);
    if (!favorite_request_) { favorite_lookup_current_ = false; StorageError(); }
  }

  void OpenFavorites() override {
    library_.Show(shell_.Window(), false, [this](std::wstring url) { Navigate(url); },
                  [this] { CheckFavorite(true); });
  }

  void OpenHistory() override {
    library_.Show(shell_.Window(), true, [this](std::wstring url) { Navigate(url); },
                  [this] { CheckFavorite(true); });
  }

  void OpenDownloads() override { downloads_.Show(); }

  std::wstring ActiveHost() const {
    const auto* tab = tabs_.Find(tabs_.ActiveId());
    if (!tab) return {};
    CefURLParts parts;
    if (!CefParseURL(tab->address, parts)) return {};
    return NormalizedHostKey(CefString(&parts.host).ToWString());
  }

  void OpenPrivacy() {
    privacy_.Show(shell_.Window(), ActiveHost(), [] {});
  }

  std::wstring OriginHost(const CefString& origin) const {
    CefURLParts parts;
    if (!CefParseURL(origin, parts)) return {};
    // The policy stores privacy rows under this exact key, so a raw CEF host
    // ("Example.com.", "[::1]") would otherwise miss the saved decision.
    return NormalizedHostKey(CefString(&parts.host).ToWString());
  }

  void SavePermission(const std::wstring& host, int kind, int value) {
    if (!data_.Send(BrowserData::Op::PrivacySet,
        CefString(host).ToString(), std::to_string(value), kind)) StorageError();
  }

  bool AskPermission(const std::wstring& host, const std::wstring& what) {
    const std::wstring text = host + NortText(L" wants to use ", L" quiere usar ") + what +
        NortText(L".\n\nAllow it? NORT remembers this answer in Privacy and storage.",
                 L".\n\n\u00bfPermitirlo? NORT recordar\u00e1 esta respuesta en Privacidad y almacenamiento.");
    return MessageBoxW(shell_.Window(), text.c_str(),
        NortText(L"NORT \u00b7 Site permission", L"NORT \u00b7 Permiso del sitio"),
        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
  }

  void ShowFeather() {
    feather_.Show([this] {
      unsigned render_tasks = 0;
      bool tasks_available = false;
      if (const auto tasks = CefTaskManager::GetTaskManager()) {
        CefTaskManager::TaskIdList ids;
        if (tasks->GetTaskIdsList(ids) && !ids.empty()) {
          tasks_available = true;
          for (const auto id : ids) {
            CefTaskInfo info;
            if (tasks->GetTaskInfo(id, info) && info.type == CEF_TASK_TYPE_RENDERER) ++render_tasks;
          }
        }
      }
      return std::wstring(NortText(L"Tabs: ", L"Pestañas: ")) + std::to_wstring(tabs_.Tabs().size()) +
        NortText(L" · Pending: ", L" · Pendientes: ") + std::to_wstring(tabs_.PendingCount()) +
        NortText(L" · Optimized: ", L" · Optimizadas: ") + std::to_wstring(std::count_if(tabs_.Tabs().begin(), tabs_.Tabs().end(), [](const auto& t) { return t.pending && t.optimized; })) +
        NortText(L" · Protected loaded: ", L" · Cargadas protegidas: ") + std::to_wstring(tabs_.Tabs().size() - tabs_.PendingCount()) +
        NortText(L" · CEF renderer tasks: ", L" · Tareas renderer CEF: ") + (tasks_available ? std::to_wstring(render_tasks) : L"—");
    }, [this] { return TabLifecycleRows(); }, [this](int id) { return OptimizeTab(id); });
  }

  void OpenSettings() override {
    if (!shell_.SettingsEnabled()) return;
    if (ShowNortSettings(shell_.Window(), restore_on_start_) &&
        !data_.Send(BrowserData::Op::SetRestore, {}, {}, restore_on_start_ ? 1 : 2)) StorageError();
    if (ConsumeDownloadSettingsRequest()) downloads_.ChooseFolder();
    if (ConsumeFeatherSettingsRequest()) ShowFeather();
    if (NortRestartRequested()) CloseWindow();
  }

  void OpenLibrary() override {
    // The panel runs a nested message loop, so a second shortcut or click must
    // not open another instance on top of the current one.
    if (nort_menu_open_) return;
    nort_menu_open_ = true;
    struct MenuGuard {
      bool& open;
      ~MenuGuard() { open = false; }
    } guard{nort_menu_open_};
    const auto* menu_tab = tabs_.Find(tabs_.ActiveId());
    std::vector<std::wstring> workspace_names;
    for (const auto& workspace : tabs_.Workspaces()) workspace_names.push_back(workspace.name);
    const auto selected = ShowNortMenu(shell_.Window(), restored_previous_, restore_on_start_,UseChromeRuntime(),
        tabs_.ClosedCount() > 0, menu_tab && menu_tab->pinned, menu_tab && menu_tab->muted,
        workspace_names, tabs_.ClosedWorkspaceCount() > 0, ExtensionFolders());
    if(selected==9 && UseChromeRuntime()){Navigate(L"chrome://extensions/");return;}
    if (selected == 10) { ReopenClosedTab(); return; }
    if (selected == 11) { DuplicateTab(); return; }
    if (selected == 12) { TogglePinnedTab(); return; }
    if (selected == 13) { ToggleMuteTab(); return; }
    if (selected == 14) { SaveWorkspace(); return; }
    if (selected == 28) { RestoreWorkspace(); return; }
    if (selected == 60) { AddExtensionFolder(); return; }
    if (selected >= 61 && selected < 61 + static_cast<int>(nort::extensions::kFolderLimit)) {
      RemoveExtensionFolder(static_cast<std::size_t>(selected - 61));
      return;
    }
    if (selected == 15) { SearchTabs(); return; }
    if (selected == 16) { CommandCenter(); return; }
    if (selected == 40) { ShowFeather(); return; }
    if (selected == 41) { OpenPrivacy(); return; }
    if (selected == 18) { OpenHome(); return; }
    if (selected == 19) { AboutNort(); return; }
    if (selected == 30) { ZoomIn(); return; }
    if (selected == 31) { ZoomOut(); return; }
    if (selected == 32) { ZoomReset(); return; }
    if (selected >= 20 && selected < 20 + static_cast<int>(std::min<std::size_t>(3, workspace_names.size()))) {
      OpenWorkspace(workspace_names[static_cast<std::size_t>(selected - 20)]);
      return;
    }
    if (selected == 7) OpenSettings();
    if (selected == 8) OpenDownloads();
    if (selected == 6) ChooseBookmarkFile(shell_.Window(), data_);
    if (selected == 5) {
      ChooseNextProfile(shell_.Window());
      if (NortRestartRequested()) CloseWindow();
    }
    if (selected == 1 || selected == 2) library_.Show(shell_.Window(), selected == 2,
        [this](std::wstring url) { Navigate(url); }, [this] { CheckFavorite(true); });
    if (selected == 3 && !restored_previous_) {
      previous_session_request_ = data_.Send(BrowserData::Op::PreviousSession);
      if (!previous_session_request_) StorageError();
    }
    if (selected == 4) {
      restore_on_start_ = !restore_on_start_;
      if (!data_.Send(BrowserData::Op::SetRestore, {}, {}, restore_on_start_ ? 1 : 2)) StorageError();
    }
    // M0085 monochrome menu: additive rows that reuse existing commands.
    if (selected == 50) { NewTab(); return; }
    if (selected == 51) { NewWindow(); return; }
    if (selected == 52) { CloseWindow(); return; }
  }

  void StorageReply() override {
    while (const auto reply = data_.Poll()) {
      const auto serial = static_cast<std::uint32_t>(reply->GetInt("serial"));
      if (reply->HasKey("suggestion")) {
        if (serial == suggestion_request_) {
          suggestion_request_=0;
          if(suggestion_pending_) {
            suggestion_pending_=false;
            const auto query=std::move(pending_suggestion_query_);
            SuggestAddress(query);
            continue;
          }
          std::vector<NativeShell::Suggestion> items;
          const auto rows=reply->GetBool("ok") ? reply->GetList("rows") : nullptr;
          if(rows)for(std::size_t i=0;i<std::min<std::size_t>(8,rows->GetSize());++i) {
            const auto row=rows->GetDictionary(i);
            if(row && row->GetType("url")==VTYPE_STRING && row->GetType("title")==VTYPE_STRING)
              items.push_back({row->GetString("title").ToWString(),row->GetString("url").ToWString()});
          }
          shell_.SetSuggestions(suggestion_query_,std::move(items));
        }
        continue;
      }
      if (const auto pending = pending_permission_lookups_.find(serial);
          pending != pending_permission_lookups_.end()) {
        // Keep shared cancellation state alive across the native prompt's nested loop.
        const auto lookup = pending->second;
        ResolvePermissionLookup(*lookup, reply);
        pending_permission_lookups_.erase(serial);
        continue;
      }
      if (serial == palette_history_request_ || serial == palette_bookmarks_request_) {
        const bool history = serial == palette_history_request_;
        if (history) palette_history_request_ = 0;
        else palette_bookmarks_request_ = 0;
        auto& target = history ? palette_history_ : palette_bookmarks_;
        target.clear();
        if (const auto rows = reply->GetBool("ok") ? reply->GetList("rows") : nullptr) {
          for (std::size_t i = 0; i < std::min<std::size_t>(12, rows->GetSize()); ++i) {
            const auto row = rows->GetDictionary(i);
            if (!row) continue;
            const auto url = row->GetString("url").ToWString();
            if (url.empty()) continue;
            auto title = row->GetString("title").ToWString();
            if (title.empty()) title = url;
            target.push_back({std::move(title), url});
          }
        }
        if (tab_search_.Visible()) tab_search_.Reload();
        continue;
      }
      if (reply->HasKey("zoom")) { HandleZoomReply(reply); continue; }
      if (privacy_.Reply(serial, reply)) continue;
      if (feather_.Reply(serial, reply)) continue;
      if (library_.Reply(serial, reply)) continue;
      if (reply->HasKey("download_key")) { downloads_.Reply(reply); continue; }
      if (!reply->GetBool("ok")) {
        if (serial == favorite_request_) favorite_lookup_current_ = false;
        StorageError();
        continue;
      }
      if (reply->HasKey("preview")) {
        ReviewBookmarkImport(shell_.Window(), data_, static_cast<int>(serial), reply->GetDictionary("preview"));
        continue;
      }
      if (reply->HasKey("added")) {
        const auto result = std::to_wstring(reply->GetInt("added")) + NortText(L" imported, ", L" importados, ") +
          std::to_wstring(reply->GetInt("skipped")) + NortText(L" skipped.", L" omitidos.");
        MessageBoxW(shell_.Window(),result.c_str(),NortText(L"NORT favorites",L"Favoritos de NORT"),MB_OK);
        CheckFavorite(true);
        continue;
      }
      if (serial == startup_session_request_ || serial == previous_session_request_) {
        const bool startup = serial == startup_session_request_;
        if (startup) {
          restore_on_start_ = reply->GetBool("restore");
        }
        const auto value = reply->GetValue("session");
        if (value && value->GetType() == VTYPE_DICTIONARY && (!startup || restore_on_start_)) {
          RestoreSession(value->GetDictionary(), startup);
        }
        session_ready_ = true;
        if (startup) shell_.EnableSettings();
        SaveSession();
        // Bounded growth: the storage worker prunes/compacts at most weekly, so
        // the UI thread never waits for maintenance work.
        data_.Send(BrowserData::Op::MaintenanceAuto);
      } else if (serial == favorite_request_) {
        shell_.SetFavorite(true, reply->GetBool("saved"));
      } else if (serial == library_request_) {
        library_request_ = 0;
        const auto rows = reply->GetList("rows");
        if (rows && GetForegroundWindow() == shell_.Window()) ShowEntries(rows);
      }
    }
    downloads_.RetryFinalizations();
  }

  void SuggestAddress(const std::wstring& query) override {
    if(suggestion_request_) {
      pending_suggestion_query_=query;suggestion_pending_=true;
      return;
    }
    suggestion_query_=query;
    suggestion_request_=data_.Send(BrowserData::Op::Suggest,CefString(query).ToString());
    if(!suggestion_request_)shell_.SetSuggestions(query,{});
  }

  void NewTab() override {
    if (shutting_down_) return;
    if (CreateTab(kStartPage)) {
      shell_.FocusAddress();
    } else {
      shell_.SetStatus(NortText(L"Could not open a tab", L"No se pudo abrir una pesta\u00f1a"));
    }
  }

  void CloseActiveTab() override {
    if (shutting_down_) return;
    if (tabs_.Tabs().size() == 1) { CloseWindow(); return; }
    CloseBrowserTab(tabs_.ActiveId());
  }

  void CloseTab(int id) override {
    if (shutting_down_ || !tabs_.Find(id)) return;
    if (tabs_.Tabs().size() == 1) { CloseWindow(); return; }
    CloseBrowserTab(id);
  }

  void SelectTab(int id) override {
    if (shutting_down_) return;
    const auto* tab = tabs_.Find(id);
    if (!tab) return;
    if (tabs_.Select(id) || tab->pending) RefreshActive(true);
  }

  // Right-click on the native tab strip. The manager owns every decision so
  // the menu stays a thin projection of the single tab model.
  void ShowTabMenu(int id, POINT screen) override {
    if (shutting_down_) return;
    const auto* tab = tabs_.Find(id);
    if (!tab) return;
    if (tabs_.ActiveId() != id) { tabs_.Select(id); RefreshActive(false); }
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    const bool grouped = tab->group > 0;
    AppendMenuW(menu, MF_STRING | (tabs_.ClosedCount() ? 0u : MF_GRAYED), 1,
                NortText(L"Reopen closed tab", L"Reabrir pesta\u00f1a cerrada"));
    AppendMenuW(menu, MF_STRING, 2, NortText(L"Duplicate tab", L"Duplicar pesta\u00f1a"));
    AppendMenuW(menu, MF_STRING, 3,
                tab->pinned ? NortText(L"Unpin tab", L"Desfijar pesta\u00f1a")
                            : NortText(L"Pin tab", L"Fijar pesta\u00f1a"));
    AppendMenuW(menu, MF_STRING, 4,
                tab->muted ? NortText(L"Unmute tab", L"Activar sonido")
                           : NortText(L"Mute tab", L"Silenciar pesta\u00f1a"));
    if (grouped) {
      const auto* group = tabs_.FindGroup(tab->group);
      AppendMenuW(menu, MF_STRING, 9,
                  group && group->collapsed
                      ? NortText(L"Expand group", L"Desplegar grupo")
                      : NortText(L"Collapse group", L"Plegar grupo"));
      AppendMenuW(menu, MF_STRING, 11, NortText(L"Rename group\u2026", L"Renombrar grupo\u2026"));
      AppendMenuW(menu, MF_STRING, 10, NortText(L"Delete group", L"Borrar grupo"));
      AppendMenuW(menu, MF_STRING, 7, NortText(L"Remove from group", L"Quitar del grupo"));
    } else
      AppendMenuW(menu, MF_STRING, 6, NortText(L"New group from tab", L"Nuevo grupo con esta pesta\u00f1a"));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (tabs_.UndoCount() ? 0u : MF_GRAYED), 8,
                NortText(L"Undo", L"Deshacer"));
    AppendMenuW(menu, MF_STRING, 5, NortText(L"Close tab", L"Cerrar pesta\u00f1a"));
    // M0071 GENESIS: the platform's usual batch close actions. They resolve
    // their own targets in TabManager order, never from strip positions.
    const auto ids = tabs_.Tabs();
    const auto at = std::find_if(ids.begin(), ids.end(), [id](const auto& row) { return row.id == id; });
    const bool has_right = at != ids.end() && std::next(at) != ids.end();
    AppendMenuW(menu, MF_STRING | (ids.size() > 1 ? 0u : MF_GRAYED), 12,
                NortText(L"Close other tabs", L"Cerrar las dem\u00e1s pesta\u00f1as"));
    AppendMenuW(menu, MF_STRING | (has_right ? 0u : MF_GRAYED), 13,
                NortText(L"Close tabs to the right", L"Cerrar las pesta\u00f1as a la derecha"));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 14, NortText(L"Move tab to new window", L"Mover pesta\u00f1a a ventana nueva"));
    const UINT chosen = TrackPopupMenu(menu,
        TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, screen.x, screen.y, 0,
        shell_.Window(), nullptr);
    DestroyMenu(menu);
    switch (chosen) {
      case 1: ReopenClosedTab(); break;
      case 2: DuplicateTab(); break;
      case 3: TogglePinnedTab(); break;
      case 4: ToggleMuteTab(); break;
      case 5: CloseBrowserTab(id); break;
      case 6: {
        const int group = tabs_.CreateGroup(tab->title.substr(0, 32), id % 9);
        if (group > 0 && tabs_.AssignGroup(id, group)) {
          RefreshTabs();
          SaveSession();
          shell_.SetStatus(NortText(L"Group created", L"Grupo creado"));
        } else {
          shell_.SetStatus(NortText(L"Group limit reached", L"L\u00edmite de grupos alcanzado"));
        }
        break;
      }
      case 7:
        if (tabs_.AssignGroup(id, 0)) {
          RefreshTabs();
          SaveSession();
        }
        break;
      case 8:
        if (tabs_.Undo()) RefreshTabs();
        break;
      case 12:
        CloseOtherTabs(id);
        break;
      case 13:
        CloseTabsToRight(id);
        break;
      case 14:
        DetachTab(id);
        break;
      case 9: {
        const auto* group = tabs_.FindGroup(tab->group);
        if (!group) break;
        if (!tabs_.SetGroupCollapsed(group->id, !group->collapsed)) break;
        RefreshTabs();
        SaveSession();
        shell_.SetStatus(group->collapsed
            ? NortText(L"Group expanded", L"Grupo desplegado")
            : NortText(L"Group collapsed", L"Grupo plegado"));
        break;
      }
      case 10: {
        // Deleting a group never closes its tabs: they return ungrouped.
        const int group = tabs_.GroupOf(id);
        if (group <= 0 || !tabs_.RemoveGroup(group)) break;
        RefreshTabs();
        SaveSession();
        shell_.SetStatus(NortText(L"Group deleted, tabs kept", L"Grupo borrado, pesta\u00f1as conservadas"));
        break;
      }
      case 11: {
        const auto* group = tabs_.FindGroup(tab->group);
        if (!group) break;
        const auto name = PromptText(shell_.Window(),
            NortText(L"NORT \u00b7 Rename group", L"NORT \u00b7 Renombrar grupo"),
            NortText(L"Group name", L"Nombre del grupo"), group->name,
            TabManager::kMaxNameLength);
        if (!name || *name == group->name) break;
        if (!tabs_.RenameGroup(group->id, *name)) {
          shell_.SetStatus(NortText(L"That group name is already in use",
                                   L"Ese nombre de grupo ya existe"));
          break;
        }
        RefreshTabs();
        SaveSession();
        break;
      }
      default: break;
    }
  }

  void CycleTab(bool backwards) override {
    if (!shutting_down_ && tabs_.Cycle(backwards)) RefreshActive(true);
  }

  void ReopenClosedTab() override {
    if (shutting_down_) return;
    if (!tabs_.ReopenClosed(next_pending_id_)) {
      shell_.SetStatus(NortText(L"No closed tab to reopen", L"No hay pesta\u00f1as cerradas"));
      return;
    }
    ++next_pending_id_;
    RefreshTabs();  // Materializes the restored tab as the active pending tab.
  }

  void CommandCenter() override {
    if (shutting_down_) return;
    // Recent history and favorites answer asynchronously; the palette opens
    // immediately and reloads when each serial arrives.
    palette_history_.clear();
    palette_bookmarks_.clear();
    palette_history_request_ = data_.Send(BrowserData::Op::History, {}, {}, BrowserData::kFirstPage);
    palette_bookmarks_request_ = data_.Send(BrowserData::Op::Bookmarks, {}, {}, BrowserData::kFirstPage);
    tab_search_.Show(shell_.Window(),
        [this](const std::wstring& query) { return PaletteRows(query); },
        [this](int id) { RunPaletteItem(id); });
  }

  void SearchTabs() override {
    if (shutting_down_) return;
    tab_search_.Show(shell_.Window(),
        [this](const std::wstring& query) {
          std::vector<TabSearchRow> rows;
          for (const int id : tabs_.Search(query)) {
            const auto* tab = tabs_.Find(id);
            if (!tab) continue;
            rows.push_back(TabSearchRow{id, tabs_.IndexOf(id), tab->title, tab->address});
          }
          return rows;
        },
        [this](int id) {
          if (!tabs_.Find(id)) return;
          tabs_.Select(id);
          RefreshActive(true);
        });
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

  void FinishShellDestroy() {
    shell_.Destroy();
    if (windows_.size() <= 1) CefQuitMessageLoop();
  }

  void RestoreIdle() override {
    // Never start speculative CEF work over typing, user navigation, a close,
    // another creation or uncertain/constrained memory. Selection still loads
    // a requested tab immediately through RefreshActive.
    if (shutting_down_ || !restored_previous_ || !session_ready_ || !initial_home_ready_ ||
        external_launch_ || creating_parent_ || shell_.AddressEditing() || !tabs_.PendingCount() ||
        !feather_.BackgroundRestoreReady()) return;
    std::vector<int> preferred;
    for (const auto& tab : tabs_.Tabs()) if (tab.pending && !tab.optimized) {
      CefURLParts parts;
      if (CefParseURL(tab.address, parts) && feather_.Excluded(CefString(&parts.host).ToWString()))
        preferred.push_back(tab.id);
    }
    const int id = tabs_.NextPendingRestore(preferred, !restore_neighbor_started_ && feather_.WarmNeighbor());
    const auto* tab = tabs_.Find(id);
    if (!tab) return;
    const bool neighbor = std::find(preferred.begin(), preferred.end(), id) == preferred.end();
    const CefString target(tab->address.empty() ? CefString(kStartPage) : CefString(tab->address));
    if (CreateTab(target, id) && neighbor) restore_neighbor_started_ = true;
  }

  // Home is an internal scheme, so it never goes through the omnibox resolver.
  // Load the start page directly and reuse the tab that is already there.
  void OpenHome() override {
    const auto browser = ActiveBrowser();
    if (!browser) {
      // A pending tab owns no CEF browser yet; materializing it lands on Home.
      if (tabs_.Find(tabs_.ActiveId())) RefreshActive(true);
      else CreateTab(kStartPage);
      return;
    }
    const auto frame = browser->GetMainFrame();
    if (!frame) return;
    external_launch_ = true;
    if (browser->GetIdentifier() == initial_browser_id_ && !initial_home_ready_) {
      return;  // The initial Home navigation is still in flight.
    }
    frame->LoadURL(kStartPage);
  }

  void Navigate(const std::wstring& address) override {
    const auto browser = ActiveBrowser();
    if (!browser) { shell_.NavigationDiagnostic(1,initial_home_ready_,false); return; }
    const auto frame = browser->GetMainFrame();
    const bool frame_valid = frame && frame->IsValid();
    shell_.NavigationDiagnostic(2,initial_home_ready_,frame_valid);
    const auto input = CefString(address).ToString();
    std::array<std::uint8_t, 3 * 16 * 1024 + 128> resolved{};
    auto resolved_size=nort_omnibox_resolve(
        reinterpret_cast<const std::uint8_t*>(input.data()),input.size(),UseGoogleSearch(),
        resolved.data(),resolved.size());
    if(UseChromeRuntime() && (address==L"chrome://extensions" || address==L"chrome://extensions/")) {
      constexpr char manager[]="chrome://extensions/";
      std::copy_n(reinterpret_cast<const std::uint8_t*>(manager),sizeof(manager)-1,resolved.data());
      resolved_size=sizeof(manager)-1;
    }
    if (!resolved_size) {
      shell_.SetStatus(NortText(L"Enter a valid web address", L"Introduce una direcci\u00f3n web v\u00e1lida"));
      shell_.NavigationDiagnostic(3,initial_home_ready_,frame_valid);
      return;
    }
    const CefString url(std::string(reinterpret_cast<const char*>(resolved.data()),resolved_size));
    CefURLParts parts;
    if (!CefParseURL(url, parts) || (!IsWebUrl(parts) && !IsDiagnosticUrl(parts))) {
      shell_.SetStatus(NortText(L"Use an HTTP or HTTPS address", L"Usa una direcci\u00f3n HTTP o HTTPS"));
      shell_.NavigationDiagnostic(4,initial_home_ready_,frame_valid);
      return;
    }
    if (frame) {
      external_launch_ = true;
      // CEF may still have its initial local Home navigation in flight. A
      // submitted address must not race that initialization or get overwritten.
      if(browser->GetIdentifier()==initial_browser_id_ && !initial_home_ready_) {
        initial_navigation_=CefString(&parts.spec).ToWString();
        shell_.NavigationDiagnostic(5,initial_home_ready_,frame_valid);
        return;
      }
      shell_.NavigationDiagnostic(6,initial_home_ready_,frame_valid);
      frame->LoadURL(CefString(&parts.spec));
    }
  }

  void Back() override {
    if (const auto browser = ActiveBrowser(); browser && browser->CanGoBack()) browser->GoBack();
  }

  void Forward() override {
    if (const auto browser = ActiveBrowser(); browser && browser->CanGoForward()) browser->GoForward();
  }

  void FocusContent() override {
    if (const auto browser = ActiveBrowser()) browser->GetHost()->SetFocus(true);
  }

  void Reload() override {
    if (const auto* tab = tabs_.Find(tabs_.ActiveId()); tab && tab->pending) {
      RefreshActive(true);
      return;
    }
    if (const auto browser = ActiveBrowser()) browser->Reload();
  }

  void Resize(const RECT& bounds) override {
    const int height = bounds.bottom - bounds.top;
    const RECT target{0, bounds.top, bounds.right, height};
    for (auto& item : browsers_) {
      auto& entry = item.second;
      if (!entry.container) continue;
      if (entry.sized_valid && EqualRect(&entry.sized, &target)) continue;
      MoveWindow(entry.container, target.left, target.top, bounds.right, height, TRUE);
      if (const auto child = entry.browser->GetHost()->GetWindowHandle()) {
        MoveWindow(child, 0, 0, bounds.right, height, TRUE);
      }
      entry.sized = target;
      entry.sized_valid = true;
    }
  }

  void AfterTransfersClose(int id, std::function<void()> close) {
    if (downloads_.ClosePending(id)) return;
    if (!downloads_.HasTransfers(id)) { close(); return; }
    if (MessageBoxW(shell_.Window(),
        NortText(L"Cancel the pending downloads and close?", L"¿Cancelar las descargas pendientes y cerrar?"),
        L"NORT", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
      if (id == -1) CancelNortRestart();
      return;
    }
    downloads_.CancelAndThen(id, std::move(close));
  }

  struct PaletteLink {
    std::wstring title;
    std::wstring url;
  };
  static constexpr int kPaletteHistoryBase = -2000;
  static constexpr int kPaletteBookmarkBase = -3000;

  enum PaletteCommand {
    kPaletteNewTab = -1,
    kPaletteReopen = -2,
    kPaletteDuplicate = -3,
    kPalettePin = -4,
    kPaletteMute = -5,
    kPaletteSearchTabs = -6,
    kPaletteSaveWorkspace = -7,
    kPaletteUndo = -8,
    kPaletteSettings = -9,
    kPaletteDownloads = -10,
    kPaletteHistory = -11,
    kPaletteFavorites = -12,
    kPaletteCloseTab = -13,
    kPaletteZoomIn = -14,
    kPaletteZoomOut = -15,
    kPaletteZoomReset = -16,
    kPaletteHome = -17,
    kPaletteAbout = -18,
    kPaletteFeather = -19,
    kPalettePrivacy = -20
  };

  static const std::vector<int>& PaletteCommands() {
    static const std::vector<int> commands{
        kPaletteNewTab, kPaletteReopen, kPaletteDuplicate, kPalettePin,
        kPaletteMute, kPaletteSearchTabs, kPaletteSaveWorkspace, kPaletteUndo,
        kPaletteSettings, kPaletteDownloads, kPaletteHistory, kPaletteFavorites,
        kPaletteCloseTab, kPaletteHome, kPaletteAbout, kPaletteFeather,
        kPalettePrivacy, kPaletteZoomIn, kPaletteZoomOut, kPaletteZoomReset};
    return commands;
  }

  static std::wstring Lower(std::wstring value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
    return value;
  }

  std::wstring CommandLabel(int code) const {
    switch (code) {
      case kPaletteNewTab: return NortText(L"New tab", L"Nueva pesta\u00f1a");
      case kPaletteReopen: return NortText(L"Reopen closed tab", L"Reabrir pesta\u00f1a cerrada");
      case kPaletteDuplicate: return NortText(L"Duplicate tab", L"Duplicar pesta\u00f1a");
      case kPalettePin: return NortText(L"Pin or unpin tab", L"Fijar o desfijar pesta\u00f1a");
      case kPaletteMute: return NortText(L"Mute or unmute tab", L"Silenciar pesta\u00f1a");
      case kPaletteSearchTabs: return NortText(L"Search tabs", L"Buscar pesta\u00f1as");
      case kPaletteSaveWorkspace: return NortText(L"Save workspace", L"Guardar espacio");
      case kPaletteUndo: return NortText(L"Undo tab action", L"Deshacer acci\u00f3n de pesta\u00f1a");
      case kPaletteSettings: return NortText(L"Open settings", L"Abrir ajustes");
      case kPaletteDownloads: return NortText(L"Open downloads", L"Abrir descargas");
      case kPaletteHistory: return NortText(L"Open history", L"Abrir historial");
      case kPaletteFavorites: return NortText(L"Open favorites", L"Abrir favoritos");
      case kPaletteCloseTab: return NortText(L"Close tab", L"Cerrar pesta\u00f1a");
      case kPaletteZoomIn: return NortText(L"Zoom in", L"Acercar");
      case kPaletteZoomOut: return NortText(L"Zoom out", L"Alejar");
      case kPaletteZoomReset: return NortText(L"Reset zoom", L"Restablecer zoom");
      case kPaletteHome: return NortText(L"Open Home", L"Abrir Inicio");
      case kPaletteAbout: return NortText(L"About NORT", L"Acerca de NORT");
      case kPaletteFeather: return NortText(L"Performance \u00b7 Feather", L"Rendimiento \u00b7 Feather");
      case kPalettePrivacy: return NortText(L"Privacy and storage", L"Privacidad y almacenamiento");
      default: return L"";
    }
  }

  std::wstring CommandHint(int code) const {
    switch (code) {
      case kPaletteNewTab: return L"Ctrl+T";
      case kPaletteReopen: return L"Ctrl+Shift+T";
      case kPaletteSearchTabs: return L"Ctrl+Shift+A";
      case kPaletteDownloads: return L"Ctrl+J";
      case kPaletteCloseTab: return L"Ctrl+W";
      case kPaletteZoomIn: return L"Ctrl++";
      case kPaletteZoomOut: return L"Ctrl+-";
      case kPaletteZoomReset: return L"Ctrl+0";
      case kPaletteHome: return L"Alt+Home";
      default: return L"";
    }
  }

  std::vector<TabSearchRow> PaletteRows(const std::wstring& query) const {
    std::vector<TabSearchRow> rows;
    const auto needle = Lower(query);
    const auto matches = [&needle](const std::wstring& value) {
      return needle.empty() || Lower(value).find(needle) != std::wstring::npos;
    };
    if (needle.empty()) {
      for (const int code : recent_commands_)
        rows.push_back(TabSearchRow{code, -1, CommandLabel(code),
                                    NortText(L"Recent", L"Reciente")});
      for (const int code : PaletteCommands()) {
        if (std::find(recent_commands_.begin(), recent_commands_.end(), code) !=
            recent_commands_.end()) continue;
        rows.push_back(TabSearchRow{code, -1, CommandLabel(code), CommandHint(code)});
      }
      return rows;
    }
    for (const int code : PaletteCommands()) {
      if (matches(CommandLabel(code)))
        rows.push_back(TabSearchRow{code, -1, CommandLabel(code), CommandHint(code)});
    }
    for (const int id : tabs_.Search(query)) {
      if (rows.size() >= 40) break;
      const auto* tab = tabs_.Find(id);
      if (!tab) continue;
      rows.push_back(TabSearchRow{id, tabs_.IndexOf(id), tab->title, tab->address});
    }
    const auto add_links = [&](const std::vector<PaletteLink>& links, int base) {
      for (std::size_t i = 0; i < links.size() && rows.size() < 40; ++i) {
        if (!matches(links[i].title) && !matches(links[i].url)) continue;
        rows.push_back(TabSearchRow{base - static_cast<int>(i), -1, links[i].title, links[i].url});
      }
    };
    add_links(palette_bookmarks_, kPaletteBookmarkBase);
    add_links(palette_history_, kPaletteHistoryBase);
    for (std::size_t index = 0; index < tabs_.Workspaces().size(); ++index) {
      const auto& workspace = tabs_.Workspaces()[index];
      if (!matches(workspace.name)) continue;
      rows.push_back(TabSearchRow{-1000 - static_cast<int>(index), -1, workspace.name,
                                  NortText(L"Workspace", L"Espacio")});
    }
    return rows;
  }

  void RunPaletteItem(int id) {
    if (id <= kPaletteBookmarkBase) {
      const auto index = static_cast<std::size_t>(kPaletteBookmarkBase - id);
      if (index < palette_bookmarks_.size()) OpenExternal(palette_bookmarks_[index].url, false);
      return;
    }
    if (id <= kPaletteHistoryBase) {
      const auto index = static_cast<std::size_t>(kPaletteHistoryBase - id);
      if (index < palette_history_.size()) OpenExternal(palette_history_[index].url, false);
      return;
    }
    if (id <= -1000) {
      const auto index = static_cast<std::size_t>(-1000 - id);
      if (index < tabs_.Workspaces().size()) OpenWorkspace(tabs_.Workspaces()[index].name);
      return;
    }
    if (id < 0) {
      RunCommand(id);
      return;
    }
    if (!tabs_.Find(id)) return;
    tabs_.Select(id);
    RefreshActive(true);
  }

  void RunCommand(int code) {
    const auto& commands = PaletteCommands();
    if (std::find(commands.begin(), commands.end(), code) != commands.end()) {
      recent_commands_.erase(
          std::remove(recent_commands_.begin(), recent_commands_.end(), code),
          recent_commands_.end());
      recent_commands_.insert(recent_commands_.begin(), code);
      if (recent_commands_.size() > 6) recent_commands_.pop_back();
    }
    switch (code) {
      case kPaletteNewTab: NewTab(); break;
      case kPaletteReopen: ReopenClosedTab(); break;
      case kPaletteDuplicate: DuplicateTab(); break;
      case kPalettePin: TogglePinnedTab(); break;
      case kPaletteMute: ToggleMuteTab(); break;
      case kPaletteSearchTabs: SearchTabs(); break;
      case kPaletteSaveWorkspace: SaveWorkspace(); break;
      case kPaletteUndo: if (tabs_.Undo()) RefreshTabs(); break;
      case kPaletteSettings: OpenSettings(); break;
      case kPaletteDownloads: OpenDownloads(); break;
      case kPaletteHistory:
      case kPaletteFavorites:
        library_.Show(shell_.Window(), code == kPaletteHistory,
            [this](std::wstring url) { Navigate(url); },
            [this] { CheckFavorite(true); });
        break;
      case kPaletteCloseTab: CloseActiveTab(); break;
      case kPaletteZoomIn: ApplyZoom(nort::atlas::PageCommand::ZoomIn); break;
      case kPaletteZoomOut: ApplyZoom(nort::atlas::PageCommand::ZoomOut); break;
      case kPaletteZoomReset: ApplyZoom(nort::atlas::PageCommand::ZoomReset); break;
      case kPaletteHome: OpenHome(); break;
      case kPaletteAbout: AboutNort(); break;
      case kPaletteFeather: ShowFeather(); break;
      case kPalettePrivacy: OpenPrivacy(); break;
      default: break;
    }
  }

  void ZoomIn() override { ApplyZoom(nort::atlas::PageCommand::ZoomIn); }
  void ZoomOut() override { ApplyZoom(nort::atlas::PageCommand::ZoomOut); }
  void ZoomReset() override { ApplyZoom(nort::atlas::PageCommand::ZoomReset); }

  void AboutNort() override {
    // The commit, branch and build time are stamped by CMake from the tree the
    // binary was actually compiled in. Without them there is no way to tell a
    // new build from an old one, which is exactly the mistake this prevents.
#ifndef NORT_BUILD_COMMIT
#define NORT_BUILD_COMMIT L"unknown"
#define NORT_BUILD_BRANCH L"unknown"
#define NORT_BUILD_TIME L"unknown"
#endif
    const std::wstring about =
        std::wstring(NortText(L"More speed. Less waste.\nCEF/Chromium engine\n\n",
                              L"M\u00e1s velocidad. Menos desperdicio.\nMotor CEF/Chromium\n\n")) +
        L"Build  " + NORT_BUILD_COMMIT + L"\n" +
        L"Branch " + NORT_BUILD_BRANCH + L"\n" +
        L"Built  " + NORT_BUILD_TIME + L" UTC";
    ShellAboutW(shell_.Window(), L"NORT Browser", about.c_str(), nullptr);
  }

  bool ApplyZoom(nort::atlas::PageCommand command) {
    if (command != nort::atlas::PageCommand::ZoomIn &&
        command != nort::atlas::PageCommand::ZoomOut &&
        command != nort::atlas::PageCommand::ZoomReset) {
      return false;
    }
    const auto browser = ActiveBrowser();
    if (!browser) return false;
    const auto host = browser->GetHost();
    double level = host->GetZoomLevel();
    if (command == nort::atlas::PageCommand::ZoomIn) level += 0.1;
    else if (command == nort::atlas::PageCommand::ZoomOut) level -= 0.1;
    else level = 0.0;
    level = std::clamp(level, -5.0, 5.0);
    host->SetZoomLevel(level);
    PersistZoom(level);
    const int percent = static_cast<int>(std::lround(std::pow(1.2, level) * 100.0));
    shell_.SetStatus(L"Zoom " + std::to_wstring(percent) + L"%");
    return true;
  }

  // CEF keeps zoom per origin for this session only; the profile store keeps
  // it per host. Only http(s) origins are persisted, never internal pages.
  void PersistZoom(double level) {
    const auto* tab = tabs_.Find(tabs_.ActiveId());
    if (!tab || tab->address.empty() || !session_ready_) return;
    CefURLParts parts;
    if (!CefParseURL(CefString(tab->address), parts)) return;
    const auto scheme = CefString(&parts.scheme).ToString();
    const auto host = CefString(&parts.host).ToWString();
    if (host.empty() || (scheme != "http" && scheme != "https")) return;
    // The shell already applied this level; keep it so returning to the host
    // does not need a worker round trip. A failed write leaves the profile as
    // it was, which is the same visible state this session started from.
    if (data_.Send(BrowserData::Op::ZoomSet, CefString(host).ToString(), std::to_string(level))) {
      zoom_cache_.Record(host, level);
    }
  }

  void RequestZoom(CefRefPtr<CefBrowser> browser, const std::wstring& address) {
    CefURLParts parts;
    if (!session_ready_ || !browser || address.empty() ||
        !CefParseURL(CefString(address), parts)) return;
    const auto scheme = CefString(&parts.scheme).ToString();
    const auto host = CefString(&parts.host).ToWString();
    if (host.empty() || (scheme != "http" && scheme != "https")) return;
    // Repeated loads of a host this session already resolved are answered here.
    double cached = 0.0;
    if (zoom_cache_.Lookup(host, &cached)) {
      browser->GetHost()->SetZoomLevel(cached);
      return;
    }
    if (!data_.Send(BrowserData::Op::ZoomGet, CefString(host).ToString())) return;
    zoom_lookup_browser_ = browser->GetIdentifier();
    zoom_lookup_host_ = host;
  }

  bool HandleZoomReply(CefRefPtr<CefDictionaryValue> reply) {
    const int id = zoom_lookup_browser_;
    zoom_lookup_browser_ = 0;
    if (!id || reply->GetType("zoom") != VTYPE_DOUBLE) return true;
    // Remember the stored level for this host, even if the user already moved
    // to another page: the next visit can then skip the lookup.
    zoom_cache_.Record(zoom_lookup_host_, reply->GetDouble("zoom"));
    const auto entry = browsers_.find(id);
    if (entry == browsers_.end() || !entry->second.browser) return true;
    const auto frame = entry->second.browser->GetMainFrame();
    CefURLParts parts;
    if (!frame || !CefParseURL(frame->GetURL(), parts)) return true;
    // The user may have navigated while the lookup was in flight.
    if (Lower(CefString(&parts.host).ToWString()) != Lower(zoom_lookup_host_)) return true;
    entry->second.browser->GetHost()->SetZoomLevel(reply->GetDouble("zoom"));
    return true;
  }

  void ShowFindBar() {
    find_bar_.Show(shell_.Window(), [this](const std::wstring& text, bool forward,
                                           bool match_case, bool next) {
      if (const auto browser = ActiveBrowser())
        nort::atlas::FindInPage(browser, CefString(text), forward, match_case, next);
    });
  }

  void DuplicateTab() {
    const int source = tabs_.ActiveId();
    if (shutting_down_ || !tabs_.Find(source)) return;
    if (!tabs_.Duplicate(source, next_pending_id_)) {
      shell_.SetStatus(NortText(L"Could not duplicate this tab", L"No se pudo duplicar la pesta\u00f1a"));
      return;
    }
    ++next_pending_id_;
    RefreshTabs();
  }

  void TogglePinnedTab() {
    auto* tab = tabs_.Find(tabs_.ActiveId());
    if (!tab) return;
    tabs_.SetPinned(tab->id, !tab->pinned);
    RefreshTabs();
    SaveSession();
  }

  void ToggleMuteTab() {
    auto* tab = tabs_.Find(tabs_.ActiveId());
    const auto browser = ActiveBrowser();
    if (!tab || !browser) return;
    const bool muted = !tab->muted;
    browser->GetHost()->SetAudioMuted(muted);
    tabs_.SetMuted(tab->id, muted);
    RefreshTabs();
    shell_.SetStatus(muted ? NortText(L"Tab muted", L"Pesta\u00f1a silenciada")
                           : NortText(L"Tab unmuted", L"Pesta\u00f1a con sonido"));
  }

  void SaveWorkspace() {
    for (int index = 1; index <= 99; ++index) {
      const std::wstring name = L"Workspace " + std::to_wstring(index);
      const auto& spaces = tabs_.Workspaces();
      const bool taken = std::any_of(spaces.begin(), spaces.end(),
          [&name](const Workspace& workspace) { return workspace.name == name; });
      if (taken) continue;
      if (!tabs_.SaveWorkspace(name)) break;
      SaveSession();
      shell_.SetStatus(NortText(L"Workspace saved", L"Espacio guardado"));
      return;
    }
    shell_.SetStatus(NortText(L"Could not save this workspace", L"No se pudo guardar el espacio"));
  }

  // Extension folders are launch configuration shared by every tab, so they
  // live outside the session snapshot and apply on the next start only.
  std::vector<std::wstring> ExtensionFolders() const {
    return nort::extensions::Load(CurrentProfile());
  }

  void SaveExtensionFolders(const std::vector<std::wstring>& folders) {
    if (!nort::extensions::Save(CurrentProfile(), folders)) {
      shell_.SetStatus(NortText(L"Could not save the extension folders",
                               L"No se pudieron guardar las carpetas de extensi\u00f3n"));
      return;
    }
    shell_.SetStatus(NortText(L"Extension folders saved \u00b7 restart NORT",
                              L"Carpetas guardadas \u00b7 reinicia NORT"));
  }

  void AddExtensionFolder() {
    if (!UseChromeRuntime()) return;
    const auto folder = PickFolder(shell_.Window());
    if (folder.empty()) return;
    auto folders = ExtensionFolders();
    const auto before = folders.size();
    folders.push_back(folder);
    std::vector<std::wstring> rejected;
    const auto accepted = nort::extensions::Sanitize(folders, &rejected);
    if (!rejected.empty()) {
      shell_.SetStatus(NortText(L"Choose a local folder with an absolute path",
                               L"Elige una carpeta local con ruta absoluta"));
      return;
    }
    if (accepted.size() == before) {
      shell_.SetStatus(NortText(L"That folder is already loaded",
                               L"Esa carpeta ya est\u00e1 cargada"));
      return;
    }
    SaveExtensionFolders(accepted);
  }

  void RemoveExtensionFolder(std::size_t index) {
    auto folders = ExtensionFolders();
    if (index >= folders.size()) return;
    const std::wstring text = folders[index] +
        NortText(L"\n\nStop loading extensions from this folder on the next start?"
                 L" The folder and its files are not deleted.",
                 L"\n\n\u00bfDejar de cargar extensiones de esta carpeta en el pr\u00f3ximo arranque?"
                 L" La carpeta y sus archivos no se borran.");
    if (MessageBoxW(shell_.Window(), text.c_str(),
                    NortText(L"NORT \u00b7 Chrome lab", L"NORT \u00b7 Chrome lab"),
                    MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
      return;
    }
    folders.erase(folders.begin() + static_cast<std::ptrdiff_t>(index));
    SaveExtensionFolders(folders);
  }

  void RestoreWorkspace() {
    if (!tabs_.RestoreClosedWorkspace()) {
      shell_.SetStatus(NortText(L"No deleted workspace to restore",
                               L"No hay espacios borrados que restaurar"));
      return;
    }
    SaveSession();
    shell_.SetStatus(NortText(L"Workspace restored", L"Espacio restaurado"));
  }

  void OpenWorkspace(const std::wstring& name) {
    std::vector<int> added;
    if (!tabs_.OpenWorkspace(name, next_pending_id_, &added)) {
      shell_.SetStatus(NortText(L"Could not open this workspace", L"No se pudo abrir el espacio"));
      return;
    }
    next_pending_id_ += static_cast<int>(added.size());
    RefreshTabs();
  }

  void CloseBrowserTab(int id) {
    if(optimizing_id_==id)optimizing_id_=0; // Explicit close supersedes manual optimization.
    if (const auto* tab = tabs_.Find(id); tab && tab->pending) {
      tabs_.Remove(id);
      RefreshTabs();
      return;
    }
    AfterTransfersClose(id, [this, id] {
      const auto entry = browsers_.find(id);
      if (entry != browsers_.end() && entry->second.container && !shutting_down_)
        entry->second.browser->GetHost()->CloseBrowser(false);
    });
  }

  // A tab belongs to the window that is closing: a transfer in flight or a
  // permission lookup must not outlive it, or the shared profile would keep a
  // callback aimed at a destroyed window.
  void ReleaseWindowTabs() {
    for (const auto& tab : tabs_.Tabs()) {
      downloads_.CloseBrowser(tab.id);
      CancelPermissionLookups(tab.id);
    }
  }

  // ---- M0071 GENESIS: batch tab commands --------------------------------
  //
  // Every batch resolves its targets from TabManager order and closes each tab
  // through CloseBrowserTab, so transfers, permissions and pending slots keep
  // the same guarantees as a single close.
  void CloseOtherTabs(int keep) override {
    if (shutting_down_ || !tabs_.Find(keep)) return;
    std::vector<int> targets;
    for (const auto& tab : tabs_.Tabs())
      if (tab.id != keep) targets.push_back(tab.id);
    if (targets.empty()) return;
    for (const int id : targets) CloseBrowserTab(id);
    if (tabs_.Find(keep) && tabs_.ActiveId() != keep) {
      tabs_.Select(keep);
      RefreshActive(true);
    }
  }

  void CloseTabsToRight(int anchor) override {
    if (shutting_down_ || !tabs_.Find(anchor)) return;
    std::vector<int> targets;
    bool after = false;
    for (const auto& tab : tabs_.Tabs()) {
      if (after) targets.push_back(tab.id);
      if (tab.id == anchor) after = true;
    }
    for (const int id : targets) CloseBrowserTab(id);
  }

  void MoveTab(int tab, int position) override {
    if (shutting_down_ || !tabs_.Find(tab)) return;
    // The strip reports the slot the user dropped on. DropAnchor maps it to a
    // real tab, so a pinned tab only ever moves inside the pinned block and an
    // unpinned one never lands in front of it; a past-the-end slot moves the tab
    // to the end of its own block.
    const auto slot = static_cast<std::size_t>(std::max(0, position));
    const int anchor = tabs_.DropAnchor(tab, slot);
    if (!anchor) {
      const int last = static_cast<int>(tabs_.Tabs().size()) - 1;
      if (last <= 0) return;
      if (!tabs_.Move(tab, static_cast<std::size_t>(last))) return;
    } else if (!tabs_.Move(tab, static_cast<std::size_t>(tabs_.IndexOf(anchor)))) {
      return;
    }
    RefreshTabs();
    SaveSession();
  }

  void NewWindow() {
    if (shutting_down_) return;
    // The window registry lives in the browser process; the window asks for a
    // window, it does not build one. See CreateWindow() in PrototypeApp.
    if (AskForWindow()) return;
    // The reason is part of the status so a real run says what failed.
    shell_.SetStatus(NortText(L"No second window is available: ", L"No hay una segunda ventana disponible: ") + window_probe_);

  }

  // Moves one tab, with its live browser, into the first other window. The
  // browser is never recreated: only its parent window changes, so cookies,
  // history, opener, form state and the renderer process stay exactly as they
  // were. TabManager entries travel with it; nothing is duplicated.
  void DetachTab(int id) {
    if (shutting_down_) return;
    CefHost* target = nullptr;
    for (auto* window : windows_) {
      if (window != this && window->AdoptNewWindow(kStartPage)) { target = window; break; }
    }
    if (!target) {
      shell_.SetStatus(NortText(L"No second window is available", L"No hay una segunda ventana disponible"));
      return;
    }
    if (!tabs_.Find(id)) return;
    TransferTabTo(*target, id);
  }

  void DetachActiveTab() override { DetachTab(tabs_.ActiveId()); }

  // True when this window is able to receive a tab: it exists, it is not
  // shutting down and it already owns a browser (its CEF parent is live).
  bool AdoptNewWindow(const CefString& initial) {
    if (shutting_down_ || !browsers_.empty()) return true;
    if (!initial.empty()) CreateTab(initial);
    return !browsers_.empty();
  }

  // The receiver takes ownership of the tab row and of the CEF browser. The
  // sender forgets both before the window handles are reparented so no close
  // path can run twice for the same browser.
  bool TransferTabTo(CefHost& target, int id) {
    if (&target == this || shutting_down_ || target.shutting_down_) return false;
    auto entry = browsers_.find(id);
    if (entry == browsers_.end()) return false;
    auto* row = tabs_.Find(id);
    if (!row) return false;
    const HWND container = entry->second.container;
    const auto browser = entry->second.browser;
    const HWND destination = target.shell_.ContentHost();
    if (!destination || !container) return false;
    // Pending rows carry no browser: they are metadata and move the same way.
    const TabState copy = *row;
    tabs_.Remove(id);
    browsers_.erase(entry);
    target.AdoptTab(copy, browser, container);
    SetWindowPos(container, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
    SetParent(container, destination);
    const RECT content = target.shell_.ContentBounds();
    MoveWindow(container, 0, content.top, content.right, content.bottom - content.top, TRUE);
    RefreshTabs();
    target.RefreshTabs();
    if (tabs_.Tabs().empty()) CloseWindow();
    return true;
  }

  void AdoptTab(const TabState& row, CefRefPtr<CefBrowser> browser, HWND container) {
    tabs_.Add(row.id);
    if (auto* added = tabs_.Find(row.id)) *added = row;
    // A pending row carries no browser and is restored by its own address when
    // it is activated, exactly like a tab reopened from the closed list.
    if (browser) browsers_.emplace(row.id, BrowserEntry{browser, container});
    tabs_.Select(row.id);
    next_pending_id_ = std::max(next_pending_id_, row.id + 1);
  }

  // True when the pointer sits over this window's tab strip: the only place
  // where a dropped link opens in the foreground.
  bool IsOverTabStrip() const {
    POINT cursor{};
    if (!GetCursorPos(&cursor)) return false;
    const HWND strip = shell_.TabStrip();
    if (!strip) return false;
    RECT area{};
    if (!GetWindowRect(strip, &area)) return false;
    return PtInRect(&area, cursor) != FALSE;
  }

  // The shell asks before it returns the keyboard to a page: only a window
  // that actually has content can focus it.
  bool OwnsContentFocus() const override { return !browsers_.empty() && !shutting_down_; }

  // The browser process owns window creation, so a window that needs another
  // one asks here. PrototypeApp::OpenWindow() builds it on this same UI thread.
  bool AskForWindow() override;
  const std::wstring& WindowProbe() const { return window_probe_; }
  // Why the last window request failed: empty on success. The shell shows it,
  // so a real run reports the cause instead of a generic message.
  std::wstring window_probe_;

  void CloseWindow() override {
    if (shutting_down_) return;
    AfterTransfersClose(-1, [this] {
      shutting_down_ = true;
      RequestActiveClose();
    });
  }

  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
  CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }
  CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
  CefRefPtr<CefFindHandler> GetFindHandler() override { return this; }
  CefRefPtr<CefJSDialogHandler> GetJSDialogHandler() override { return this; }
  CefRefPtr<CefPermissionHandler> GetPermissionHandler() override { return this; }
  CefRefPtr<CefContextMenuHandler> GetContextMenuHandler() override { return this; }
  CefRefPtr<CefDragHandler> GetDragHandler() override { return this; }

  // M0071 GENESIS: a link dragged out of the page and dropped on this window's
  // tab strip opens in a new tab, the platform gesture. Returning false keeps
  // Chromium's own default for every other drag (text, files, images), and the
  // data itself is read from CefDragData: nothing is simulated.
  bool OnDragEnter(CefRefPtr<CefBrowser> browser, CefRefPtr<CefDragData> data,
                   DragOperationsMask mask) override {
    if (shutting_down_ || !data || !data->IsLink()) return false;
    if (!(mask & DRAG_OPERATION_LINK) && !(mask & DRAG_OPERATION_COPY)) return false;
    const auto url = data->GetLinkURL().ToString();
    CefURLParts parts;
    if (!CefParseURL(url, parts) || !IsWebUrl(parts) || CefString(&parts.host) == "nort.invalid")
      return false;
    // Dropped over the strip itself: the new tab becomes active only when the
    // drop lands there, so a background drag does not steal the current page.
    // CEF delivers a drag enter before it knows where the pointer will land,
    // so the drop opens in the background and the tab strip reports the drop
    // itself through its own WM_DROPFILES path; a foreground open happens only
    // once the pointer is over the strip.
    const bool over_strip = IsOverTabStrip();
    OpenLinkInTab(CefString(url), over_strip);
    return true;
  }

  // Every managed request reads its exact host asynchronously. The bounded
  // PrivacyList panel page is never an authority for permission decisions.
  struct PermissionLookup {
    CefRefPtr<CefBrowser> browser;
    CefRefPtr<CefFrame> frame;
    CefRefPtr<CefMediaAccessCallback> media;
    CefRefPtr<CefPermissionPromptCallback> prompt;
    nort::permissions::Request request;
    std::wstring host;
    std::string origin, frame_id, frame_url;
    uint32_t requested = 0;
    uint64_t prompt_id = 0;
    bool cancelled = false, completed = false;
  };
  static constexpr std::size_t kPendingPermissionLimit = 32;

  static std::string PermissionOrigin(const CefString& url) {
    CefURLParts parts;
    if (!CefParseURL(url, parts) || !IsWebUrl(parts)) return {};
    return CefString(&parts.origin).ToString();
  }

  bool PermissionLookupAlive(const PermissionLookup& lookup) const {
    if (lookup.cancelled || lookup.completed || shutting_down_ ||
        !lookup.browser || !lookup.browser->IsValid() || !lookup.frame ||
        !lookup.frame->IsValid()) return false;
    const auto browser = browsers_.find(lookup.browser->GetIdentifier());
    if (browser == browsers_.end() || !browser->second.browser->IsSame(lookup.browser)) return false;
    const auto frame = lookup.browser->GetFrameByIdentifier(lookup.frame_id);
    return frame && frame->IsValid() && frame->GetIdentifier() == lookup.frame_id &&
        frame->GetURL() == lookup.frame_url && PermissionOrigin(frame->GetURL()) == lookup.origin;
  }

  static void CompletePermissionLookup(PermissionLookup& lookup, bool allow) {
    if (lookup.completed) return;
    lookup.completed = true;  // Callback methods can synchronously re-enter CEF.
    const auto media = lookup.media;
    const auto prompt = lookup.prompt;
    lookup.media = nullptr; lookup.prompt = nullptr;
    if (media) {
      if (allow) media->Continue(lookup.requested);
      else media->Cancel();
    } else if (prompt) {
      prompt->Continue(allow ? CEF_PERMISSION_RESULT_ACCEPT : CEF_PERMISSION_RESULT_DENY);
    }
  }

  void CancelPermissionLookups(int browser_id, const std::string& frame_id = {}) {
    std::vector<std::shared_ptr<PermissionLookup>> cancelled;
    for (auto it = pending_permission_lookups_.begin(); it != pending_permission_lookups_.end();) {
      const auto& lookup = it->second;
      if (lookup->browser->GetIdentifier() == browser_id &&
          (frame_id.empty() || lookup->frame_id == frame_id)) {
        lookup->cancelled = true;
        cancelled.push_back(lookup);
        it = pending_permission_lookups_.erase(it);
      } else ++it;
    }
    for (const auto& lookup : cancelled) CompletePermissionLookup(*lookup, false);
  }

  bool QueuePermissionLookup(std::shared_ptr<PermissionLookup> lookup,
                             const CefString& requesting_origin) {
    lookup->host = OriginHost(requesting_origin);
    lookup->origin = PermissionOrigin(requesting_origin);
    if (lookup->frame) {
      lookup->frame_id = lookup->frame->GetIdentifier().ToString();
      lookup->frame_url = lookup->frame->GetURL().ToString();
    }
    if (lookup->host.empty() || lookup->origin.empty() ||
        pending_permission_lookups_.size() >= kPendingPermissionLimit ||
        !PermissionLookupAlive(*lookup)) {
      CompletePermissionLookup(*lookup, false);
      return true;
    }
    const auto serial = data_.Send(BrowserData::Op::PrivacyGet, CefString(lookup->host).ToString());
    if (!serial) CompletePermissionLookup(*lookup, false);
    else {
      pending_permission_lookups_.emplace(serial, std::move(lookup));
      if (GetEnvironmentVariableW(L"NORT_TEST_STORAGE_ROOT", nullptr, 0))
        SetPropW(shell_.Window(), L"NORT.TestPermissionLookups",
                 reinterpret_cast<HANDLE>(++permission_lookup_checks_));
    }
    return true;
  }

  void ResolvePermissionLookup(PermissionLookup& lookup, CefRefPtr<CefDictionaryValue> reply) {
    const auto row = reply->GetBool("ok") ? reply->GetDictionary("permissions") : nullptr;
    if (!PermissionLookupAlive(lookup) || !row || row->GetType("host") != VTYPE_STRING ||
        row->GetString("host").ToWString() != lookup.host) {
      CompletePermissionLookup(lookup, false);
      return;
    }
    constexpr const char* keys[] = {"camera", "microphone", "location", "notifications"};
    for (int kind = 0; kind < nort::permissions::kKindCount; ++kind) {
      if (row->GetType(keys[kind]) != VTYPE_INT || row->GetInt(keys[kind]) < 0 ||
          row->GetInt(keys[kind]) > 2) {
        CompletePermissionLookup(lookup, false);
        return;
      }
      lookup.request.stored[kind] = row->GetInt(keys[kind]);
    }
    const auto decision = nort::permissions::Decide(lookup.request);
    if (decision.blocked && GetEnvironmentVariableW(L"NORT_TEST_STORAGE_ROOT", nullptr, 0))
      SetPropW(shell_.Window(), L"NORT.TestStoredPermissionBlock", reinterpret_cast<HANDLE>(1));
    bool granted = decision.action == nort::permissions::Action::Allow;
    if (decision.action == nort::permissions::Action::Ask) {
      granted = AskPermission(lookup.host, PermissionWording(decision.managed));
      if (!PermissionLookupAlive(lookup)) { CompletePermissionLookup(lookup, false); return; }
      for (int kind = 0; kind < nort::permissions::kKindCount; ++kind)
        if ((decision.managed & (1u << kind)) != 0) SavePermission(lookup.host, kind, granted ? 1 : 2);
    }
    // Default CEF handling cannot be resumed after returning true. A mixed
    // request is denied rather than silently granting unmanaged capabilities.
    CompletePermissionLookup(lookup, granted && PermissionLookupAlive(lookup));
  }

  static std::wstring PermissionWording(unsigned managed) {
    std::vector<std::wstring> parts;
    using nort::permissions::HasKind;
    using nort::permissions::Kind;
    if (HasKind(managed, Kind::Camera)) parts.emplace_back(NortText(L"your camera", L"tu c\u00e1mara"));
    if (HasKind(managed, Kind::Microphone)) parts.emplace_back(NortText(L"your microphone", L"tu micr\u00f3fono"));
    if (HasKind(managed, Kind::Geolocation)) parts.emplace_back(NortText(L"your location", L"tu ubicaci\u00f3n"));
    if (HasKind(managed, Kind::Notifications))
      parts.emplace_back(NortText(L"to show notifications", L"mostrar notificaciones"));
    std::wstring text;
    for (std::size_t index = 0; index < parts.size(); ++index) {
      if (index) text += index + 1 == parts.size() ? NortText(L" and ", L" y ") : L", ";
      text += parts[index];
    }
    return text;
  }

  bool OnRequestMediaAccessPermission(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
      const CefString& requesting_origin, uint32_t requested_permissions,
      CefRefPtr<CefMediaAccessCallback> callback) override {
    if (!callback) return false;
    constexpr uint32_t kCapture = CEF_MEDIA_PERMISSION_DEVICE_AUDIO_CAPTURE |
                                  CEF_MEDIA_PERMISSION_DEVICE_VIDEO_CAPTURE;
    // Screen capture is not a stored NORT permission; keep the CEF default.
    if ((requested_permissions & kCapture) == 0) return false;
    auto lookup = std::make_shared<PermissionLookup>();
    lookup->browser = browser; lookup->frame = frame; lookup->media = callback;
    lookup->requested = requested_permissions;
    lookup->request.camera = (requested_permissions & CEF_MEDIA_PERMISSION_DEVICE_VIDEO_CAPTURE) != 0;
    lookup->request.microphone = (requested_permissions & CEF_MEDIA_PERMISSION_DEVICE_AUDIO_CAPTURE) != 0;
    lookup->request.other_types = (requested_permissions & ~kCapture) != 0;
    return QueuePermissionLookup(std::move(lookup), requesting_origin);
  }

  bool OnShowPermissionPrompt(CefRefPtr<CefBrowser> browser, uint64_t prompt_id,
      const CefString& requesting_origin, uint32_t requested_permissions,
      CefRefPtr<CefPermissionPromptCallback> callback) override {
    if (!callback) return false;
    constexpr uint32_t kManaged = CEF_PERMISSION_TYPE_CAMERA_STREAM |
                                  CEF_PERMISSION_TYPE_MIC_STREAM |
                                  CEF_PERMISSION_TYPE_GEOLOCATION |
                                  CEF_PERMISSION_TYPE_NOTIFICATIONS;
    if ((requested_permissions & kManaged) == 0) return false;
    auto lookup = std::make_shared<PermissionLookup>();
    lookup->browser = browser;
    // CEF supplies no requesting frame here. Cross-origin embedded prompts
    // are denied when their document identity cannot be established safely.
    lookup->frame = browser ? browser->GetMainFrame() : nullptr;
    lookup->prompt = callback; lookup->prompt_id = prompt_id;
    lookup->requested = requested_permissions;
    lookup->request.camera = (requested_permissions & CEF_PERMISSION_TYPE_CAMERA_STREAM) != 0;
    lookup->request.microphone = (requested_permissions & CEF_PERMISSION_TYPE_MIC_STREAM) != 0;
    lookup->request.geolocation = (requested_permissions & CEF_PERMISSION_TYPE_GEOLOCATION) != 0;
    lookup->request.notifications = (requested_permissions & CEF_PERMISSION_TYPE_NOTIFICATIONS) != 0;
    lookup->request.other_types = (requested_permissions & ~kManaged) != 0;
    return QueuePermissionLookup(std::move(lookup), requesting_origin);
  }

  void OnDismissPermissionPrompt(CefRefPtr<CefBrowser> browser, uint64_t prompt_id,
                                cef_permission_request_result_t) override {
    if (!browser) return;
    for (auto it = pending_permission_lookups_.begin(); it != pending_permission_lookups_.end();) {
      const auto& lookup = it->second;
      if (lookup->prompt && lookup->browser->IsSame(browser) && lookup->prompt_id == prompt_id) {
        lookup->cancelled = lookup->completed = true;
        lookup->prompt = nullptr;  // CEF already dismissed it; never answer twice.
        it = pending_permission_lookups_.erase(it);
      } else ++it;
    }
  }

  void OnFindResult(CefRefPtr<CefBrowser> browser, int, int count,
                    const CefRect&, int activeMatchOrdinal, bool) override {
    if (browser && browser->GetIdentifier() != tabs_.ActiveId()) return;
    find_bar_.SetResult(activeMatchOrdinal, count);
  }

  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override {
    const HWND parent = GetParent(browser->GetHost()->GetWindowHandle());
    const auto pending = std::find_if(pending_popups_.begin(), pending_popups_.end(),
        [parent](const auto& item) { return item.second == parent; });
    const bool popup = pending != pending_popups_.end();
    const HWND container = popup ? pending->second : creating_parent_;
    // M0071 GENESIS: with several windows, the browser belongs to the window
    // whose creation slot is active; another window's handler must not claim
    // it, or two windows would share one container and one tab row. A popup
    // is always owned by the window that registered it.
    if (!popup && creating_owner_ != this) return;
    if (!container) return;
    if (popup) pending_popups_.erase(pending);
    const int id = browser->GetIdentifier();
    const bool registered = !popup && creating_slot_ ? tabs_.BindPending(creating_slot_, id) : tabs_.Add(id);
    if (registered) {
      if (!initial_browser_id_) initial_browser_id_ = id;
      browsers_.emplace(id, BrowserEntry{browser, container});
      tabs_.Find(id)->last_interaction = GetTickCount64();
    }
    if (popup) {
      RefreshTabs();
      if (shutting_down_) browser->GetHost()->CloseBrowser(false);
    }
  }

  bool DoClose(CefRefPtr<CefBrowser> browser) override {
    // A child tab must never trigger CEF's default WM_CLOSE on the whole shell.
    shell_.PostTabClose(browser->GetIdentifier());
    return true;
  }

  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override {
    const int id = browser->GetIdentifier();
    CancelPermissionLookups(id);
    const auto entry = browsers_.find(id);
    if (entry == browsers_.end()) return;
    const bool was_active = id == tabs_.ActiveId();
    const HWND container = entry->second.container;
    site_icons_.Reset(id);
    downloads_.CloseBrowser(id);
    browsers_.erase(entry);
    const bool optimize=optimizing_id_==id && !shutting_down_;
    if(optimizing_id_==id)optimizing_id_=0;
    if(!optimize || !tabs_.Park(id,next_pending_id_++))tabs_.Remove(id);
    if (container) {
      // In the Chrome runtime the container hosts a Chrome child window that CEF
      // owns; calling DestroyWindow on it crashes libcef (0xC0000005 at a fixed
      // offset). Hide it instead and let the shell teardown reclaim the child.
      // Alloy keeps the original synchronous destroy (FinishTabClose path).
      if (UseChromeRuntime()) {
        ShowWindow(container, SW_HIDE);
      } else {
        DestroyWindow(container);
      }
    }
    // Tear down the shell only when no registered browser survives this close.
    // Keying solely on tabs_.Tabs() could destroy the top-level (and with it the
    // tabstrip controls) while sibling browsers were still registered but not
    // present in the visible tab list, e.g. during a Connected multi-tab close.
    if (pending_popups_.empty() && browsers_.empty() &&
        (tabs_.Tabs().empty() || shutting_down_)) {
      shell_.PostDestroyShell();
      return;
    }
    RefreshTabs();
    if (shutting_down_) shell_.PostWindowCloseContinuation();
    else if (was_active) shell_.PostAddressFocus();
  }

  bool OnBeforeUnloadDialog(CefRefPtr<CefBrowser> browser, const CefString&, bool is_reload,
                            CefRefPtr<CefJSDialogCallback> callback) override {
    if(optimizing_id_==browser->GetIdentifier()) {
      if(auto* tab=tabs_.Find(optimizing_id_))tab->beforeunload_protected=true;
      optimizing_id_=0;shutting_down_=false;CancelNortRestart();callback->Continue(false,CefString());
      shell_.SetStatus(NortText(L"Page protected: beforeunload requested confirmation",L"Página protegida: beforeunload solicitó confirmación"));return true;
    }
    const bool allow = MessageBoxW(shell_.Window(),
        NortText(L"This page asks for confirmation before leaving. Continue?",
                 L"Esta p\u00e1gina solicita confirmaci\u00f3n antes de salir. \u00bfContinuar?"),
        L"NORT Browser", MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) == IDOK;
    if (!allow && !is_reload) { shutting_down_ = false; CancelNortRestart(); }
    callback->Continue(allow, CefString());
    return true;
  }

  bool OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event,
                     CefEventHandle, bool*) override {
    if(browser->GetIdentifier()==tabs_.ActiveId())if(auto* tab=tabs_.Find(browser->GetIdentifier()))tab->last_interaction=GetTickCount64();
    if (browser->GetIdentifier() != tabs_.ActiveId() || (event.type != KEYEVENT_RAWKEYDOWN && event.type != KEYEVENT_KEYDOWN)) {
      return false;
    }
    if (event.windows_key_code == VK_F11 &&
        !(event.modifiers & (EVENTFLAG_CONTROL_DOWN | EVENTFLAG_ALT_DOWN))) {
      shell_.ToggleFullscreen();
      return true;
    }
    const auto command = nort::atlas::PageShortcut(event.windows_key_code,
        (event.modifiers & EVENTFLAG_CONTROL_DOWN) != 0,
        (event.modifiers & EVENTFLAG_SHIFT_DOWN) != 0,
        (event.modifiers & EVENTFLAG_ALT_DOWN) != 0);
    if (command && !(event.modifiers & EVENTFLAG_IS_REPEAT)) {
      if (ApplyZoom(*command)) return true;
      if (nort::atlas::ExecutePageCommand(browser, *command)) return true;
      // Alloy has no Chromium find bubble; the native bar forwards the query
      // to the existing Atlas FindInPage API. Chrome runtime keeps its own.
      if (*command == nort::atlas::PageCommand::Find) { ShowFindBar(); return true; }
      if (*command == nort::atlas::PageCommand::FindNext && find_bar_.FindNext(true)) return true;
      if (*command == nort::atlas::PageCommand::FindPrevious && find_bar_.FindNext(false)) return true;
    }
    return shell_.PostShortcut(event.windows_key_code,
        (event.modifiers & EVENTFLAG_CONTROL_DOWN) != 0,
        (event.modifiers & EVENTFLAG_SHIFT_DOWN) != 0,
        (event.modifiers & EVENTFLAG_ALT_DOWN) != 0,
        (event.modifiers & EVENTFLAG_IS_REPEAT) != 0);
  }

  bool OnOpenURLFromTab(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>,
                        const CefString& target_url,
                        CefRequestHandler::WindowOpenDisposition disposition, bool user_gesture) override {
    if (shutting_down_ || !browser || !browsers_.count(browser->GetIdentifier())) return true;
    if (disposition == CEF_WOD_CURRENT_TAB) {
      // CEF also reports automatic cross-origin navigation here. Let the
      // existing browser perform it, preserving POST/opener/history semantics.
      // A user gesture is required for new tabs, not ordinary redirects.
      if (target_url == "about:blank") return false;
      CefURLParts target;
      const auto input = target_url.ToString();
      return !nort_navigation_input_valid(
                 reinterpret_cast<const std::uint8_t*>(input.data()), input.size()) ||
          !CefParseURL(target_url, target) || !IsWebUrl(target) ||
          CefString(&target.host) == "nort.invalid";
    }
    // Keep user-requested links inside this profile and its navigation policy.
    // Script-created windows still use the separate popup permission path.
    if (user_gesture && !shutting_down_ && browser &&
        browsers_.count(browser->GetIdentifier())) {
      switch (disposition) {
        case CEF_WOD_NEW_BACKGROUND_TAB:
          OpenExternal(target_url.ToWString(), true, false);
          break;
        case CEF_WOD_NEW_FOREGROUND_TAB:
        case CEF_WOD_NEW_WINDOW:
          // A separate owned tab retains this profile until multiwindow support.
          OpenExternal(target_url.ToWString(), true);
          break;
        default:
          // Private, download and unsupported dispositions must not silently
          // become ordinary persistent tabs.
          break;
      }
    }
    return true;
  }

  // M0071 · GENESIS · link context menu.
  //
  // The renderer reports what the click landed on; the shell decides which
  // honest commands apply and draws them with one native popup. Commands that
  // CEF already implements (copy, save) are handed back to Chromium through
  // ExecuteCommand, so no action is simulated and no second implementation of
  // a download or clipboard path exists in the shell.
  bool OpenLinkInTab(const CefString& target, bool foreground) {
    const auto address = target.ToWString();
    if (shutting_down_ || address.empty()) return false;
    const int previous = tabs_.ActiveId();
    if (!CreateTab(target)) {
      shell_.SetStatus(NortText(L"Could not open a link", L"No se pudo abrir un enlace"));
      return false;
    }
    if (!foreground) {
      // CreateTab activates the new tab; return to the page the user was on so
      // a background open stays a background open.
      if (tabs_.Select(previous)) RefreshActive(false);
    }
    return true;
  }

  bool LinkDestination(const CefString& url, nort::links::Destination* out) const {
    if (!out) return false;
    *out = {};
    CefURLParts parts;
    if (!CefParseURL(url, parts)) return false;
    out->scheme = CefString(&parts.scheme).ToString();
    out->host = CefString(&parts.host).ToString();
    out->username = CefString(&parts.username).ToString();
    out->password = CefString(&parts.password).ToString();
    out->spec = CefString(&parts.spec).ToString();
    return true;
  }

  bool LinkCanSave() const { return UseChromeRuntime(); }

  // The popup runs a nested message loop; CEF must keep its own work going
  // while it is open, so the menu pumps it on a timer.
  static void PumpWhileMenuOpen() { CefDoMessageLoopWork(); }

  void OnBeforeContextMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                           CefRefPtr<CefContextMenuParams> params,
                           CefRefPtr<CefMenuModel> model) override {
    if (!params || !model) return;
    context_frame_ = frame;
    context_link_url_ = params->GetLinkUrl();
    context_image_url_ = params->GetSourceUrl();
    const auto flags = params->GetTypeFlags();
    const auto link_url = params->GetLinkUrl();
    nort::links::Destination link;
    const bool has_link = (flags & CM_TYPEFLAG_LINK) != 0 || !link_url.empty();
    const bool parsed = LinkDestination(link_url, &link);
    nort::links::LinkMenuInput input;
    input.has_link = has_link;
    input.link_actionable = parsed && nort::links::IsActionableLink(link);
    input.has_selection = (flags & CM_TYPEFLAG_SELECTION) != 0 &&
                          !params->GetSelectionText().empty();
    input.has_image = (flags & CM_TYPEFLAG_MEDIA) != 0 &&
                      params->GetMediaType() == CM_MEDIATYPE_IMAGE &&
                      !params->GetSourceUrl().empty();
    input.can_copy_page = !params->GetPageUrl().empty();
    input.can_save = LinkCanSave();
    // Editable fields keep Chromium's own menu: spelling, paste and match
    // style are platform behaviours the shell must not reimplement.
    if ((flags & CM_TYPEFLAG_EDITABLE) != 0) return;
    context_rows_ = nort::links::BuildLinkMenu(input);
    context_link_ = input.has_link;
    model->Clear();
  }

  bool RunContextMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                      CefRefPtr<CefContextMenuParams> params, CefRefPtr<CefMenuModel>,
                      CefRefPtr<CefRunContextMenuCallback> callback) override {
    if (!callback) return false;
    const auto rows = std::move(context_rows_);
    context_rows_.clear();
    POINT screen{params ? params->GetXCoord() : 0, params ? params->GetYCoord() : 0};
    // CEF reports view coordinates; the shell is per-monitor DPI aware, so
    // convert through the client area before asking for screen space.
    if (const auto host = browser ? browser->GetHost() : nullptr; host) {
      if (const auto window = host->GetWindowHandle(); window)
        ClientToScreen(reinterpret_cast<HWND>(window), &screen);
    }
    const int chosen = LinkMenu::Show(shell_.Window(), screen, rows, &CefHost::PumpWhileMenuOpen);
    callback->Cancel();
    if (chosen > 0) RunLinkCommand(chosen);
    return true;
  }

  void OnContextMenuDismissed(CefRefPtr<CefBrowser> browser,
                              CefRefPtr<CefFrame> frame) override {
    context_rows_.clear();
    context_frame_ = nullptr;
    context_link_url_.clear();
    context_image_url_.clear();
  }

  void RunLinkCommand(int command) {
    const auto frame = context_frame_;
    const auto browser = ActiveBrowser();
    if (!browser || !frame) return;
    const auto page = frame->GetURL();
    // The link the user right-clicked, not the page it lives on: reading the
    // frame URL here would open the current document instead of the target.
    const auto target = context_link_url_.empty() ? context_image_url_ : context_link_url_;
    switch (command) {
      case nort::links::kIdOpen: break;  // Chromium already navigated.
      case nort::links::kIdOpenBackground:
        OpenLinkInTab(target, false);
        break;
      case nort::links::kIdOpenForeground:
        OpenLinkInTab(target, true);
        break;
      case nort::links::kIdCopyLink:
        if (!target.empty() && SetClipboardText(target.ToWString()))
          shell_.SetStatus(NortText(L"Link address copied", L"Direcci\u00f3n del enlace copiada"));
        break;
      case nort::links::kIdSaveLink:
        browser->GetHost()->StartDownload(target);
        break;
      case nort::links::kIdOpenImage:
        OpenLinkInTab(target, true);
        break;
      case nort::links::kIdCopyImage:
        if (!target.empty() && SetClipboardText(target.ToWString()))
          shell_.SetStatus(NortText(L"Image address copied", L"Direcci\u00f3n de la imagen copiada"));
        break;
      case nort::links::kIdSaveImage:
        browser->GetHost()->StartDownload(target);
        break;
      case nort::links::kIdCopySelection:
        frame->Copy();
        break;
      case nort::links::kIdCopyPage:
        if (!page.empty() && SetClipboardText(page.ToWString()))
          shell_.SetStatus(NortText(L"Page address copied", L"Direcci\u00f3n de la p\u00e1gina copiada"));
        break;
      default: break;
    }
    context_frame_ = nullptr;
    context_link_url_.clear();
    context_image_url_.clear();
  }

  // Owned clipboard write: the handle is allocated once per command and always
  // released, so a copy never leaves a global lock behind.
  bool SetClipboardText(const std::wstring& text) const {
    if (text.empty() || text.size() > 32768) return false;
    if (!OpenClipboard(shell_.Window())) return false;
    struct Close {
      ~Close() { CloseClipboard(); }
    } close;
    if (!EmptyClipboard()) return false;
    const auto bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!block) return false;
    if (void* data = GlobalLock(block)) {
      memcpy(data, text.c_str(), bytes);
      GlobalUnlock(block);
    } else {
      GlobalFree(block);
      return false;
    }
    if (!SetClipboardData(CF_UNICODETEXT, block)) {
      GlobalFree(block);
      return false;
    }
    return true;
  }

  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                     const CefString& target_url, const CefString&,
                     CefLifeSpanHandler::WindowOpenDisposition,
                     bool user_gesture, const CefPopupFeatures&, CefWindowInfo& window,
                     CefRefPtr<CefClient>& client, CefBrowserSettings&,
                     CefRefPtr<CefDictionaryValue>&, bool*) override {
    // CEF creates the actual popup, preserving the opener for legitimate OAuth
    // flows. Only explicit user gestures from an existing web page are accepted.
    if (!UseChromeRuntime() || !user_gesture || shutting_down_ || !browser || !frame ||
        !browsers_.count(browser->GetIdentifier())) return true;
    CefURLParts source;
    if (!CefParseURL(frame->GetURL(), source) || !IsWebUrl(source) ||
        CefString(&source.host) == "nort.invalid") return true;
    if (!target_url.empty() && target_url != "about:blank") {
      CefURLParts target;
      const auto input = target_url.ToString();
      if (!CefParseURL(target_url, target) || !IsWebUrl(target) ||
          CefString(&target.host) == "nort.invalid" ||
          !nort_navigation_input_valid(reinterpret_cast<const std::uint8_t*>(input.data()), input.size())) return true;
    }
    const auto key = std::make_pair(browser->GetIdentifier(), popup_id);
    if (pending_popups_.count(key)) return true;
    const auto bounds = shell_.ContentBounds();
    const HWND container = CreateWindowExW(0, L"STATIC", nullptr,
        WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        0, bounds.top, bounds.right, bounds.bottom - bounds.top, shell_.Window(), nullptr,
        reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(shell_.Window(), GWLP_HINSTANCE)), nullptr);
    if (!container) return true;
    pending_popups_.emplace(key, container);
    window.SetAsChild(container, CefRect(0, 0, bounds.right, bounds.bottom - bounds.top));
    window.runtime_style = CEF_RUNTIME_STYLE_CHROME;
    client = this;
    return false;
  }

  void OnBeforePopupAborted(CefRefPtr<CefBrowser> browser, int popup_id) override {
    const auto pending = pending_popups_.find({browser->GetIdentifier(), popup_id});
    if (pending == pending_popups_.end()) return;
    // Same rationale as OnBeforeClose: in the Chrome runtime the container hosts a
    // Chrome child window CEF owns, so DestroyWindow crashes libcef. Hide it.
    if (UseChromeRuntime()) ShowWindow(pending->second, SW_HIDE);
    else DestroyWindow(pending->second);
    pending_popups_.erase(pending);
    if (pending_popups_.empty() && browsers_.empty()) {
      shell_.Destroy();
      if (windows_.size() <= 1) CefQuitMessageLoop();
    }
  }

  bool CanDownload(CefRefPtr<CefBrowser> browser, const CefString& url, const CefString& method) override {
    CefURLParts parts;
    return !shutting_down_ && browser && browser->GetIdentifier()!=optimizing_id_ && browsers_.count(browser->GetIdentifier()) &&
        (method == "GET" || method == "POST") && CefParseURL(url, parts) && IsWebUrl(parts) &&
        CefString(&parts.host) != "nort.invalid";
  }

  bool OnBeforeDownload(CefRefPtr<CefBrowser> browser, CefRefPtr<CefDownloadItem> item,
                        const CefString& name, CefRefPtr<CefBeforeDownloadCallback> callback) override {
    // Returning true without continuing the callback rejects the transfer in Chrome style.
    if (!shutting_down_ && browser && browser->GetIdentifier()!=optimizing_id_ && browsers_.count(browser->GetIdentifier()))
      downloads_.Offer(browser->GetIdentifier(), item, name, callback);
    return true;
  }

  void OnDownloadUpdated(CefRefPtr<CefBrowser>, CefRefPtr<CefDownloadItem> item,
                         CefRefPtr<CefDownloadItemCallback> control) override {
    downloads_.Update(item, control);
  }

  bool OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                      CefRefPtr<CefRequest> request, bool, bool redirect) override {
    // Invalidate outstanding document-bound callbacks even on same-origin reload.
    CancelPermissionLookups(browser->GetIdentifier(), frame->GetIdentifier().ToString());
    if (!frame->IsMain() || request->GetURL() == "about:blank") return false;
    CefURLParts parts;
    if (!CefParseURL(request->GetURL(), parts) ||
        (!IsWebUrl(parts) && !IsDiagnosticUrl(parts) && !IsProbeExtensionUrl(parts))) return true;
    if (auto* tab = tabs_.Find(browser->GetIdentifier()); tab && !redirect) {
      tab->track_visit = request->GetMethod() == "GET";
      tab->visit_written = false;
      tab->completed_url.clear();
      tab->visit_title.clear();
    }
    return false;
  }

  void OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                       const CefString& url) override {
    if (!frame->IsMain()) return;
    auto* tab = tabs_.Find(browser->GetIdentifier());
    if (!tab) return;
    const auto address = (url == kStartPage || url == "about:blank") ? std::wstring() : url.ToWString();
    if (tab->restoring && !tab->address.empty() && address.empty()) return;
    if (tab->address == address) return;
    site_icons_.Reset(tab->id);
    tab->address = address;
    if (tab->id == tabs_.ActiveId()) {
      shell_.SetTransport(VisibleTransport(browser));
      shell_.SetAddress(tab->address);
      CheckFavorite();
    }
    SaveSession();
  }

  void OnFaviconURLChange(CefRefPtr<CefBrowser> browser,
                          const std::vector<CefString>& urls) override {
    if (tabs_.Find(browser->GetIdentifier())) site_icons_.Request(browser, urls);
  }

  void OnTitleChange(CefRefPtr<CefBrowser> browser, const CefString& title) override {
    auto* tab = tabs_.Find(browser->GetIdentifier());
    if (!tab) return;
    if (tab->restoring && !tab->address.empty()) {
      const auto url=browser->GetMainFrame()->GetURL();
      if(url==kStartPage || url=="about:blank")return;
    }
    const auto name = title.empty() || title == "about:blank" ? NortText(L"New tab", L"Nueva pesta\u00f1a") : title.ToWString();
    tab->visit_title = title.ToString();
    if (tab->title == name) return;
    tab->title = name;
    // By identifier: with a collapsed group the model index is not the row.
    shell_.SetTabTitleFor(tab->id, tab->title);
    if (tab->id == tabs_.ActiveId() && !tab->restoring) shell_.SetStatus(tab->title);
    SaveSession();
  }

  void OnLoadingStateChange(CefRefPtr<CefBrowser> browser, bool loading, bool can_go_back,
                            bool can_go_forward) override {
    auto* tab = tabs_.Find(browser->GetIdentifier());
    if (!tab) return;
    tab->loading = loading;
    shell_.SetTabLoading(tab->id,loading);
    tab->can_go_back = can_go_back;
    tab->can_go_forward = can_go_forward;
    if (!loading && !tab->visit_written && !tab->completed_url.empty()) {
      tab->visit_written = true;
      const auto url = SavedUrl(tab->completed_url);
      if (!url.empty()) {
        const auto& title = url == tab->completed_url && !tab->visit_title.empty() ?
            tab->visit_title : url;
        if (!data_.Send(BrowserData::Op::Visit, url, title)) StorageError();
      }
    }
    if (!loading) {
      SaveSession();
      if (restored_previous_ && session_ready_) shell_.PostRestoreWarm();
    }
    if (tab->id == tabs_.ActiveId()) {
      shell_.SetTransport(loading ? NativeShell::Transport::Unknown : VisibleTransport(browser));
      shell_.SetHistory(can_go_back, can_go_forward);
      shell_.SetLoading(loading);
    }
  }

  void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int status) override {
    if (!frame->IsMain()) return;
    if(frame->GetURL() == kStartPage && CompleteInitialNavigation(browser))return;
    if (status <= 0) return;  // about:blank is not the restored HTTP response.
    // An HTTP error page still completed its navigation. Keeping it in the
    // restoring state hides its title and permanently vetoes tab actions.
    const bool successful = status >= 200 && status < 400;
    if (auto* tab=tabs_.Find(browser->GetIdentifier())) {
      if(tab->restoring && !tab->address.empty() &&
         (frame->GetURL()==kStartPage || frame->GetURL()=="about:blank"))return;
      tab->restoring=false;
      if(tab->id==tabs_.ActiveId())shell_.SetStatus(tab->title);
    }
    if (restored_previous_ && session_ready_) shell_.PostRestoreWarm();
    if (auto* tab = tabs_.Find(browser->GetIdentifier()); successful && tab && tab->track_visit) {
      tab->completed_url = frame->GetURL().ToString();
    }
    if (successful) {
      const auto* tab = tabs_.Find(browser->GetIdentifier());
      RequestZoom(browser, tab && !tab->address.empty() ? tab->address : frame->GetURL().ToWString());
    }
  }

  void OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, ErrorCode error,
                   const CefString& error_text, const CefString& failed_url) override {
    if(frame->IsMain() && error!=ERR_ABORTED && failed_url==kStartPage &&
       CompleteInitialNavigation(browser))return;
    if(frame->IsMain() && error!=ERR_ABORTED) {
      if(auto* tab=tabs_.Find(browser->GetIdentifier()))tab->restoring=false;
    }
    if (frame->IsMain() && error != ERR_ABORTED && browser->GetIdentifier() == tabs_.ActiveId()) {
      shell_.SetStatus(std::wstring(NortText(L"Navigation failed: ", L"Error de navegaci\u00f3n: ")) + error_text.ToWString());
    }
  }

 private:
  bool CompleteInitialNavigation(CefRefPtr<CefBrowser> browser) {
    if(browser->GetIdentifier()!=initial_browser_id_ || initial_home_ready_)return false;
    initial_home_ready_=true;
    if(initial_navigation_.empty())return false;
    const auto target=std::move(initial_navigation_);initial_navigation_.clear();
    if(const auto frame=browser->GetMainFrame()) {
      shell_.NavigationDiagnostic(7,initial_home_ready_,frame->IsValid());
      frame->LoadURL(target);
    }
    return true;
  }
  void SaveSession() {
    if (!session_ready_ || shutting_down_ || tabs_.Tabs().empty()) return;
    if (tabs_.Tabs().size() > 64) {
      shell_.SetStatus(NortText(L"Session exceeds the 64-tab restore limit", L"La sesi\u00f3n supera el l\u00edmite de 64 pesta\u00f1as"));
      return;
    }
    // Title, loading and focus events call this without changing anything that
    // is persisted. Comparing the live tab state with the last captured shape
    // avoids building every CefValue and the whole JSON just to re-serialize
    // bytes the worker already has.
    if (nort::session::Matches(saved_shape_, tabs_)) return;
    const auto urls = CefListValue::Create();
    const auto titles = CefListValue::Create();
    const auto pinned = CefListValue::Create();
    const auto assignments = CefListValue::Create();
    for (std::size_t index = 0; index < tabs_.Tabs().size(); ++index) {
      urls->SetString(index, SavedUrl(CefString(tabs_.Tabs()[index].address)));
      auto title = tabs_.Tabs()[index].title.substr(0, 120);
      if (!title.empty() && title.back() >= 0xd800 && title.back() <= 0xdbff) title.pop_back();
      for (auto& ch : title) if (ch < 32 || (ch >= 127 && ch <= 159)) ch = L' ';
      titles->SetString(index, title);
      pinned->SetBool(index, tabs_.Tabs()[index].pinned);
      assignments->SetInt(index, tabs_.Tabs()[index].group);
    }
    const auto snapshot = CefDictionaryValue::Create();
    snapshot->SetList("urls", urls);
    snapshot->SetList("titles", titles);
    snapshot->SetList("pinned", pinned);
    snapshot->SetList("tab_groups", assignments);
    snapshot->SetInt("active", std::max(0, tabs_.IndexOf(tabs_.ActiveId())));
    if (!tabs_.Groups().empty()) {
      const auto groups = CefListValue::Create();
      for (std::size_t index = 0; index < tabs_.Groups().size(); ++index) {
        const auto& group = tabs_.Groups()[index];
        auto name = group.name.substr(0, 32);
        for (auto& ch : name) if (ch < 32 || (ch >= 127 && ch <= 159)) ch = L' ';
        if (name.empty()) name = L"Group " + std::to_wstring(group.id);
        const auto entry = CefDictionaryValue::Create();
        entry->SetInt("id", group.id);
        entry->SetString("name", CefString(name));
        entry->SetInt("color", group.color);
        entry->SetBool("collapsed", group.collapsed);
        groups->SetDictionary(index, entry);
      }
      snapshot->SetList("groups", groups);
    }
    if (!tabs_.Workspaces().empty()) {
      const auto workspaces = CefListValue::Create();
      for (std::size_t index = 0; index < tabs_.Workspaces().size(); ++index) {
        const auto& workspace = tabs_.Workspaces()[index];
        auto name = workspace.name.substr(0, 80);
        for (auto& ch : name) if (ch < 32 || (ch >= 127 && ch <= 159)) ch = L' ';
        if (name.empty()) name = L"Workspace " + std::to_wstring(index + 1);
        const auto entry = CefDictionaryValue::Create();
        entry->SetString("name", CefString(name));
        const auto seeds = CefListValue::Create();
        for (std::size_t seed_index = 0; seed_index < workspace.tabs.size(); ++seed_index) {
          const auto& seed = workspace.tabs[seed_index];
          auto title = seed.title.substr(0, 120);
          if (!title.empty() && title.back() >= 0xd800 && title.back() <= 0xdbff) title.pop_back();
          for (auto& ch : title) if (ch < 32 || (ch >= 127 && ch <= 159)) ch = L' ';
          const auto tab = CefDictionaryValue::Create();
          tab->SetString("url", SavedUrl(CefString(seed.address)));
          tab->SetString("title", CefString(title));
          tab->SetBool("pinned", seed.pinned);
          // The storage validator rejects a reference to a group that is not in
          // the snapshot, so a stale workspace seed is written as ungrouped.
          tab->SetInt("group", tabs_.FindGroup(seed.group) ? seed.group : 0);
          seeds->SetDictionary(seed_index, tab);
        }
        entry->SetList("tabs", seeds);
        workspaces->SetDictionary(index, entry);
      }
      snapshot->SetList("workspaces", workspaces);
    }
    const auto value = CefValue::Create();
    value->SetDictionary(snapshot);
    const auto payload = CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString();
    // The writer normalizes some raw values (folders, group names), so identical
    // bytes still refresh the shape; a failed send deliberately leaves it stale
    // so the next event retries the request.
    if (payload == saved_session_) {
      saved_shape_ = nort::session::Capture(tabs_);
      return;
    }
    if (data_.Send(BrowserData::Op::SaveSession, payload)) {
      saved_session_ = payload;
      saved_shape_ = nort::session::Capture(tabs_);
    } else {
      StorageError();
    }
  }

  void RestoreSession(CefRefPtr<CefDictionaryValue> snapshot, bool startup) {
    if (restored_previous_) return;
    const auto urls = snapshot->GetList("urls");
    if (!urls || urls->GetSize() == 0 || urls->GetSize() > 64) return;
    const auto browser = ActiveBrowser();
    const bool replace_home = tabs_.Tabs().size() == 1 && browser &&
        tabs_.Tabs().front().address.empty() &&
        (browser->GetMainFrame()->GetURL().empty() || browser->GetMainFrame()->GetURL() == kStartPage);
    // A user who has already started navigating keeps that work.
    if (startup && (external_launch_ || !replace_home)) return;
    if (!replace_home && !startup) {
      shell_.SetStatus(NortText(L"Open NORT Home alone to restore the previous session",
                               L"Deja solo NORT Home abierto para restaurar la sesi\u00f3n anterior"));
      return;
    }
    session_ready_ = false;
    const auto titles = snapshot->GetList("titles");
    const int raw_active = snapshot->GetInt("active");
    const auto active = raw_active >= 0 && static_cast<std::size_t>(raw_active) < urls->GetSize()
        ? static_cast<std::size_t>(raw_active) : 0;
    TabManager restored;
    CefString active_target(kStartPage);
    std::vector<int> restored_ids;
    for (std::size_t index = 0; index < urls->GetSize(); ++index) {
      auto safe = SavedUrl(urls->GetString(index));
      if (!safe.empty() && !nort_navigation_input_valid(
          reinterpret_cast<const std::uint8_t*>(safe.data()), safe.size())) safe.clear();
      const bool deferred = nort_feather_restore_deferred(index, active, urls->GetSize());
      const int id = deferred ? next_pending_id_++ : browser->GetIdentifier();
      if (!restored.Add(id)) return;
      restored_ids.push_back(id);
      auto* tab = restored.Find(id);
      tab->pending = deferred;
      tab->restoring = !deferred;
      tab->address = CefString(safe).ToWString();
      tab->title = titles && index < titles->GetSize() ? titles->GetString(index).ToWString() : L"";
      if (tab->title.empty()) tab->title = safe.empty() ? L"NORT Home" : tab->address;
      if (!deferred) active_target = safe.empty() ? kStartPage : safe.c_str();
    }
    // Pinned flags, group registry/assignments and saved workspaces belong to
    // the same snapshot; apply them before the manager becomes live.
    if (const auto groups = snapshot->GetList("groups")) {
      std::vector<TabGroup> saved_groups;
      for (std::size_t index = 0; index < groups->GetSize(); ++index) {
        const auto entry = groups->GetDictionary(index);
        if (!entry) continue;
        TabGroup group;
        group.id = entry->GetInt("id");
        group.name = entry->GetString("name").ToWString();
        group.color = entry->GetInt("color");
        group.collapsed = entry->GetBool("collapsed");
        saved_groups.push_back(std::move(group));
      }
      restored.RestoreGroups(saved_groups);
    }
    if (const auto pinned = snapshot->GetList("pinned")) {
      for (std::size_t index = 0; index < restored_ids.size() && index < pinned->GetSize(); ++index) {
        if (pinned->GetType(index) == VTYPE_BOOL && pinned->GetBool(index)) {
          restored.SetPinned(restored_ids[index], true);
        }
      }
    }
    if (const auto assignments = snapshot->GetList("tab_groups")) {
      for (std::size_t index = 0; index < restored_ids.size() && index < assignments->GetSize(); ++index) {
        if (assignments->GetType(index) != VTYPE_INT) continue;
        const int group = assignments->GetInt(index);
        if (group > 0 && restored.FindGroup(group)) restored.AssignGroup(restored_ids[index], group);
      }
    }
    if (const auto workspaces = snapshot->GetList("workspaces")) {
      std::vector<Workspace> saved_workspaces;
      for (std::size_t index = 0; index < workspaces->GetSize(); ++index) {
        const auto entry = workspaces->GetDictionary(index);
        if (!entry) continue;
        Workspace workspace;
        workspace.name = entry->GetString("name").ToWString();
        if (const auto seeds = entry->GetList("tabs")) {
          for (std::size_t seed_index = 0; seed_index < seeds->GetSize(); ++seed_index) {
            const auto saved = seeds->GetDictionary(seed_index);
            if (!saved) continue;
            TabSeed seed;
            seed.address = CefString(SavedUrl(saved->GetString("url"))).ToWString();
            auto title = saved->GetString("title").ToWString().substr(0, 120);
            for (auto& ch : title) if (ch < 32 || (ch >= 127 && ch <= 159)) ch = L' ';
            seed.title = std::move(title);
            seed.pinned = saved->GetBool("pinned");
            seed.group = saved->GetInt("group");
            workspace.tabs.push_back(std::move(seed));
          }
        }
        saved_workspaces.push_back(std::move(workspace));
      }
      restored.RestoreWorkspaces(std::move(saved_workspaces));
    }
    restored.Select(browser->GetIdentifier());
    tabs_ = std::move(restored);
    restored_previous_ = true;
    RefreshTabs();
    if(active_target==kStartPage) {
      // Reuse the local Home already created at startup. Reloading it here
      // races address submissions after session readiness and wastes a load.
      if(auto* active_tab=tabs_.Find(tabs_.ActiveId()))active_tab->restoring=false;
      if(initial_home_ready_) {
        if(const auto* active_tab=tabs_.Find(tabs_.ActiveId()))shell_.SetStatus(active_tab->title);
        shell_.PostRestoreWarm();
      }
    } else {
      initial_home_ready_=true;
      browser->GetMainFrame()->LoadURL(active_target);
    }
  }

  void StorageError() {
    if (shell_.Window()) shell_.SetStatus(NortText(L"Local storage unavailable", L"El almacenamiento local no est\u00e1 disponible"));
  }

  void CheckFavorite(bool force = false) {
    const auto* tab = tabs_.Find(tabs_.ActiveId());
    const auto url = tab ? SavedUrl(CefString(tab->address)) : std::string();
    // Background tab creation refreshes the native strip, not the active URL.
    // Keep the accepted lookup (including one in flight) instead of re-querying
    // SQLite and disabling/repainting the same star for every background view.
    if (!force && favorite_lookup_current_ && url == favorite_url_) return;
    favorite_url_ = url;
    favorite_request_ = url.empty() ? 0 : data_.Send(BrowserData::Op::Check, url);
    favorite_lookup_current_ = url.empty() || favorite_request_ != 0;
    shell_.SetFavorite(false, false);
    if (!url.empty() && !favorite_request_) StorageError();
  }

  UINT ShowMenu(HMENU menu) const {
    const auto anchor = shell_.LibraryAnchor();
    return static_cast<UINT>(TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_NONOTIFY,
        anchor.x, anchor.y, 0, shell_.Window(), nullptr));
  }

  void RequestPage(bool history, std::int64_t before) {
    show_history_ = history;
    library_request_ = data_.Send(history ? BrowserData::Op::History : BrowserData::Op::Bookmarks,
                                  {}, {}, before);
    if (!library_request_) StorageError();
  }

  void ShowEntries(CefRefPtr<CefListValue> rows) {
    constexpr UINT kPageSize = 12;
    constexpr UINT kRemove = 100;
    constexpr UINT kFirst = 201, kOlder = 202, kClear = 203;
    const bool history = show_history_;
    const auto count = std::min<std::size_t>(rows->GetSize(), kPageSize);
    const HMENU menu = CreatePopupMenu();
    if (!menu) return;
    if (!count) AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, history ? L"No visits" : L"No favorites");
    for (UINT i = 0; i < count; ++i) {
      const auto entry = rows->GetDictionary(i);
      if (!entry) continue;
      auto title = entry->GetString("title").ToWString();
      if (title.empty()) title = entry->GetString("url").ToWString();
      const auto folder = entry->GetString("folder").ToWString();
      auto label = MenuLabel(folder.empty() ? title : folder + L" / " + title);
      if (history) label += L"   " + entry->GetString("date").ToWString();
      const HMENU actions = CreatePopupMenu();
      if (!actions) continue;
      AppendMenuW(actions, MF_STRING, i + 1, L"Open");
      AppendMenuW(actions, MF_STRING, kRemove + i, L"Remove");
      if (!AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(actions), label.c_str())) {
        DestroyMenu(actions);
      }
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kFirst, L"Most recent");
    if (rows->GetSize() > count) AppendMenuW(menu, MF_STRING, kOlder, L"Older entries");
    if (history) AppendMenuW(menu, MF_STRING, kClear, L"Clear history...");
    const auto selected = ShowMenu(menu);
    DestroyMenu(menu);
    using Op = BrowserData::Op;
    if (selected >= 1 && selected <= count) {
      const auto row = rows->GetDictionary(selected - 1);
      if (row) Navigate(row->GetString("url").ToWString());
    } else if (selected >= kRemove && selected < kRemove + count) {
      const auto row = rows->GetDictionary(selected - kRemove);
      if (row && !data_.Send(history ? Op::RemoveVisit : Op::RemoveBookmark, {}, {},
                            RowId(row->GetString("id")))) StorageError();
      if (!history) CheckFavorite(true);
    } else if (selected == kFirst) {
      RequestPage(history, BrowserData::kFirstPage);
    } else if (selected == kOlder) {
      const auto row = rows->GetDictionary(count - 1);
      if (row) RequestPage(history, RowId(row->GetString("id")));
    } else if (selected == kClear && history &&
               MessageBoxW(shell_.Window(), L"Delete all locally saved browsing history?",
                           L"NORT Browser", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) {
      if (!data_.Send(Op::ClearHistory)) StorageError();
    }
  }

  struct BrowserEntry {
    CefRefPtr<CefBrowser> browser;
    HWND container;
    // Geometry this container and its child window already have. Resizing a
    // Chromium child window makes the renderer handle a viewport change, so a
    // relayout that kept the same bounds must not issue it again.
    RECT sized{};
    bool sized_valid = false;
  };

  bool CreateTab(const CefString& url, int pending_slot = 0) {
    if (creating_parent_) return false;  // CreateBrowserSync can pump native messages.
    const auto bounds = shell_.ContentBounds();
    const int height = bounds.bottom - bounds.top;
    creating_parent_ = CreateWindowExW(0, L"STATIC", nullptr,
        WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        0, bounds.top, bounds.right, height, shell_.Window(), nullptr,
        reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(shell_.Window(), GWLP_HINSTANCE)), nullptr);
    if (!creating_parent_) return false;

    CefWindowInfo window;
    window.SetAsChild(creating_parent_, CefRect(0, 0, bounds.right, height));
    window.runtime_style = UseChromeRuntime() ? CEF_RUNTIME_STYLE_CHROME : CEF_RUNTIME_STYLE_ALLOY;
    creating_slot_ = pending_slot;
    // Only the window that started this creation may adopt the browser that
    // OnAfterCreated delivers: a second window creating at the same time must
    // not steal the first one's container.
    creating_owner_ = this;
    const auto browser = CefBrowserHost::CreateBrowserSync(
        window, this, url, CefBrowserSettings(), nullptr, nullptr);
    const auto container = creating_parent_;
    creating_parent_ = nullptr;
    creating_slot_ = 0;
    creating_owner_ = nullptr;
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
    // Pending slots own no CEF resources. Keep their metadata, including when
    // a page later cancels beforeunload; never load or erase them to shut down.
    auto browser = ActiveBrowser();
    if (!browser && !browsers_.empty()) browser = browsers_.begin()->second.browser;
    if (browser) browser->GetHost()->CloseBrowser(false);
    else {
      shell_.Destroy();
      if (windows_.size() <= 1) CefQuitMessageLoop();
    }
  }

  void RefreshTabs() {
    // Only the tabs the strip may show: a collapsed group keeps its tabs alive
    // but leaves the active one alone, so an index would select the wrong tab.
    const auto visible = tabs_.VisibleTabs();
    std::vector<std::wstring> titles;
    titles.reserve(visible.size());
    std::vector<int> ids;
    ids.reserve(visible.size());
    std::vector<int> group_colors;
    group_colors.reserve(visible.size());
    std::vector<bool> pinned;
    pinned.reserve(visible.size());
    for (const int id : visible) {
      const auto* tab = tabs_.Find(id);
      if (!tab) continue;
      std::wstring title;
      // M0088: a pinned row is drawn from its favicon alone, so the marker and
      // the group glyph only stay for unpinned rows.
      if (tab->group > 0) title += L"\u25a3 ";
      if (tab->muted) title += L"\u00d7 ";
      // Pending and loading state are painted by the strip from its own flags;
      // the title carries only what the page is.

      title += tab->title;
      const auto* group = tab->group > 0 ? tabs_.FindGroup(tab->group) : nullptr;
      titles.push_back(std::move(title));
      ids.push_back(id);
      group_colors.push_back(group ? group->color : -1);
      pinned.push_back(tab->pinned);
    }
    shell_.SetTabs(titles, ids, group_colors, pinned);
    RefreshActive(false);
  }

  void RefreshActive(bool focus_content) {
    const int selected=tabs_.ActiveId();
    if(selected!=displayed_tab_id_ || focus_content) {
      const auto now=GetTickCount64();
      if(auto* old=tabs_.Find(displayed_tab_id_))old->last_interaction=now;
      if(auto* current=tabs_.Find(selected))current->last_interaction=now;
    }
    if (!shutting_down_) {
      if (const auto* tab = tabs_.Find(tabs_.ActiveId()); tab && tab->pending) {
        const int slot = tab->id;
        const CefString target(tab->address.empty() ? L"https://nort.invalid/" : tab->address);
        if (!CreateTab(target, slot))
          shell_.SetStatus(NortText(L"Could not load this pending tab; select it again to retry",
                                   L"No se pudo cargar la pestaña pendiente; selecciónala para reintentar"));
      }
    }
    const int id = tabs_.ActiveId();
    for (const auto& [browser_id, entry] : browsers_) {
      if (entry.container && (IsWindowVisible(entry.container) != (browser_id == id)))
        ShowWindow(entry.container, browser_id == id ? SW_SHOWNA : SW_HIDE);
    }
    if (const auto* tab = tabs_.Find(id)) {
      const auto visible = tabs_.VisibleTabs();
      const auto at = std::find(visible.begin(), visible.end(), id);
      shell_.SetSelectedTab(at == visible.end()
                                ? 0
                                : static_cast<int>(std::distance(visible.begin(), at)));
      shell_.SetAddress(tab->address, displayed_tab_id_ != id);
      displayed_tab_id_ = id;
      shell_.SetStatus(tab->restoring ? NortText(L"Restoring tab",L"Restaurando pestaña") : tab->title);
      shell_.SetHistory(tab->can_go_back, tab->can_go_forward);
      shell_.SetTransport(VisibleTransport(ActiveBrowser()));
      shell_.SetLoading(tab->loading);
      CheckFavorite();
    }
    SaveSession();
    if (focus_content) {
      if (const auto browser = ActiveBrowser()) browser->GetHost()->SetFocus(true);
    }
  }

  unsigned ManualBlock(int id, bool consent) {
    const auto* tab=tabs_.Find(id);
    if(!tab)return 2;
    unsigned flags=consent ? 1024 : 0;
    if(id==tabs_.ActiveId())flags|=1;
    if(tab->pending)flags|=2;
    if(tab->loading || tab->restoring)flags|=4;
    if(downloads_.HasTransfers(id))flags|=8;
    CefURLParts parts;
    if(tab->pinned)flags|=128;
    if(SavedUrl(CefString(tab->address)).empty() ||
       (CefParseURL(tab->address,parts) && feather_.Excluded(CefString(&parts.host).ToWString())))flags|=16;
    if(shutting_down_ || optimizing_id_ || downloads_.ClosePending(id))flags|=32;
    if(tab->beforeunload_protected)flags|=64;
    const auto now=GetTickCount64();
    return nort_feather_manual_block(flags,now>=tab->last_interaction ? now-tab->last_interaction : 0);
  }
  static const wchar_t* BlockLabel(unsigned reason) {
    switch(reason) {
      case 1:return NortText(L"Active",L"Activa");
      case 2:return NortText(L"Pending / optimized",L"Pendiente / optimizada");
      case 3:return NortText(L"Navigation / restoring",L"Navegación / restaurando");
      case 4:return NortText(L"Download",L"Descarga");
      case 5:return NortText(L"Excluded / internal / unsafe URL",L"Excluida / interna / URL no guardable");
      case 6:return NortText(L"Close in progress",L"Cierre en curso");
      case 7:return NortText(L"Page warned about unsaved work",L"La página avisó de trabajo sin guardar");
      case 8:return NortText(L"Pinned",L"Fijada");
      case 9:return NortText(L"Recent interaction (30 s)",L"Interacción reciente (30 s)");
      default:return NortText(L"Unknown activity: explicit review required",L"Actividad desconocida: requiere revisión explícita");
    }
  }
  std::vector<FeatherEngine::TabRow> TabLifecycleRows() {
    std::vector<FeatherEngine::TabRow> rows;
    for(const auto& tab:tabs_.Tabs()) {
      std::wstring state;
      if(tab.pending)state=tab.optimized ? NortText(L"Unloaded",L"Descargada") : NortText(L"Pending",L"Pendiente");
      else if(tab.restoring)state=NortText(L"Restoring",L"Restaurando");
      else if(tab.id==optimizing_id_)state=NortText(L"Closing view",L"Cerrando vista");
      else if(tab.id==tabs_.ActiveId())state=NortText(L"Active · protected",L"Activa · protegida");
      else state=ManualBlock(tab.id,true)==0 ? NortText(L"Manual candidate · protected",L"Candidata manual · protegida") : NortText(L"Background · protected",L"Fondo · protegida");
      rows.push_back({tab.id,tab.title.substr(0,100)+L"\n"+state+L" · "+BlockLabel(ManualBlock(tab.id,false))});
    }
    return rows;
  }
  std::wstring OptimizeTab(int id) {
    const auto blocked=ManualBlock(id,true);
    if(blocked)return BlockLabel(blocked);
    const auto answer=MessageBoxW(shell_.Window(),NortText(
      L"Unload only this background tab? Continue ONLY if it has no audio/video, call, unsaved form or document. NORT cannot reliably detect all activity. Only URL/title/order are retained; page state and back/forward history may be lost. A beforeunload warning will cancel this action.",
      L"¿Descargar solo esta pestaña de fondo? Continúa SOLO si no tiene audio/vídeo, llamadas, formularios o documentos sin guardar. NORT no puede detectar toda la actividad. Solo se conservan URL/título/orden; pueden perderse estado e historial Atrás/Adelante. Un aviso beforeunload cancelará la acción."),
      NortText(L"NORT · Confirm manual unload",L"NORT · Confirmar descarga manual"),MB_OKCANCEL|MB_ICONWARNING|MB_DEFBUTTON2);
    if(answer!=IDOK)return NortText(L"Canceled; page preserved",L"Cancelado; página conservada");
    if(const auto changed=ManualBlock(id,true))return BlockLabel(changed);
    const auto entry=browsers_.find(id);
    if(entry==browsers_.end() || !entry->second.container)return BlockLabel(2);
    optimizing_id_=id;
    entry->second.browser->GetHost()->CloseBrowser(false);
    return NortText(L"Close requested; only completed after CEF confirms",L"Cierre solicitado; solo se completa cuando CEF confirma");
  }

  NativeShell shell_;
  SiteIcons site_icons_{shell_};
  BrowserData data_;
  FeatherEngine feather_{data_};
  PrivacyPanel privacy_{data_};
  LibraryPanel library_{data_};
  DownloadManager downloads_{shell_, data_};
  TabManager tabs_;
  FindBar find_bar_;
  bool nort_menu_open_ = false;
  TabSearch tab_search_;
  std::map<int, BrowserEntry> browsers_;
  std::map<std::pair<int, int>, HWND> pending_popups_;
  std::vector<nort::links::LinkMenuRow> context_rows_;
  CefRefPtr<CefFrame> context_frame_;
  CefString context_link_url_;
  CefString context_image_url_;
  bool context_link_ = false;
  HWND creating_parent_ = nullptr;
  // The window that started the in-flight synchronous creation, or null.
  CefHost* creating_owner_ = nullptr;
  // Every live window of this process, in creation order. The browser process
  // is shared: profile, storage, network and Rust services stay single.
  static inline std::vector<CefHost*> windows_;
  int creating_slot_ = 0;
  int next_pending_id_ = 0x40000000;
  int optimizing_id_=0;
  int initial_browser_id_=0;
  bool initial_home_ready_=false;
  std::wstring initial_navigation_;
  bool shutting_down_ = false;
  std::uint32_t favorite_request_ = 0;
  std::string favorite_url_;
  bool favorite_lookup_current_ = false;
  std::uint32_t library_request_ = 0;
  std::map<std::uint32_t, std::shared_ptr<PermissionLookup>> pending_permission_lookups_;
  UINT_PTR permission_lookup_checks_ = 0;
  std::uint32_t palette_history_request_ = 0;
  std::uint32_t palette_bookmarks_request_ = 0;
  std::vector<PaletteLink> palette_history_;
  std::vector<PaletteLink> palette_bookmarks_;
  std::uint32_t suggestion_request_ = 0;
  std::wstring suggestion_query_;
  std::wstring pending_suggestion_query_;
  bool suggestion_pending_ = false;
  bool show_history_ = false;
  bool external_launch_ = false;
  bool session_ready_ = false;
  int displayed_tab_id_ = 0;
  bool restore_on_start_ = true;
  bool restored_previous_ = false;
  bool restore_neighbor_started_ = false;
  std::uint32_t startup_session_request_ = 0;
  std::uint32_t previous_session_request_ = 0;
  int zoom_lookup_browser_ = 0;
  std::wstring zoom_lookup_host_;
  nort::zoom::Cache zoom_cache_;
  std::string saved_session_;
  nort::session::Shape saved_shape_;
  std::vector<int> recent_commands_;
  IMPLEMENT_REFCOUNTING(CefHost);
};

class PrototypeApp final : public CefApp, public CefBrowserProcessHandler {
 public:
  PrototypeApp(HINSTANCE instance, std::wstring launch_url,
               std::vector<std::wstring> extension_folders)
      : instance_(instance), launch_url_(std::move(launch_url)),
        extension_folders_(std::move(extension_folders)) {}

  bool Started() const { return started_; }
  const std::wstring& LastWindowError() const { return last_window_error_; }

  CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override { return this; }

  void OnBeforeCommandLineProcessing(const CefString& process_type,
                                     CefRefPtr<CefCommandLine> command_line) override {
    if (process_type.empty()) {
      command_line->AppendSwitch("site-per-process");
      auto features = command_line->GetSwitchValue("enable-features").ToString();
      if (!features.empty()) features += ",";
      command_line->AppendSwitchWithValue("enable-features", features + "NetworkServiceSandbox");
      // Explicit local-development installation only in the isolated Chrome lab.
      // No Web Store bypass, production auto-install or credential/profile import.
      if(UseChromeRuntime()) {
        // Profile folders first, then the isolated test hook. Both go through
        // the same validation, so a relative or duplicated path is dropped
        // before Chromium can interpret it.
        auto folders=extension_folders_;
        wchar_t extension[32768]{};
        const DWORD n=GetEnvironmentVariableW(L"NORT_TEST_EXTENSION_DIR",extension,32768);
        if(n>0 && n<32768 && std::filesystem::path(extension).is_absolute())
          folders.push_back(extension);
        const auto value=nort::extensions::SwitchValue(folders);
        if(!value.empty())
          command_line->AppendSwitchWithValue("load-extension",CefString(value));
      }
    }
  }

  void OnContextInitialized() override {
    // The scheme factory is process-wide: it is registered once, before any
    // window exists, and shared by every window this process opens.
    CefRegisterSchemeHandlerFactory("https", "nort.invalid", new StartPageFactory());
    // The first window is the only one that may ask CEF to create its browser
    // through OpenExternal's initial navigation; every other window is created
    // the same way a tab is, after the shell exists.
    host_ = new CefHost();
    started_ = host_->Start(instance_);
    if (!started_) CefQuitMessageLoop();
    else {
      StartNortTraceProbe();
      if (!launch_url_.empty()) host_->OpenExternal(launch_url_,false);
    }
  }

  // M0071 GENESIS: a second top-level window is requested through the same
  // process, profile and command authority. CEF answers on the UI thread.
  bool OpenWindow() {
    if (!host_ || !started_) { last_window_error_ = L"not-started"; return false; }
    auto* window = new CefHost();
    // A window that fails to start owns nothing: it removes itself from the
    // registry in its destructor, and the caller reports the failure.
    if (!window->Start(instance_)) {
      delete window;
      last_window_error_ = window->start_probe_.empty() ? L"start-failed" : window->start_probe_;
      return false;
    }
    last_window_error_ = L"";
    return true;
  }

  bool OnAlreadyRunningAppRelaunch(CefRefPtr<CefCommandLine> command,const CefString&) override {
    CefCommandLine::ArgumentList arguments;
    command->GetArguments(arguments);
    if (host_) host_->OpenExternal(arguments.size()==1 ? arguments.front().ToWString() : std::wstring(),true);
    return true;
  }

 private:
  std::wstring last_window_error_;
  HINSTANCE instance_;
  std::wstring launch_url_;
  std::vector<std::wstring> extension_folders_;
  CefRefPtr<CefHost> host_;
  bool started_ = false;
  IMPLEMENT_REFCOUNTING(PrototypeApp);
};

PrototypeApp* g_app = nullptr;

bool CefHost::AskForWindow() {
  // g_app is set by the entry point before CEF runs; a null or unstarted app
  // means no window can be built on this thread.
  if (!g_app) { window_probe_ = L"no-app"; return false; }
  if (!g_app->Started()) { window_probe_ = L"app-not-started"; return false; }
  const bool ok = g_app->OpenWindow();
  window_probe_ = ok ? L"ok" : (g_app->LastWindowError().empty() ? L"unknown" : g_app->LastWindowError());
  return ok;
}
}  // namespace

CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE instance, LPWSTR, int, void* sandbox_info,
                                    cef_version_info_t*) {
  if (!sandbox_info) return 1;

  const CefMainArgs args(instance);
  const int subprocess_result = CefExecuteProcess(args, nullptr, sandbox_info);
  if (subprocess_result >= 0) return subprocess_result;

  if (!PrepareSandboxResources()) {
    MessageBoxW(nullptr,L"Open NORT from its own complete program folder. The sandbox could not access its runtime files.",L"NORT Browser",MB_OK | MB_ICONERROR);
    return 1;
  }
  if (!SelectStartupProfile()) return 1;
  TemporaryProfile profile;
  if (const DWORD error = UseTemporaryEngine() ? profile.Create() : ERROR_SUCCESS) {
    profile.Report("profile creation", error);
    return 1;
  }

  const auto clean = [&profile] {
    if (!UseTemporaryEngine()) return;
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
  if (UseTemporaryEngine()) {
    CefString(&settings.root_cache_path) = profile.Path().wstring();
  } else {
    const auto engine = (CurrentProfile() / (UseChromeRuntime() ? L"WebConnected" : L"Web")).wstring();
    CefString(&settings.root_cache_path) = engine;
    CefString(&settings.cache_path) = engine;
  }
  if (UseChromeRuntime() && !UseTemporaryEngine()) settings.persist_session_cookies = true;
  // Chromium's file logger can outlive CefShutdown. Keep it out of the
  // profile deletion path. NORT records startup and cleanup failures itself.
  settings.log_severity = LOGSEVERITY_DISABLE;
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(),&argc);
  const std::wstring launch_url = argv && argc == 2 ? argv[1] : L"";
  if (argv) LocalFree(argv);
  // Chromium only reads --load-extension before CefInitialize, so the folder
  // list is opened here from the selected profile and nowhere else.
  const auto extension_folders = nort::extensions::Load(CurrentProfile());
  CefRefPtr<PrototypeApp> app = new PrototypeApp(instance,launch_url,extension_folders);
  g_app = app.get();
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
  if (started && NortRestartRequested()) RestartNortAfterShutdown();
  return started ? 0 : 1;
}
