#include "library_panel.h"
#include "library_ids.h"
#include "profiles.h"
#include "include/cef_parser.h"
#include <commctrl.h>
#include <shlobj.h>
#include <wrl/client.h>
#include <algorithm>
#include <charconv>
#include <utility>

namespace {
using namespace nort::slate;
namespace mono = ::nort::mono;
thread_local HWND library_window = nullptr;
using ::slate::Px;
std::wstring Read(HWND dialog, int id, size_t limit) {
  HWND field = GetDlgItem(dialog, id);
  int len = std::min(static_cast<int>(limit), GetWindowTextLengthW(field));
  std::wstring result(len + 1, 0);
  result.resize(GetWindowTextW(field, result.data(), len + 1));
  return result;
}
void Label(HWND w, int id, const wchar_t* en, const wchar_t* es) {
  SetDlgItemTextW(w, id, NortText(en,es));
}
std::wstring ExportPath(HWND owner) {
  Microsoft::WRL::ComPtr<IFileSaveDialog> picker;
  if(FAILED(CoCreateInstance(CLSID_FileSaveDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&picker))))return {};
  DWORD flags=0;
  const COMDLG_FILTERSPEC filter{L"HTML",L"*.html"};
  if(FAILED(picker->GetOptions(&flags)) ||
      FAILED(picker->SetOptions(flags|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_NOREADONLYRETURN|FOS_DONTADDTORECENT|FOS_NOCHANGEDIR)) ||
      FAILED(picker->SetFileTypes(1,&filter)) || FAILED(picker->SetDefaultExtension(L"html")) ||
      FAILED(picker->SetFileName(L"NORT-favorites.html")))return {};
  picker->SetTitle(NortText(L"Export favorites to a NEW HTML file",L"Exportar favoritos a un archivo HTML NUEVO"));
  if(FAILED(picker->Show(owner)))return {};
  Microsoft::WRL::ComPtr<IShellItem> selected;PWSTR raw=nullptr;
  if(FAILED(picker->GetResult(&selected)) || FAILED(selected->GetDisplayName(SIGDN_FILESYSPATH,&raw)))return {};
  std::wstring result(raw);CoTaskMemFree(raw);return result;
}

// "2026-12-03" compared against the local clock. The date arrives from the
// storage worker already formatted in local time, so this only decides whether
// the label reads Today or Yesterday instead of a full date.
std::wstring DayLabel(const std::wstring& day) {
  SYSTEMTIME now{};
  GetLocalTime(&now);
  wchar_t today[16]{};
  swprintf_s(today, L"%04u-%02u-%02u", now.wYear, now.wMonth, now.wDay);
  if (day == today) return NortText(L"Today", L"Hoy");
  SYSTEMTIME yesterday = now;
  FILETIME stamp{};
  if (SystemTimeToFileTime(&now, &stamp)) {
    ULARGE_INTEGER value{};
    value.LowPart = stamp.dwLowDateTime;
    value.HighPart = stamp.dwHighDateTime;
    value.QuadPart -= 24ull * 60ull * 60ull * 10000000ull;
    stamp.dwLowDateTime = value.LowPart;
    stamp.dwHighDateTime = value.HighPart;
    FILETIME local{};
    if (FileTimeToLocalFileTime(&stamp, &local) && FileTimeToSystemTime(&local, &yesterday)) {
      wchar_t previous[16]{};
      swprintf_s(previous, L"%04u-%02u-%02u", yesterday.wYear, yesterday.wMonth, yesterday.wDay);
      if (day == previous) return NortText(L"Yesterday", L"Ayer");
    }
  }
  if (day.size() < 10) return day;
  SYSTEMTIME parsed{};
  parsed.wYear = static_cast<WORD>(_wtoi(day.substr(0, 4).c_str()));
  parsed.wMonth = static_cast<WORD>(_wtoi(day.substr(5, 2).c_str()));
  parsed.wDay = static_cast<WORD>(_wtoi(day.substr(8, 2).c_str()));
  wchar_t formatted[80]{};
  if (GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_LONGDATE, &parsed, nullptr, formatted,
                      80, nullptr) > 0) {
    return formatted;
  }
  return day;
}

