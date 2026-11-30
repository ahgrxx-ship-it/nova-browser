#include "main_menu.h"
#include "profiles.h"
#include "slate_dialog.h"

namespace {
struct Menu {
  bool restored, restore, chrome_lab;
  slate::Theme theme;
};
INT_PTR CALLBACK Dialog(HWND w, UINT m, WPARAM wp, LPARAM lp) {
  auto* state = reinterpret_cast<Menu*>(GetWindowLongPtrW(w, DWLP_USER));
  if (m == WM_INITDIALOG) {
    state = reinterpret_cast<Menu*>(lp);
    SetWindowLongPtrW(w, DWLP_USER, lp);
    state->theme.Init(w, 321);
    SetDlgItemTextW(w,322,NortText(L"Navigation & your space",L"Navegación y tu espacio"));
    ShowWindow(GetDlgItem(w,339),state->chrome_lab ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(w,324),state->chrome_lab ? SW_HIDE : SW_SHOW);
    SetDlgItemTextW(w,339,NortText(L"Extensions · Chrome lab",L"Extensiones · Chrome lab"));
    const wchar_t* labels[] = {
      NortText(L"Favorites", L"Favoritos"), NortText(L"History", L"Historial"),
      NortText(L"Restore session", L"Restaurar sesi\u00f3n"),
      state->restore ? NortText(L"Startup: restore tabs", L"Inicio: restaurar pesta\u00f1as")
                     : NortText(L"Startup: NORT Home", L"Inicio: NORT Home"),
      NortText(L"Profiles", L"Perfiles"), NortText(L"Import favorites (HTML)", L"Importar favoritos (HTML)"),
      NortText(L"Settings", L"Ajustes"), NortText(L"Downloads", L"Descargas")
    };
    for (int i = 0; i < 8; ++i) SetDlgItemTextW(w, 331+i, labels[i]);
    EnableWindow(GetDlgItem(w, 333), !state->restored);
    SetDlgItemTextW(w, IDCANCEL, NortText(L"Close", L"Cerrar"));
    return TRUE;
  }
  if (!state) return FALSE;
  if (m == WM_DRAWITEM) { state->theme.Button(*reinterpret_cast<DRAWITEMSTRUCT*>(lp), 0); return TRUE; }
  if (m == WM_CTLCOLORDLG || m == WM_CTLCOLORSTATIC)
    return state->theme.Colors(m, wp, lp, 321);
  if (m == WM_CLOSE) { EndDialog(w, 0); return TRUE; }
  if (m == WM_COMMAND) {
    const int id = LOWORD(wp);
      if (id >= 331 && id <= 339 && (id!=339 || state->chrome_lab)) { EndDialog(w, id - 330); return TRUE; }
    if (id == IDCANCEL) { EndDialog(w, 0); return TRUE; }
  }
  return FALSE;
}
}
int ShowNortMenu(HWND owner, bool previous_restored, bool restore_at_start, bool chrome_lab) {
  Menu state{previous_restored, restore_at_start, chrome_lab};
  return static_cast<int>(DialogBoxParamW(GetModuleHandleW(L"NORT.dll"),
      MAKEINTRESOURCEW(320), owner, Dialog, reinterpret_cast<LPARAM>(&state)));
}
