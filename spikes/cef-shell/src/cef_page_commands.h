#pragma once

#include "page_commands.h"
#include "include/cef_browser.h"

namespace nort::atlas {
// UI thread only. Returns false when this runtime cannot perform the action.
// Uses Chromium's own confirmation/file dialogs, without a web/native bridge.
bool ExecutePageCommand(CefRefPtr<CefBrowser> browser, PageCommand command);
// Eclipse can supply search text through this native-only backend contract.
bool FindInPage(CefRefPtr<CefBrowser> browser, const CefString& text,
                bool forward, bool match_case, bool next);
}  // namespace nort::atlas