std::wstring Upper(std::wstring text) {
  CharUpperBuffW(text.data(), static_cast<DWORD>(text.size()));
  return text;
}

struct Edit { std::wstring title, folder; slate::Theme theme; };
INT_PTR CALLBACK EditProc(HWND w,UINT m,WPARAM wp,LPARAM lp) {
  auto* e = reinterpret_cast<Edit*>(GetWindowLongPtrW(w,DWLP_USER));
  if (m == WM_INITDIALOG) {
    e = reinterpret_cast<Edit*>(lp);
    SetWindowLongPtrW(w,DWLP_USER,lp); e->theme.Init(w,0);
    SetWindowTextW(w,NortText(L"Edit favorite",L"Editar favorito"));
    Label(w,LIB_NAME_LABEL,L"Name",L"Nombre");
    Label(w,LIB_FOLDER_LABEL,L"Folder (use / for subfolders)",L"Carpeta (usa / para subcarpetas)");
    Label(w,IDOK,L"Save",L"Guardar"); Label(w,IDCANCEL,L"Cancel",L"Cancelar");
    SendDlgItemMessageW(w,LIB_NAME,EM_SETLIMITTEXT,240,0);
    SendDlgItemMessageW(w,LIB_FOLDER,EM_SETLIMITTEXT,640,0);
    SetDlgItemTextW(w,LIB_NAME,e->title.c_str());
    SetDlgItemTextW(w,LIB_FOLDER,e->folder.c_str());
    return TRUE;
  }
  if (!e) return FALSE;
  switch(m) {
    case WM_DRAWITEM: e->theme.Button(*reinterpret_cast<DRAWITEMSTRUCT*>(lp)); return TRUE;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORDLG: case WM_CTLCOLOREDIT: return e->theme.Colors(m,wp,lp,0);
    case WM_CLOSE: EndDialog(w,IDCANCEL); return TRUE;
    case WM_COMMAND:
      if (LOWORD(wp)==IDOK) {
        auto title = Read(w,LIB_NAME,240);
        if (title.find_first_not_of(L" \t") == std::wstring::npos) { SetFocus(GetDlgItem(w,LIB_NAME)); return TRUE; }
        e->title=std::move(title); e->folder=Read(w,LIB_FOLDER,640);
        EndDialog(w,IDOK); return TRUE;
      }
      if (LOWORD(wp)==IDCANCEL) { EndDialog(w,IDCANCEL); return TRUE; }
  }
  return FALSE;
}
}

void LibraryPanel::Show(HWND owner,bool history,std::function<void(std::wstring)> open,
                        std::function<void()> changed) {
  if (window_) DestroyWindow(window_);
  history_=history; open_=std::move(open); changed_=std::move(changed);
  entries_.clear(); display_.clear(); remove_queue_.clear();
  loading_=false; error_=false; status_.clear();
  cursors_={BrowserData::kFirstPage}; search_.clear();
  more_=false; request_=0;
  HWND w=CreateDialogParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(IDD_LIBRARY),owner,
                            Dialog,reinterpret_cast<LPARAM>(this));
  if (w) {
    if (!mono::Fade(w, true)) ShowWindow(w,SW_SHOW);
    SetForegroundWindow(w); SetFocus(GetDlgItem(w,LIB_SEARCH));
    if (mutation_) UpdateButtons(); else Query();
  }
}

void LibraryPanel::SetStatus(const std::wstring& text, bool error) {
  status_ = text;
  error_ = error;
  if (!window_) return;
  SetDlgItemTextW(window_, LIB_STATUS, status_.c_str());
  InvalidateRect(GetDlgItem(window_, LIB_STATUS), nullptr, TRUE);
  InvalidateRect(GetDlgItem(window_, LIB_CLEAR_SEARCH), nullptr, TRUE);
}

