#pragma once
#include <windows.h>

#include <string>
#include <vector>

int ShowNortMenu(HWND owner, bool previous_restored, bool restore_at_start,
                 bool chrome_lab = false, bool can_reopen = false,
                 bool tab_pinned = false, bool tab_muted = false,
                 const std::vector<std::wstring>& workspaces = {},
                 bool can_restore_workspace = false,
                 const std::vector<std::wstring>& extension_folders = {});
