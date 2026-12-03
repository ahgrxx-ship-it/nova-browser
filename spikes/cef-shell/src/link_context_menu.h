#pragma once

#include <windows.h>

#include <string>
#include <vector>

#include "include/cef_app.h"

#include "link_menu.h"

// M0071 · GENESIS · native link menu.
//
// Chromium asks the client how to display a context menu (RunContextMenu).
// NORT answers with a small native popup instead of Chromium's own panel so a
// link menu costs one TrackPopupMenu and zero extra views, paint or IPC. The
// rows are decided by nort::links::BuildLinkMenu; this class only draws them.
//
// The menu is modal (TrackPopupMenu), so it runs its own message loop and
// pumps CEF while it is open: a page that keeps rendering or a renderer that
// goes away must not be frozen by the menu.
class LinkMenu {
 public:
  using Pump = void (*)();

  // Shows the menu at |screen|. Returns the chosen id, or 0 when dismissed.
  // |pump| is called while waiting so the caller can keep CEF responsive.
  static int Show(HWND owner, POINT screen,
                  const std::vector<nort::links::LinkMenuRow>& rows, Pump pump);
};