void LibraryPanel::ClearSearch() {
  if (!window_) return;
  SetDlgItemTextW(window_, LIB_SEARCH, L"");
  search_.clear();
  cursors_ = {BrowserData::kFirstPage};
  Query();
}

void LibraryPanel::UpdateButtons() {
  bool ready = !request_ && !mutation_;
  std::vector<std::int64_t> chosen;
  const bool any = Selected(chosen);
  for (int id : {LIB_OPEN, LIB_REMOVE}) EnableWindow(GetDlgItem(window_,id), ready&&any);
  EnableWindow(GetDlgItem(window_,LIB_EDIT), ready&&any&&!history_);
  EnableWindow(GetDlgItem(window_,LIB_CLEAR),ready);
  EnableWindow(GetDlgItem(window_,LIB_EXPORT),ready&&!history_);
  EnableWindow(GetDlgItem(window_,LIB_NEWER),ready&&cursors_.size()>1);
  EnableWindow(GetDlgItem(window_,LIB_OLDER),ready&&more_);
  EnableWindow(GetDlgItem(window_,LIB_FIND),!mutation_);
  EnableWindow(GetDlgItem(window_,LIB_CLEAR_SEARCH),!mutation_&&!search_.empty());
  if (window_) ShowWindow(GetDlgItem(window_,LIB_CLEAR_SEARCH),search_.empty()?SW_HIDE:SW_SHOWNA);
}

bool LibraryPanel::Selected(std::vector<std::int64_t>& ids) const {
  ids.clear();
  if (!window_) return false;
  HWND list = GetDlgItem(window_, LIB_ROWS);
  const int count = static_cast<int>(SendMessageW(list, LB_GETSELCOUNT, 0, 0));
  if (count <= 0) return false;
  std::vector<int> rows(static_cast<size_t>(count));
  if (SendMessageW(list, LB_GETSELITEMS, count, reinterpret_cast<LPARAM>(rows.data())) <= 0) {
    return false;
  }
  for (const int row : rows) {
    if (row < 0 || static_cast<size_t>(row) >= display_.size()) continue;
    const auto& shown = display_[static_cast<size_t>(row)];
    if (shown.group || shown.entry >= entries_.size()) continue;
    ids.push_back(entries_[shown.entry].id);
  }
  return !ids.empty();
}

void LibraryPanel::Query() {
  request_=data_.Send(history_ ? BrowserData::Op::History : BrowserData::Op::Bookmarks,
                      {},CefString(search_).ToString(),cursors_.back());
  // Never leave the previous query's rows actionable after a failed request.
  entries_.clear(); display_.clear(); more_=false;
  loading_=request_!=0;
  SendDlgItemMessageW(window_,LIB_ROWS,LB_RESETCONTENT,0,0);
  SetStatus(request_ ? NortText(L"Reading\u2026",L"Leyendo\u2026") :
            NortText(L"Could not read local data.",L"No se pudieron leer los datos locales."),
            !request_);
  SendDlgItemMessageW(window_, LIB_ROWS, WM_SETREDRAW, FALSE, 0);
  Rebuild();
  SendDlgItemMessageW(window_, LIB_ROWS, WM_SETREDRAW, TRUE, 0);
  UpdateButtons();
}

