#include "link_context_menu.h"

#include "profiles.h"

#include <algorithm>

namespace {

constexpr UINT_PTR kPumpTimer = 0x4E31;
constexpr UINT kPumpIntervalMs = 16;

void CALLBACK PumpTick(HWND, UINT, UINT_PTR id, DWORD) {
  if (id != kPumpTimer) return;
  // Let CEF drain its own posted work while the modal menu is up.
  CefDoMessageLoopWork();
}

}  // namespace

int LinkMenu::Show(HWND owner, POINT screen,
                   const std::vector<nort::links::LinkMenuRow>& rows, Pump pump) {
  if (rows.empty()) return 0;
  HMENU menu = CreatePopupMenu();
  if (!menu) return 0;
  for (const auto& row : rows) {
    switch (row.kind) {
      case nort::links::LinkMenuRow::Kind::Separator:
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        break;
      case nort::links::LinkMenuRow::Kind::Section:
        AppendMenuW(menu, MF_STRING | MF_DISABLED, 0, NortText(row.english, row.spanish));
        break;
      case nort::links::LinkMenuRow::Kind::Command:
        AppendMenuW(menu, MF_STRING | (row.enabled ? MF_ENABLED : MF_GRAYED),
                    static_cast<UINT_PTR>(row.id), NortText(row.english, row.spanish));
        break;
    }
  }
  // Keep the menu inside the monitor's work area; a right click near the task
  // bar must not push the last row off screen.
  MONITORINFO monitor{sizeof(monitor)};
  if (GetMonitorInfoW(MonitorFromPoint(screen, MONITOR_DEFAULTTONEAREST), &monitor)) {
    const auto& work = monitor.rcWork;
    if (screen.x > work.right - 8) screen.x = std::max<LONG>(work.left, work.right - 8);
    if (screen.y > work.bottom - 8) screen.y = std::max<LONG>(work.top, work.bottom - 8);
    if (screen.x < work.left) screen.x = work.left;
    if (screen.y < work.top) screen.y = work.top;
  }
  if (pump) SetTimer(nullptr, kPumpTimer, kPumpIntervalMs, PumpTick);
  const UINT chosen = TrackPopupMenu(menu,
      TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_TOPALIGN,
      screen.x, screen.y, 0, owner, nullptr);
  if (pump) KillTimer(nullptr, kPumpTimer);
  DestroyMenu(menu);
  return static_cast<int>(chosen);
}
