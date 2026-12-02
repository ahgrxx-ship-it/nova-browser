#include "cef_page_commands.h"

#include "include/cef_id_mappers.h"
#include "include/wrapper/cef_helpers.h"

namespace nort::atlas {
bool FindInPage(CefRefPtr<CefBrowser> browser, const CefString& text,
                bool forward, bool match_case, bool next) {
  CEF_REQUIRE_UI_THREAD();
  if (!browser || !browser->IsValid() || text.empty() || text.length() > 4096)
    return false;
  browser->GetHost()->Find(text, forward, match_case, next);
  return true;
}

bool ExecutePageCommand(CefRefPtr<CefBrowser> browser, PageCommand command) {
  CEF_REQUIRE_UI_THREAD();
  if (!browser || !browser->IsValid()) return false;
  const auto host = browser->GetHost();
  if (command == PageCommand::ZoomIn || command == PageCommand::ZoomOut ||
      command == PageCommand::ZoomReset) {
    const auto zoom = command == PageCommand::ZoomIn ? CEF_ZOOM_COMMAND_IN :
        command == PageCommand::ZoomOut ? CEF_ZOOM_COMMAND_OUT : CEF_ZOOM_COMMAND_RESET;
    if (!host->CanZoom(zoom)) return false;
    host->Zoom(zoom);
    return true;
  }
  if (command == PageCommand::Print) {
    host->Print();
    return true;
  }
  if (host->GetRuntimeStyle() != CEF_RUNTIME_STYLE_CHROME) return false;
  const char* name = nullptr;
  switch (command) {
    case PageCommand::Find: name = "IDC_FIND"; break;
    case PageCommand::FindNext: name = "IDC_FIND_NEXT"; break;
    case PageCommand::FindPrevious: name = "IDC_FIND_PREVIOUS"; break;
    case PageCommand::Save: name = "IDC_SAVE_PAGE"; break;
    default: return false;
  }
  const int id = cef_id_for_command_id_name(name);
  if (id < 0 || !host->CanExecuteChromeCommand(id)) return false;
  host->ExecuteChromeCommand(id, CEF_WOD_CURRENT_TAB);
  return true;
}
}  // namespace nort::atlas