bool LibraryPanel::Reply(std::uint32_t serial,CefRefPtr<CefDictionaryValue> reply) {
  if (!serial || (serial != mutation_ && (!window_ || serial != request_))) return false;
  const bool export_reply = serial == mutation_ && exporting_;
  if (serial == mutation_) {
    mutation_=0; exporting_=false;
    if (reply->GetBool("ok")) {
      if(reply->HasKey("exported")) {
        if(window_) {
          const auto status=std::to_wstring(reply->GetInt("exported"))+NortText(L" exported, ",L" exportados, ")+
              std::to_wstring(reply->GetInt("skipped"))+NortText(L" omitted.",L" omitidos.");
          SetDlgItemTextW(window_,LIB_STATUS,status.c_str());UpdateButtons();
        }
        return true;
      }
      // A write can outlive its panel or complete after another library view opens.
      changed_();
      if (!remove_queue_.empty()) { RemoveNext(); return true; }
      if (window_) Query();
      return true;
    }
    remove_queue_.clear();
    if (!window_) return false;
  } else {
    request_=0;
    if (reply->GetBool("ok")) {
      auto rows=reply->GetList("rows");
      if (rows) { Populate(rows); return true; }
    }
  }
  SetStatus(export_reply ? NortText(L"Operation failed. Export requires a NEW local HTML file; partial files may remain.",L"Falló la operación. Exporta a un HTML local NUEVO; puede quedar un archivo parcial.") : NortText(L"The operation failed. Try again.",L"La operación falló. Vuelve a intentarlo."), true);
  if (window_) Query(); else UpdateButtons();
  return true;
}

void LibraryPanel::Populate(CefRefPtr<CefListValue> rows) {
  constexpr size_t page_size=12;
  more_=rows->GetSize()>page_size;
  entries_.clear(); display_.clear();
  for(size_t i=0;i<std::min(rows->GetSize(),page_size);++i) {
    auto row=rows->GetDictionary(i); if (!row) continue;
    auto raw=row->GetString("id").ToString();
    std::int64_t id=0;
    if(std::from_chars(raw.data(),raw.data()+raw.size(),id).ec!=std::errc() || id<=0) continue;
    auto url=row->GetString("url");
    auto title=row->GetString("title").ToWString();
    if (title.empty()) title=url.ToWString();
    auto date=row->GetString("date").ToWString(); auto folder=row->GetString("folder").ToWString();
    Entry entry{};
    entry.id=id; entry.url=url.ToWString(); entry.title=title; entry.day=date; entry.folder=folder;
    CefURLParts parts;
    if(CefParseURL(url,parts)) {
      entry.host=CefString(&parts.host).ToWString();
      entry.detail=entry.host;
    }
    if (history_ && date.size()>=16) entry.detail+=L"  \u00b7  "+date.substr(11,5);
    if (!history_ && !folder.empty()) entry.detail+=L"  \u00b7  "+folder;
    entries_.push_back(std::move(entry));
  }
  if(entries_.empty() && cursors_.size()>1) {
    cursors_.pop_back(); Query(); return;
  }
  loading_=false;
  Rebuild();
  if (!entries_.empty()) SendDlgItemMessageW(window_,LIB_ROWS,LB_SETCURSEL,0,0);
  std::wstring status;
  const auto count = std::to_wstring(entries_.size());
  if (entries_.empty()) {
    status = search_.empty() ? NortText(L"No entries yet.",L"Todav\u00eda no hay entradas.")
                             : NortText(L"No matches.",L"Sin resultados.");
  } else {
    status = count + NortText(L" entries \u00b7 page ",L" entradas \u00b7 p\u00e1gina ") +
             std::to_wstring(cursors_.size());
  }
  SetStatus(status);
  UpdateButtons();
}

