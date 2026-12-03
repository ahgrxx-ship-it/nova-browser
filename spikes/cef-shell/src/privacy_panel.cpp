#include "privacy_panel.h"
#include "privacy_ids.h"
#include "profiles.h"

#include <algorithm>
#include <filesystem>
#include <utility>

namespace {

namespace mono = ::nort::mono;
using slate::Px;

const wchar_t* StateLabel(int value) {
  if (value == 1) return NortText(L"Allow", L"Permitir");
  if (value == 2) return NortText(L"Block", L"Bloquear");
  return NortText(L"Ask", L"Preguntar");
}

mono::Tone StateTone(int value) {
  if (value == 1) return mono::Tone::Success;
  if (value == 2) return mono::Tone::Danger;
  return mono::Tone::Warn;
}

int NextState(int value) { return value == 0 ? 1 : (value == 1 ? 2 : 0); }

std::wstring BytesLabel(int page_count, int freelist, int page_size, int file_bytes) {
  const int megabytes = file_bytes / (1024 * 1024);
  const int free_pages = freelist;
  return std::wstring(NortText(L"Database: ", L"Base de datos: ")) +
         std::to_wstring(megabytes) + L" MB \u00b7 " +
         std::to_wstring(page_count) + NortText(L" pages \u00b7 ", L" p\u00e1ginas \u00b7 ") +
         std::to_wstring(free_pages) + NortText(L" free \u00b7 ", L" libres \u00b7 ") +
         std::to_wstring(page_size) + NortText(L" B/page", L" B/p\u00e1gina");
}

// The summary counts what the inventory returned, never a cached number.
void PaintSummary(HDC dc, const slate::Theme& theme, RECT area, int sites, int visits,
                  int bookmarks, int downloads) {
  const auto& palette = theme.palette;
  const int dpi = static_cast<int>(GetDpiForWindow(WindowFromDC(dc)));
  mono::Card(dc, area, palette, dpi);
  struct Stat { const wchar_t* label; int value; };
  const Stat stats[4] = {
      {NortText(L"SITES", L"SITIOS"), sites},
      {NortText(L"VISITS", L"VISITAS"), visits},
      {NortText(L"FAVORITES", L"FAVORITOS"), bookmarks},
      {NortText(L"DOWNLOADS", L"DESCARGAS"), downloads},
  };
  const int width = (area.right - area.left) / 4;
  for (int i = 0; i < 4; ++i) {
    RECT cell{area.left + i * width, area.top, area.left + (i + 1) * width, area.bottom};
    if (i > 0) {
      RECT line{cell.left, area.top + Px(WindowFromDC(dc), 14), cell.left + 1,
                area.bottom - Px(WindowFromDC(dc), 14)};
      mono::Fill(dc, line, palette.line);
    }
    RECT label = cell;
    label.left += Px(WindowFromDC(dc), 16);
    label.right -= Px(WindowFromDC(dc), 8);
    label.top += Px(WindowFromDC(dc), 12);
    label.bottom = label.top + Px(WindowFromDC(dc), 16);
    mono::Label(dc, stats[i].label, label, palette.inkMuted, theme.fonts.caption,
                DT_SINGLELINE | DT_TOP | DT_LEFT);
    RECT value = cell;
    value.left += Px(WindowFromDC(dc), 16);
    value.top = label.bottom + Px(WindowFromDC(dc), 2);
    value.bottom = area.bottom - Px(WindowFromDC(dc), 8);
    mono::Label(dc, std::to_wstring(stats[i].value), value, palette.ink, theme.fonts.title,
                DT_SINGLELINE | DT_VCENTER | DT_LEFT);
  }
  if (theme.contrast) {
    mono::Rounded(dc, area, GetSysColor(COLOR_WINDOW), GetSysColor(COLOR_WINDOWTEXT),
                  Px(WindowFromDC(dc), 12));
  }
}

}  // namespace

