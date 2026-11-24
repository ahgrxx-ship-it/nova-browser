#pragma once
#include "browser_data.h"

void ChooseBookmarkFile(HWND owner, BrowserData& data);
void ReviewBookmarkImport(HWND owner, BrowserData& data, int serial, CefRefPtr<CefDictionaryValue> preview);