// Builds the group headers and item strings the list box shows. History groups
// by day, favorites by folder; both keep the storage worker's order.
void LibraryPanel::Rebuild() {
  if (!window_) return;
  HWND list = GetDlgItem(window_, LIB_ROWS);
  SendMessageW(list, LB_RESETCONTENT, 0, 0);
  display_.clear();
  std::wstring previous;
  std::vector<std::size_t> group_starts;
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    const auto& entry = entries_[i];
    const std::wstring key = history_ ? entry.day : entry.folder;
    if (i == 0 || key != previous) {
      Display header;
      header.group = true;
      if (history_) {
        header.label = Upper(DayLabel(entry.day));
      } else {
        header.label = Upper(entry.folder.empty() ? NortText(L"Unfiled", L"Sin carpeta")
                                                  : entry.folder);
      }
      group_starts.push_back(display_.size());
      display_.push_back(std::move(header));
      previous = key;
    }
    Display row;
    row.entry = i;
    display_.push_back(std::move(row));
  }
  // Trailing count per group, measured after the fact so a group knows its size.
  group_starts.push_back(display_.size());
  for (std::size_t g = 0; g + 1 < group_starts.size(); ++g) {
    const std::size_t start = group_starts[g];
    const std::size_t end = group_starts[g + 1];
    const auto members = end - start - 1;
    display_[start].label += L"   " + std::to_wstring(members) +
                             (members == 1 ? NortText(L" entry", L" entrada")
                                           : NortText(L" entries", L" entradas"));
  }
  const bool empty = entries_.empty();
  SendMessageW(list, WM_SETREDRAW, FALSE, 0);
  for (const auto& shown : display_) {
    std::wstring accessible;
    if (shown.group) {
      accessible = shown.label;
    } else {
      const auto& entry = entries_[shown.entry];
      accessible = entry.title + L", " + entry.detail;
    }
    SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(accessible.c_str()));
  }
  SendMessageW(list, WM_SETREDRAW, TRUE, 0);
  const auto empty_control = GetDlgItem(window_, LIB_EMPTY);
  const auto subtitle = GetDlgItem(window_, LIB_SUBTITLE);
  if (history_) {
    SetWindowTextW(subtitle, search_.empty()
        ? NortText(L"Every page saved in this profile, grouped by day.",
                   L"Cada p\u00e1gina guardada en este perfil, agrupada por d\u00eda.")
        : NortText(L"Filtered by your search.", L"Filtrado por tu b\u00fasqueda."));
  } else {
    SetWindowTextW(subtitle, search_.empty()
        ? NortText(L"Saved links, grouped by folder.", L"Enlaces guardados, agrupados por carpeta.")
        : NortText(L"Filtered by your search.", L"Filtrado por tu b\u00fasqueda."));
  }
  const bool placeholder = empty || loading_;
  ShowWindow(list, placeholder ? SW_HIDE : SW_SHOW);
  ShowWindow(empty_control, placeholder ? SW_SHOW : SW_HIDE);
  InvalidateRect(empty_control, nullptr, TRUE);
}

void LibraryPanel::RemoveNext() {
  if (remove_queue_.empty() || mutation_ || !window_) return;
  const auto id = remove_queue_.back();
  remove_queue_.pop_back();
  mutation_ = data_.Send(history_ ? BrowserData::Op::RemoveVisit : BrowserData::Op::RemoveBookmark,
                         {}, {}, id);
  if (!mutation_) {
    remove_queue_.clear();
    SetStatus(NortText(L"Could not save the change.", L"No se pudo guardar el cambio."), true);
  }
  UpdateButtons();
}