void PrivacyPanel::Show(HWND owner, std::wstring host, std::function<void()> changed) {
  if (window_) DestroyWindow(window_);
  host_ = std::move(host);
  changed_ = std::move(changed);
  sites_.clear();
  have_site_ = false;
  request_ = mutation_ = stats_ = 0;
  camera_ = microphone_ = location_ = notifications_ = 0;
  HWND dialog = CreateDialogParamW(GetModuleHandleW(L"NORT.dll"), MAKEINTRESOURCEW(IDD_PRIVACY),
                                   owner, Dialog, reinterpret_cast<LPARAM>(this));
  if (!dialog) return;
  if (!mono::Fade(dialog, true)) ShowWindow(dialog, SW_SHOW);
  SetForegroundWindow(dialog);
  SetFocus(GetDlgItem(dialog, PRV_ROWS));
}

void PrivacyPanel::Refresh() {
  if (!window_) return;
  request_ = data_.Send(BrowserData::Op::PrivacyInventory);
  SendDlgItemMessageW(window_, PRV_ROWS, LB_RESETCONTENT, 0, 0);
  sites_.clear();
  have_site_ = false;
  SetDlgItemTextW(window_, PRV_SITE, L"");
  SetDlgItemTextW(window_, PRV_STATUS, request_ ? NortText(L"Reading local data\u2026", L"Leyendo datos locales\u2026")
                                                : NortText(L"Local storage is unavailable.", L"El almacenamiento local no est\u00e1 disponible."));
  // While the inventory is in flight the list shows stable skeleton rows.
  ShowWindow(GetDlgItem(window_, PRV_ROWS), request_ ? SW_HIDE : SW_SHOW);
  ShowWindow(GetDlgItem(window_, PRV_EMPTY), request_ ? SW_SHOW : SW_HIDE);
  InvalidateRect(GetDlgItem(window_, PRV_EMPTY), nullptr, TRUE);
  Update();
}

void PrivacyPanel::SelectSite() {
  if (!window_) return;
  const auto index = SendDlgItemMessageW(window_, PRV_ROWS, LB_GETCURSEL, 0, 0);
  if (index < 0 || static_cast<std::size_t>(index) >= sites_.size()) {
    have_site_ = false;
    Update();
    return;
  }
  host_ = sites_[static_cast<std::size_t>(index)].host;
  have_site_ = true;
  const auto& site = sites_[static_cast<std::size_t>(index)];
  std::wstring detail = site.host + L"  \u00b7  " + std::to_wstring(site.visits) +
                        NortText(L" visits \u00b7 ", L" visitas \u00b7 ") +
                        std::to_wstring(site.bookmarks) + NortText(L" favorites", L" favoritos");
  if (site.downloads > 0) {
    detail += L"  \u00b7  " + std::to_wstring(site.downloads) + NortText(L" downloads", L" descargas");
  }
  SetDlgItemTextW(window_, PRV_SITE, detail.c_str());
  const auto serial = data_.Send(BrowserData::Op::PrivacyGet, CefString(host_).ToString());
  if (serial) {
    request_ = serial;
  } else {
    SetDlgItemTextW(window_, PRV_STATUS, NortText(L"Could not read permissions.", L"No se pudieron leer los permisos."));
  }
  Update();
}

void PrivacyPanel::Apply(int kind) {
  if (!window_ || mutation_ || !have_site_) return;
  int value = 0;
  switch (kind) {
    case 0: value = NextState(camera_); break;
    case 1: value = NextState(microphone_); break;
    case 2: value = NextState(location_); break;
    default: value = NextState(notifications_); break;
  }
  mutation_ = data_.Send(BrowserData::Op::PrivacySet, CefString(host_).ToString(),
                         std::to_string(value), kind);
  SetDlgItemTextW(window_, PRV_STATUS, mutation_ ? NortText(L"Saving\u2026", L"Guardando\u2026")
                                                 : NortText(L"Could not save the permission.", L"No se pudo guardar el permiso."));
  Update();
}