void LibraryPanel::SelectAction(int id) {
  if (mutation_) return;
  using Op=BrowserData::Op;
  if(id==LIB_CLEAR_SEARCH) { ClearSearch(); return; }
  if(id==LIB_FIND) {
    search_=Read(window_,LIB_SEARCH,180); cursors_={BrowserData::kFirstPage}; Query(); return;
  }
  if(request_) return;
  std::vector<std::int64_t> chosen;
  Selected(chosen);
  if(id==LIB_EXPORT && !history_) {
    const auto path=ExportPath(window_);
    if(path.empty())return;
    mutation_=data_.Send(Op::ExportBookmarks,CefString(path).ToString());
    exporting_=mutation_!=0;
    SetStatus(mutation_ ? NortText(L"Exporting…",L"Exportando…") : NortText(L"Storage unavailable",L"Almacenamiento no disponible"), !mutation_);
    UpdateButtons();return;
  }
  if(id==LIB_OLDER && more_ && !entries_.empty()) { cursors_.push_back(entries_.back().id); Query(); return; }
  if(id==LIB_NEWER && cursors_.size()>1) { cursors_.pop_back(); Query(); return; }
  // Opening acts on one row; destroying on many.
  const auto index = static_cast<int>(SendDlgItemMessageW(window_, LIB_ROWS, LB_GETCURSEL, 0, 0));
  if (index >= 0 && static_cast<size_t>(index) < display_.size() && !display_[index].group) {
    const auto entry = entries_[display_[index].entry];
    if (id == LIB_OPEN) { DestroyWindow(window_); open_(entry.url); return; }
    if (id == LIB_EDIT && !history_) {
      Edit edit{entry.title,entry.folder,{}};
      if(DialogBoxParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(IDD_EDIT_BOOKMARK),window_,
           EditProc,reinterpret_cast<LPARAM>(&edit))!=IDOK) return;
      std::wstring path=edit.folder==entry.folder ? L"" : edit.folder.empty() ? L"/" : edit.folder;
      mutation_=data_.Send(Op::EditBookmark,CefString(path).ToString(),CefString(edit.title).ToString(),entry.id);
      if (!mutation_) SetStatus(NortText(L"Could not save the change.",L"No se pudo guardar el cambio."), true);
      UpdateButtons();
      return;
    }
  }
  if(id==LIB_CLEAR && history_) {
    if(MessageBoxW(window_,NortText(L"Delete all visits saved in this profile? Favorites are kept.",L"\u00bfEliminar todas las visitas guardadas en este perfil? Los favoritos se conservan."),
         NortText(L"Clear history",L"Borrar historial"),MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES) return;
    mutation_=data_.Send(Op::ClearHistory);
  } else if (id==LIB_REMOVE) {
    if (chosen.empty()) return;
    if (chosen.size() > 1 &&
        MessageBoxW(window_,
            (std::to_wstring(chosen.size()) +
             NortText(L" selected entries will be removed. Continue?",
                      L" se eliminar\u00e1n las entradas seleccionadas. \u00bfContinuar?"))
                .c_str(),
            NortText(L"Remove entries", L"Eliminar entradas"),
            MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
      return;
    }
    remove_queue_ = chosen;
    RemoveNext();
    return;
  } else return;
  if (!mutation_) SetStatus(NortText(L"Could not save the change.",L"No se pudo guardar el cambio."), true);
  UpdateButtons();
}

LRESULT CALLBACK LibraryPanel::Keyboard(int code,WPARAM wp,LPARAM lp) {
  if(code>=0 && wp==PM_REMOVE && library_window) {
    auto* m=reinterpret_cast<MSG*>(lp);
    if (m->message>=WM_KEYFIRST && m->message<=WM_KEYLAST &&
        (m->hwnd==library_window || IsChild(library_window,m->hwnd))) {
      if(m->message==WM_KEYDOWN && m->wParam==VK_ESCAPE && GetDlgCtrlID(m->hwnd)==LIB_SEARCH) {
        PostMessageW(library_window,WM_COMMAND,LIB_CLEAR_SEARCH,0);
        m->message=WM_NULL;
      }
      if(m->message==WM_KEYDOWN && m->wParam==VK_RETURN) {
        int id=GetDlgCtrlID(m->hwnd);
        if(id==LIB_ROWS || id==LIB_SEARCH) {
          PostMessageW(library_window,WM_COMMAND,id==LIB_ROWS?LIB_OPEN:LIB_FIND,0);
          m->message=WM_NULL;
        }
      }
      if(m->message==WM_KEYDOWN && m->wParam==VK_DELETE && GetDlgCtrlID(m->hwnd)==LIB_ROWS) {
        PostMessageW(library_window,WM_COMMAND,LIB_REMOVE,0);
        m->message=WM_NULL;
      }
      if(m->message!=WM_NULL && IsDialogMessageW(library_window,m)) m->message=WM_NULL;
    }
  }
  return CallNextHookEx(nullptr,code,wp,lp);
}

INT_PTR CALLBACK LibraryPanel::Dialog(HWND w,UINT m,WPARAM wp,LPARAM lp) {
  auto* p=reinterpret_cast<LibraryPanel*>(GetWindowLongPtrW(w,DWLP_USER));
  if(m==WM_INITDIALOG) {
    p=reinterpret_cast<LibraryPanel*>(lp); SetWindowLongPtrW(w,DWLP_USER,lp);
    p->window_=w; library_window=w; p->theme_.emplace().Init(w,LIB_HEADING);
    const auto title=p->history_?NortText(L"History",L"Historial"):NortText(L"Favorites",L"Favoritos");
    SetWindowTextW(w,(std::wstring(L"NORT \u00b7 ")+title).c_str()); SetDlgItemTextW(w,LIB_HEADING,title);
    Label(w,LIB_EXPORT,L"Export HTML",L"Exportar HTML");
    Label(w,LIB_OPEN,L"Open",L"Abrir"); Label(w,LIB_EDIT,L"Edit",L"Editar");
    Label(w,LIB_REMOVE,L"Remove",L"Eliminar"); Label(w,LIB_CLEAR,L"Clear history",L"Borrar historial");
    Label(w,LIB_FIND,L"Search",L"Buscar"); Label(w,LIB_NEWER,L"Previous",L"Anterior");
    Label(w,LIB_CLEAR_SEARCH,L"Clear",L"Limpiar");
    Label(w,LIB_OLDER,L"Next",L"Siguiente");
    SendDlgItemMessageW(w,LIB_SEARCH,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(
        NortText(L"Search by title or URL",L"Buscar por t\u00edtulo o URL")));
    SendDlgItemMessageW(w,LIB_SEARCH,EM_SETLIMITTEXT,180,0);
    ShowWindow(GetDlgItem(w,p->history_?LIB_EDIT:LIB_CLEAR),SW_HIDE);
    ShowWindow(GetDlgItem(w,LIB_EXPORT),p->history_?SW_HIDE:SW_SHOWNA);
    ShowWindow(GetDlgItem(w,LIB_EMPTY),SW_HIDE);
    ShowWindow(GetDlgItem(w,LIB_CLEAR_SEARCH),SW_HIDE);
    p->hook_=SetWindowsHookExW(WH_GETMESSAGE,Keyboard,nullptr,GetCurrentThreadId());
    return TRUE;
  }
  if(!p) return FALSE;
  switch(m) {
    case WM_ERASEBKGND: {
      if (!p->theme_) return FALSE;
      RECT area{};
      GetClientRect(w, &area);
      mono::Backdrop(reinterpret_cast<HDC>(wp), area, p->theme_->palette);
      return TRUE;
    }
    case WM_CTLCOLORDLG: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX:
      return p->theme_->Colors(m,wp,lp,LIB_HEADING);
    case WM_CTLCOLORSTATIC: {
      const auto control = reinterpret_cast<HWND>(lp);
      if (p->error_ && control && GetDlgCtrlID(control) == LIB_STATUS) {
        const auto dc = reinterpret_cast<HDC>(wp);
        SetBkColor(dc, p->theme_->palette.canvas);
        SetTextColor(dc, p->theme_->palette.danger);
        return reinterpret_cast<INT_PTR>(mono::Brush(p->theme_->palette.canvas));
      }
      return p->theme_->Colors(m,wp,lp,LIB_HEADING);
    }
    case WM_SETTINGCHANGE:
      if (p->theme_) { p->theme_->Init(w,LIB_HEADING); InvalidateRect(w,nullptr,TRUE); }
      return TRUE;
    case WM_MEASUREITEM: {
      auto* item=reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
      if(item->CtlID!=LIB_ROWS) break;
      const size_t i=item->itemID;
      const bool group = i < p->display_.size() && p->display_[i].group;
      item->itemHeight=Px(w,group ? mono::Row_::kGroup : mono::Row_::kDouble);
      return TRUE;
    }
    case WM_DRAWITEM: {
      const auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
      if (d.CtlType==ODT_BUTTON) { p->theme_->Button(d,LIB_OPEN); return TRUE; }
      if (d.CtlID==LIB_EMPTY) {
        RECT area = d.rcItem;
        mono::Fill(d.hDC, area, p->theme_->palette.canvas);
        mono::Card(d.hDC, area, p->theme_->palette, static_cast<int>(GetDpiForWindow(w)));
        if (p->loading_) {
          // Stable rows: the list does not jump when the reply lands.
          mono::Skeleton(d.hDC, area, p->theme_->palette, static_cast<int>(GetDpiForWindow(w)), 4);
          return TRUE;
        }
        InflateRect(&area, -Px(w,16), 0);
        const int offset = std::max<int>(0, (area.bottom-area.top-Px(w,120))/2);
        area.top += offset;
        if (p->error_ && p->entries_.empty()) {
          mono::ErrorState(d.hDC, area,
              NortText(L"Local data is unavailable", L"Los datos locales no est\u00e1n disponibles"),
              NortText(L"The storage worker did not reply. Your profile is untouched; reopen this panel to read it again.",
                       L"El almacenamiento local no respondi\u00f3. Tu perfil sigue intacto; vuelve a abrir este panel para leerlo de nuevo."),
              p->theme_->palette, p->theme_->fonts, static_cast<int>(GetDpiForWindow(w)));
          return TRUE;
        }
        p->theme_->Empty(d.hDC, area,
            p->search_.empty() ? NortText(L"Nothing here yet", L"Todav\u00eda no hay nada")
                               : NortText(L"No matches", L"Sin resultados"),
            p->search_.empty()
                ? NortText(L"Pages you visit appear here, grouped by day and kept only in this profile.",
                           L"Las p\u00e1ginas que visitas aparecen aqu\u00ed, agrupadas por d\u00eda y solo en este perfil.")
                : NortText(L"Try a shorter word, or clear the search to see everything saved in this profile.",
                           L"Prueba una palabra m\u00e1s corta o borra la b\u00fasqueda para ver todo lo guardado en este perfil."),
            p->search_.empty() ? (p->history_ ? mono::Icon::History : mono::Icon::Star)
                               : mono::Icon::Search);
        return TRUE;
      }
      if(d.CtlID!=LIB_ROWS || d.itemID>=p->display_.size()) return FALSE;
      const auto& shown=p->display_[d.itemID];
      const auto& palette=p->theme_->palette;
      const int dpi=static_cast<int>(GetDpiForWindow(w));
      mono::Fill(d.hDC,d.rcItem,palette.surface);
      if (shown.group) {
        RECT area=d.rcItem;
        mono::SectionHeader(d.hDC,area,shown.label,L"",palette,p->theme_->fonts,dpi);
        return TRUE;
      }
      const auto& e=p->entries_[shown.entry];
      mono::RowState state;
      state.selected=(d.itemState & ODS_SELECTED)!=0;
      state.focused=(d.itemState & ODS_FOCUS)!=0;
      state.hovered=slate::Hot(d.hwndItem);
      state.chevron=true;
      RECT area=d.rcItem;
      InflateRect(&area,-Px(w,2),0);
      mono::ListRow(d.hDC,area,state,e.title,e.detail,
                    p->history_ ? std::wstring() : e.folder,mono::Tone::Neutral,
                    e.host,palette,p->theme_->fonts,dpi);
      return TRUE;
    }
    case WM_COMMAND: {
      auto id=LOWORD(wp);
      if(id==IDCANCEL) { DestroyWindow(w); return TRUE; }
      if(id==LIB_ROWS && HIWORD(wp)==LBN_SELCHANGE) {p->UpdateButtons(); return TRUE;}
      if(id==LIB_ROWS && HIWORD(wp)==LBN_DBLCLK) {p->SelectAction(LIB_OPEN);return TRUE;}
      if (HIWORD(wp)==BN_CLICKED) { p->SelectAction(id); return TRUE; }
      break;
    }
    case WM_CLOSE: DestroyWindow(w); return TRUE;
    case WM_NCDESTROY:
      if (p->hook_) UnhookWindowsHookEx(p->hook_);
      p->hook_=nullptr; library_window=nullptr; p->window_=nullptr; p->request_=0;
      p->remove_queue_.clear();
      p->theme_.reset(); return FALSE;
  }
  return FALSE;
}