void PrivacyPanel::Act(int id) {
  using Op = BrowserData::Op;
  if (!window_ || mutation_) return;
  if (id == PRV_REFRESH) {
    Refresh();
    return;
  }
  if (id == PRV_STATS) {
    stats_ = data_.Send(Op::MaintenanceStats);
    if (!stats_) SetDlgItemTextW(window_, PRV_STATUS, NortText(L"Could not read database statistics.", L"No se pudieron leer las estad\u00edsticas de la base de datos."));
    Update();
    return;
  }
  if (id == PRV_BACKUP) {
    mutation_ = data_.Send(Op::Backup);
  } else if (id == PRV_COMPACT) {
    mutation_ = data_.Send(Op::MaintenanceCompact);
  } else if (id == PRV_PRUNE) {
    if (MessageBoxW(window_,
            NortText(L"Delete older visits and keep only the newest 5,000? Favorites are untouched.",
                     L"\u00bfEliminar las visitas antiguas y conservar solo las 5.000 m\u00e1s recientes? Los favoritos no se tocan."),
            NortText(L"Prune history", L"Purgar historial"), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
      return;
    }
    mutation_ = data_.Send(Op::MaintenancePrune, {}, {}, 5000);
  } else if (id == PRV_CLEAR) {
    if (!have_site_) return;
    if (MessageBoxW(window_,
            (NortText(L"Delete visits, favorites, downloads and permissions stored for ", L"Eliminar visitas, favoritos, descargas y permisos guardados de ") + host_ + L"?\n" +
             NortText(L"This cannot be undone. Back up first if you may need it.", L"Esto no se puede deshacer. Crea una copia antes si crees que la necesitar\u00e1s.")).c_str(),
            NortText(L"Clear site data", L"Borrar datos del sitio"), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) {
      return;
    }
    mutation_ = data_.Send(Op::PrivacyClear, CefString(host_).ToString());
  } else {
    return;
  }
  SetDlgItemTextW(window_, PRV_STATUS, mutation_ ? NortText(L"Working\u2026", L"Trabajando\u2026")
                                                 : NortText(L"Local storage is unavailable.", L"El almacenamiento local no est\u00e1 disponible."));
  Update();
}

// The button text stays the permission name; its state is a badge so the eye
// reads the state at the end of the row instead of parsing a sentence.
void PrivacyPanel::SetPermission(int id, const wchar_t* english, const wchar_t* spanish, int value) {
  SetDlgItemTextW(window_, id, NortText(english, spanish));
  (void)value;
}

void PrivacyPanel::Update() {
  if (!window_) return;
  const bool ready = !mutation_ && !request_;
  for (const int id : {PRV_CAMERA, PRV_MICROPHONE, PRV_LOCATION, PRV_NOTIFICATIONS, PRV_CLEAR}) {
    EnableWindow(GetDlgItem(window_, id), ready && have_site_);
  }
  EnableWindow(GetDlgItem(window_, PRV_REFRESH), !mutation_);
  EnableWindow(GetDlgItem(window_, PRV_BACKUP), !mutation_);
  EnableWindow(GetDlgItem(window_, PRV_STATS), !mutation_ && !stats_);
  EnableWindow(GetDlgItem(window_, PRV_COMPACT), !mutation_);
  EnableWindow(GetDlgItem(window_, PRV_PRUNE), !mutation_);
  SetPermission(PRV_CAMERA, L"Camera", L"C\u00e1mara", camera_);
  SetPermission(PRV_MICROPHONE, L"Microphone", L"Micr\u00f3fono", microphone_);
  SetPermission(PRV_LOCATION, L"Location", L"Ubicaci\u00f3n", location_);
  SetPermission(PRV_NOTIFICATIONS, L"Notifications", L"Notificaciones", notifications_);
  InvalidateRect(GetDlgItem(window_, PRV_SUMMARY), nullptr, FALSE);
  for (const int id : {PRV_CAMERA, PRV_MICROPHONE, PRV_LOCATION, PRV_NOTIFICATIONS}) {
    InvalidateRect(GetDlgItem(window_, id), nullptr, FALSE);
  }
}

void PrivacyPanel::Populate(CefRefPtr<CefListValue> rows) {
  if (!window_) return;
  HWND list = GetDlgItem(window_, PRV_ROWS);
  SendMessageW(list, WM_SETREDRAW, FALSE, 0);
  SendMessageW(list, LB_RESETCONTENT, 0, 0);
  sites_.clear();
  for (std::size_t i = 0; i < rows->GetSize(); ++i) {
    const auto row = rows->GetDictionary(i);
    if (!row) continue;
    Site site;
    site.host = row->GetString("host").ToWString();
    if (site.host.empty()) continue;
    site.visits = static_cast<int>(row->GetInt("visits"));
    site.bookmarks = static_cast<int>(row->GetInt("bookmarks"));
    site.downloads = static_cast<int>(row->GetInt("downloads"));
    sites_.push_back(site);
    std::wstring label = site.host + L", " + std::to_wstring(site.visits) +
        NortText(L" visits, ", L" visitas, ") + std::to_wstring(site.bookmarks) +
        NortText(L" favorites", L" favoritos");
    if (site.downloads > 0) {
      label += L", " + std::to_wstring(site.downloads) + NortText(L" downloads", L" descargas");
    }
    SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
  }
  int selected = -1;
  if (!host_.empty()) {
    for (std::size_t i = 0; i < sites_.size(); ++i) {
      if (sites_[i].host == host_) { selected = static_cast<int>(i); break; }
    }
  }
  if (selected < 0 && !sites_.empty()) selected = 0;
  if (selected >= 0) SendMessageW(list, LB_SETCURSEL, selected, 0);
  SendMessageW(list, WM_SETREDRAW, TRUE, 0);
  InvalidateRect(list, nullptr, TRUE);
  const bool empty = sites_.empty();
  ShowWindow(list, empty ? SW_HIDE : SW_SHOW);
  ShowWindow(GetDlgItem(window_, PRV_EMPTY), empty ? SW_SHOW : SW_HIDE);
  InvalidateRect(GetDlgItem(window_, PRV_EMPTY), nullptr, TRUE);
  InvalidateRect(GetDlgItem(window_, PRV_SUMMARY), nullptr, FALSE);
  if (empty) {
    have_site_ = false;
    SetDlgItemTextW(window_, PRV_STATUS, NortText(L"No site data stored in this profile.", L"No hay datos de sitios guardados en este perfil."));
    Update();
    return;
  }
  SetDlgItemTextW(window_, PRV_STATUS, (std::to_wstring(sites_.size()) +
      NortText(L" sites with local data.", L" sitios con datos locales.")).c_str());
  SelectSite();
}

void PrivacyPanel::ShowPermissions(CefRefPtr<CefDictionaryValue> permissions) {
  if (!permissions) return;
  const auto host = permissions->GetString("host").ToWString();
  if (!host.empty()) host_ = host;
  camera_ = static_cast<int>(permissions->GetInt("camera"));
  microphone_ = static_cast<int>(permissions->GetInt("microphone"));
  location_ = static_cast<int>(permissions->GetInt("location"));
  notifications_ = static_cast<int>(permissions->GetInt("notifications"));
  have_site_ = true;
  SetDlgItemTextW(window_, PRV_SITE,
                  (std::wstring(NortText(L"Selected site: ", L"Sitio seleccionado: ")) + host_).c_str());
  SetDlgItemTextW(window_, PRV_STATUS,
                  NortText(L"Permissions saved per site in the local profile.", L"Permisos guardados por sitio en el perfil local."));
  Update();
}

bool PrivacyPanel::Reply(std::uint32_t serial, CefRefPtr<CefDictionaryValue> reply) {
  if (!serial) return false;
  if (serial == stats_) {
    stats_ = 0;
    if (!window_) return true;
    const auto maintenance = reply->GetDictionary("maintenance");
    if (reply->GetBool("ok") && maintenance) {
      const auto text = BytesLabel(static_cast<int>(maintenance->GetInt("page_count")),
                                   static_cast<int>(maintenance->GetInt("freelist_count")),
                                   static_cast<int>(maintenance->GetInt("page_size")),
                                   static_cast<int>(maintenance->GetInt("file_bytes")));
      SetDlgItemTextW(window_, PRV_STATUS, text.c_str());
    } else {
      SetDlgItemTextW(window_, PRV_STATUS, NortText(L"Could not read database statistics.", L"No se pudieron leer las estad\u00edsticas de la base de datos."));
    }
    Update();
    return true;
  }
  if (serial == mutation_) {
    mutation_ = 0;
    if (!window_) return true;
    if (reply->GetBool("ok")) {
      if (const auto permissions = reply->GetDictionary("permissions")) {
        ShowPermissions(permissions);
        // The browser keeps its own permission cache for enforcement.
        if (changed_) changed_();
        return true;
      }
      std::wstring status;
      if (reply->HasKey("removed")) {
        status = std::to_wstring(reply->GetInt("removed")) +
                 NortText(L" rows removed for this site.", L" filas eliminadas de este sitio.");
        host_.clear();
        if (changed_) changed_();
        Refresh();
        SetDlgItemTextW(window_, PRV_STATUS, status.c_str());
        return true;
      }
      if (reply->HasKey("backup")) {
        const auto path = reply->GetString("backup").ToWString();
        const auto name = std::filesystem::path(path).filename().wstring();
        status = NortText(L"Backup created: ", L"Copia creada: ") + name;
      } else if (reply->HasKey("pruned")) {
        status = std::to_wstring(reply->GetInt("pruned")) +
                 NortText(L" old visits removed.", L" visitas antiguas eliminadas.");
      } else if (reply->HasKey("compacted")) {
        status = reply->GetBool("compacted")
                     ? NortText(L"Database compacted.", L"Base de datos compactada.")
                     : NortText(L"Compaction was not needed.", L"No hac\u00eda falta compactar.");
      } else {
        status = NortText(L"Done.", L"Hecho.");
      }
      SetDlgItemTextW(window_, PRV_STATUS, status.c_str());
    } else {
      SetDlgItemTextW(window_, PRV_STATUS, NortText(L"The operation failed. Try again.", L"La operaci\u00f3n fall\u00f3. Vuelve a intentarlo."));
    }
    Update();
    return true;
  }
  if (serial != request_) return false;
  request_ = 0;
  if (!window_) return true;
  if (!reply->GetBool("ok")) {
    SetDlgItemTextW(window_, PRV_STATUS, NortText(L"Could not read local data.", L"No se pudieron leer los datos locales."));
    Update();
    return true;
  }
  if (const auto permissions = reply->GetDictionary("permissions")) {
    ShowPermissions(permissions);
  } else if (const auto rows = reply->GetList("sites")) {
    Populate(rows);
  } else {
    Update();
  }
  return true;
}

INT_PTR CALLBACK PrivacyPanel::Dialog(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam) {
  auto* panel = reinterpret_cast<PrivacyPanel*>(GetWindowLongPtrW(dialog, DWLP_USER));
  if (message == WM_INITDIALOG) {
    panel = reinterpret_cast<PrivacyPanel*>(lparam);
    SetWindowLongPtrW(dialog, DWLP_USER, lparam);
    panel->window_ = dialog;
    panel->theme_.emplace().Init(dialog, PRV_HEADING);
    SetWindowTextW(dialog, NortText(L"NORT \u00b7 Privacy and storage", L"NORT \u00b7 Privacidad y almacenamiento"));
    SetDlgItemTextW(dialog, PRV_HEADING, NortText(L"Privacy and storage", L"Privacidad y almacenamiento"));
    SetDlgItemTextW(dialog, PRV_SUBTITLE, NortText(
        L"What this profile keeps, and which sites may use the camera, the microphone, your location or notifications.",
        L"Lo que guarda este perfil y qu\u00e9 sitios pueden usar la c\u00e1mara, el micr\u00f3fono, tu ubicaci\u00f3n o las notificaciones."));
    SetDlgItemTextW(dialog, PRV_LIST_LABEL, NortText(L"SITES WITH LOCAL DATA", L"SITIOS CON DATOS LOCALES"));
    SetDlgItemTextW(dialog, PRV_MAINT_LABEL, NortText(L"MAINTENANCE", L"MANTENIMIENTO"));
    SetDlgItemTextW(dialog, PRV_BACKUP, NortText(L"Back up now", L"Crear copia"));
    SetDlgItemTextW(dialog, PRV_STATS, NortText(L"Database stats", L"Datos de la base"));
    SetDlgItemTextW(dialog, PRV_PRUNE, NortText(L"Prune history", L"Purgar historial"));
    SetDlgItemTextW(dialog, PRV_COMPACT, NortText(L"Compact", L"Compactar"));
    SetDlgItemTextW(dialog, PRV_REFRESH, NortText(L"Refresh", L"Actualizar"));
    SetDlgItemTextW(dialog, PRV_CLEAR, NortText(L"Clear this site", L"Borrar este sitio"));
    SetDlgItemTextW(dialog, PRV_CLOSE, NortText(L"Close", L"Cerrar"));
    SetDlgItemTextW(dialog, PRV_SITE, NortText(L"Select a site to review its permissions.",
                                               L"Selecciona un sitio para revisar sus permisos."));
    ShowWindow(GetDlgItem(dialog, PRV_EMPTY), SW_HIDE);
    panel->Refresh();
    return TRUE;
  }
  if (!panel) return FALSE;
  switch (message) {
    case WM_ERASEBKGND: {
      if (!panel->theme_) return FALSE;
      RECT area{};
      GetClientRect(dialog, &area);
      mono::Backdrop(reinterpret_cast<HDC>(wparam), area, panel->theme_->palette);
      return TRUE;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
      if (!panel->theme_) return FALSE;
      // The summary and the empty state paint themselves.
      return panel->theme_->Colors(message, wparam, lparam, PRV_HEADING);
    case WM_SETTINGCHANGE:
      if (panel->theme_) {
        panel->theme_->Init(dialog, PRV_HEADING);
        InvalidateRect(dialog, nullptr, TRUE);
      }
      return TRUE;
    case WM_MEASUREITEM: {
      auto* item = reinterpret_cast<MEASUREITEMSTRUCT*>(lparam);
      if (item->CtlID != PRV_ROWS) break;
      item->itemHeight = Px(dialog, mono::Row_::kDouble);
      return TRUE;
    }
    case WM_DRAWITEM: {
      if (!panel->theme_) return FALSE;
      const auto& draw = *reinterpret_cast<DRAWITEMSTRUCT*>(lparam);
      const auto& palette = panel->theme_->palette;
      const int dpi = static_cast<int>(GetDpiForWindow(dialog));
      if (draw.CtlType == ODT_STATIC && draw.CtlID == PRV_SUMMARY) {
        int visits = 0, bookmarks = 0, downloads = 0;
        for (const auto& site : panel->sites_) {
          visits += site.visits;
          bookmarks += site.bookmarks;
          downloads += site.downloads;
        }
        PaintSummary(draw.hDC, *panel->theme_, draw.rcItem,
                     static_cast<int>(panel->sites_.size()), visits, bookmarks, downloads);
        return TRUE;
      }
      if (draw.CtlType == ODT_STATIC && draw.CtlID == PRV_EMPTY) {
        RECT area = draw.rcItem;
        mono::Fill(draw.hDC, area, palette.canvas);
        mono::Card(draw.hDC, area, palette, dpi);
        if (panel->request_) {
          mono::Skeleton(draw.hDC, area, palette, dpi, 3);
          return TRUE;
        }
        mono::EmptyState(draw.hDC, area,
                         NortText(L"No site data yet", L"Todav\u00eda no hay datos de sitios"),
                         NortText(L"Sites appear here once they store local data or you grant a permission. Everything stays in this profile.",
                                  L"Los sitios aparecen aqu\u00ed cuando guardan datos locales o concedes un permiso. Todo se queda en este perfil."),
                         palette, panel->theme_->fonts, dpi, mono::Icon::Shield);
        return TRUE;
      }
      if (draw.CtlType == ODT_BUTTON &&
          draw.CtlID >= PRV_CAMERA && draw.CtlID <= PRV_NOTIFICATIONS) {
        const bool enabled = (draw.itemState & ODS_DISABLED) == 0;
        const bool focused = (draw.itemState & ODS_FOCUS) != 0;
        const bool hot = slate::Hot(draw.hwndItem) || (draw.itemState & ODS_SELECTED);
        RECT row = draw.rcItem;
        mono::Fill(draw.hDC, row, palette.canvas);
        mono::Rounded(draw.hDC, row, hot && enabled ? palette.hover : palette.surface,
                      palette.line, Px(dialog, 8));
        int value = panel->camera_;
        switch (draw.CtlID) {
          case PRV_MICROPHONE: value = panel->microphone_; break;
          case PRV_LOCATION: value = panel->location_; break;
          case PRV_NOTIFICATIONS: value = panel->notifications_; break;
          default: break;
        }
        wchar_t caption[96]{};
        GetWindowTextW(draw.hwndItem, caption, 96);
        RECT label = row;
        label.left += Px(dialog, 12);
        mono::Label(draw.hDC, caption, label, enabled ? palette.ink : palette.inkMuted,
                    panel->theme_->fonts.body,
                    DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        RECT badge_area = row;
        badge_area.right -= Px(dialog, 10);
        badge_area.left = badge_area.right - Px(dialog, 72);
        if (panel->have_site_) {
          mono::Badge(draw.hDC, badge_area, StateLabel(value), StateTone(value), palette,
                      panel->theme_->fonts, dpi);
        }
        if (focused) {
          RECT ring = row;
          InflateRect(&ring, -Px(dialog, 2), -Px(dialog, 2));
          mono::FocusRing(draw.hDC, ring, Px(dialog, 7), palette);
        }
        return TRUE;
      }
      if (draw.CtlID == PRV_ROWS) {
        if (draw.itemID >= panel->sites_.size()) return TRUE;
        const auto& site = panel->sites_[draw.itemID];
        mono::RowState state;
        state.selected = (draw.itemState & ODS_SELECTED) != 0;
        state.focused = (draw.itemState & ODS_FOCUS) != 0;
        state.hovered = slate::Hot(draw.hwndItem);
        mono::Fill(draw.hDC, draw.rcItem, palette.surface);
        RECT area = draw.rcItem;
        InflateRect(&area, -Px(dialog, 2), 0);
        std::wstring detail = std::to_wstring(site.visits) + NortText(L" visits \u00b7 ", L" visitas \u00b7 ") +
                              std::to_wstring(site.bookmarks) + NortText(L" favorites", L" favoritos");
        if (site.downloads > 0) {
          detail += L" \u00b7 " + std::to_wstring(site.downloads) + NortText(L" downloads", L" descargas");
        }
        mono::ListRow(draw.hDC, area, state, site.host, detail, {}, mono::Tone::Neutral,
                      site.host, palette, panel->theme_->fonts, dpi);
        return TRUE;
      }
      if (draw.CtlType == ODT_BUTTON) {
        panel->theme_->Button(draw, PRV_CLOSE);
        return TRUE;
      }
      return FALSE;
    }
    case WM_COMMAND: {
      const auto id = LOWORD(wparam);
      if (id == IDCANCEL || id == PRV_CLOSE) {
        DestroyWindow(dialog);
        return TRUE;
      }
      if (id == PRV_ROWS && HIWORD(wparam) == LBN_SELCHANGE) {
        panel->SelectSite();
        return TRUE;
      }
      if (HIWORD(wparam) == BN_CLICKED) {
        if (id >= PRV_CAMERA && id <= PRV_NOTIFICATIONS) {
          panel->Apply(static_cast<int>(id - PRV_CAMERA));
        } else {
          panel->Act(static_cast<int>(id));
        }
        return TRUE;
      }
      break;
    }
    case WM_CLOSE:
      DestroyWindow(dialog);
      return TRUE;
    case WM_NCDESTROY:
      panel->theme_.reset();
      panel->window_ = nullptr;
      panel->request_ = panel->mutation_ = panel->stats_ = 0;
      return FALSE;
  }
  return FALSE;
}
