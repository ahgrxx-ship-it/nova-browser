#include "library_panel.h"
#include "library_ids.h"
#include "profiles.h"
#include "slate_tokens.h"
#include "include/cef_parser.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <string_view>

namespace {
using namespace nort::slate;
thread_local HWND library_window = nullptr;
int Px(HWND w, int value) { return MulDiv(value, GetDpiForWindow(w), 96); }
bool HighContrast() {
  HIGHCONTRASTW setting{sizeof(setting)};
  return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(setting), &setting, 0) &&
         (setting.dwFlags & HCF_HIGHCONTRASTON);
}
void DarkCaption(HWND w) {
  BOOL dark = !HighContrast();
  DwmSetWindowAttribute(w, 20, &dark, sizeof(dark));
}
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
void Button(const DRAWITEMSTRUCT& item) {
  const bool high = HighContrast();
  const bool active = (item.itemState & (ODS_FOCUS | ODS_SELECTED | ODS_HOTLIGHT)) != 0;
  const bool off = (item.itemState & ODS_DISABLED) != 0;
  HDC dc = item.hDC;
  int saved = SaveDC(dc);
  const RECT r = item.rcItem;
  HBRUSH backdrop = CreateSolidBrush(high ? GetSysColor(COLOR_WINDOW) : kBackground);
  FillRect(dc, &r, backdrop); DeleteObject(backdrop);
  HBRUSH fill = CreateSolidBrush(high ? GetSysColor(COLOR_BTNFACE) : active ? kElevated : kSurface);
  HPEN pen = CreatePen(PS_SOLID, 1, high ? GetSysColor(COLOR_BTNTEXT) : active ? kMuted : kBorder);
  SelectObject(dc, fill); SelectObject(dc, pen);
  int radius = Px(item.hwndItem, 10);
  RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);
  SetBkMode(dc,TRANSPARENT);
  SetTextColor(dc, high ? GetSysColor(off ? COLOR_GRAYTEXT : COLOR_BTNTEXT) : off ? kMuted : kText);
  std::array<wchar_t,96> label{};
  GetWindowTextW(item.hwndItem,label.data(),static_cast<int>(label.size()));
  RECT text=r;
  DrawTextW(dc,label.data(),-1,&text,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
  if (item.itemState & ODS_FOCUS) { InflateRect(&text,-3,-3); DrawFocusRect(dc,&text); }
  RestoreDC(dc,saved); DeleteObject(fill); DeleteObject(pen);
}
INT_PTR Colors(UINT message, WPARAM wp, HBRUSH bg, HBRUSH field) {
  if (HighContrast()) return FALSE;
  if (message == WM_CTLCOLORDLG) return reinterpret_cast<INT_PTR>(bg);
  bool input = message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX;
  HDC dc = reinterpret_cast<HDC>(wp);
  SetTextColor(dc,kText);
  SetBkColor(dc,input ? kSurface : kBackground);
  return reinterpret_cast<INT_PTR>(input ? field : bg);
}
struct Edit { std::wstring title, folder; HBRUSH bg, field; };
INT_PTR CALLBACK EditProc(HWND w,UINT m,WPARAM wp,LPARAM lp) {
  auto* e = reinterpret_cast<Edit*>(GetWindowLongPtrW(w,DWLP_USER));
  if (m == WM_INITDIALOG) {
    e = reinterpret_cast<Edit*>(lp);
    SetWindowLongPtrW(w,DWLP_USER,lp); DarkCaption(w);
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
    case WM_DRAWITEM: Button(*reinterpret_cast<DRAWITEMSTRUCT*>(lp)); return TRUE;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORDLG: case WM_CTLCOLOREDIT: return Colors(m,wp,e->bg,e->field);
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
  entries_.clear(); cursors_={BrowserData::kFirstPage}; search_.clear();
  more_=false; request_=0;
  HWND w=CreateDialogParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(IDD_LIBRARY),owner,
                            Dialog,reinterpret_cast<LPARAM>(this));
  if (w) {
    ShowWindow(w,SW_SHOW); SetForegroundWindow(w); SetFocus(GetDlgItem(w,LIB_SEARCH));
    if (mutation_) UpdateButtons(); else Query();
  }
}

void LibraryPanel::UpdateButtons() {
  bool ready = !request_ && !mutation_;
  auto selected = SendDlgItemMessageW(window_,LIB_ROWS,LB_GETCURSEL,0,0);
  bool valid = selected >= 0 && static_cast<size_t>(selected)<entries_.size();
  for (int id : {LIB_OPEN, LIB_EDIT, LIB_REMOVE}) EnableWindow(GetDlgItem(window_,id), ready&&valid);
  EnableWindow(GetDlgItem(window_,LIB_CLEAR),ready);
  EnableWindow(GetDlgItem(window_,LIB_NEWER),ready&&cursors_.size()>1);
  EnableWindow(GetDlgItem(window_,LIB_OLDER),ready&&more_);
  EnableWindow(GetDlgItem(window_,LIB_FIND),!mutation_);
}

void LibraryPanel::Query() {
  request_=data_.Send(history_ ? BrowserData::Op::History : BrowserData::Op::Bookmarks,
                      {},CefString(search_).ToString(),cursors_.back());
  // Never leave the previous query's rows actionable after a failed request.
  SendDlgItemMessageW(window_,LIB_ROWS,LB_RESETCONTENT,0,0); entries_.clear(); more_=false;
  SetDlgItemTextW(window_,LIB_STATUS,request_ ? NortText(L"Loading\u2026",L"Cargando\u2026") :
                 NortText(L"Could not read local data.",L"No se pudieron leer los datos locales."));
  UpdateButtons();
}

bool LibraryPanel::Reply(std::uint32_t serial,CefRefPtr<CefDictionaryValue> reply) {
  if (!serial || (serial != mutation_ && (!window_ || serial != request_))) return false;
  if (serial == mutation_) {
    mutation_=0;
    if (reply->GetBool("ok")) {
      // A write can outlive its panel or complete after another library view opens.
      changed_();
      if (window_) Query();
      return true;
    }
    if (!window_) return false;
  } else {
    request_=0;
    if (reply->GetBool("ok")) {
      auto rows=reply->GetList("rows");
      if (rows) { Populate(rows); return true; }
    }
  }
  SetDlgItemTextW(window_,LIB_STATUS,NortText(L"The operation failed. Try again.",L"La operaci\u00f3n fall\u00f3. Vuelve a intentarlo."));
  UpdateButtons(); return true;
}

void LibraryPanel::Populate(CefRefPtr<CefListValue> rows) {
  constexpr size_t page_size=12;
  more_=rows->GetSize()>page_size;
  HWND list=GetDlgItem(window_,LIB_ROWS);
  SendMessageW(list,WM_SETREDRAW,FALSE,0); SendMessageW(list,LB_RESETCONTENT,0,0);
  entries_.clear();
  for(size_t i=0;i<std::min(rows->GetSize(),page_size);++i) {
    auto row=rows->GetDictionary(i); if (!row) continue;
    auto raw=row->GetString("id").ToString();
    std::int64_t id=0;
    if(std::from_chars(raw.data(),raw.data()+raw.size(),id).ec!=std::errc() || id<=0) continue;
    auto url=row->GetString("url");
    auto title=row->GetString("title").ToWString();
    if (title.empty()) title=url.ToWString();
    auto date=row->GetString("date").ToWString(); auto folder=row->GetString("folder").ToWString();
    CefURLParts parts; std::wstring detail;
    if(CefParseURL(url,parts)) detail=CefString(&parts.host).ToWString();
    if (history_ && date.size()>=16) detail+=L"   \u00b7   "+date.substr(11,5);
    if (!history_ && !folder.empty()) detail+=L"   \u00b7   "+folder;
    std::wstring day=history_ ? date.substr(0,10) : L"";
    entries_.push_back({id,url.ToWString(),title,detail,day,folder});
    std::wstring accessible=title+L", "+detail+(history_ ? L", "+day : L"");
    SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(accessible.c_str()));
  }
  if(entries_.empty() && cursors_.size()>1) {
    SendMessageW(list,WM_SETREDRAW,TRUE,0); cursors_.pop_back(); Query(); return;
  }
  if (!entries_.empty()) SendMessageW(list,LB_SETCURSEL,0,0);
  SendMessageW(list,WM_SETREDRAW,TRUE,0); InvalidateRect(list,nullptr,TRUE);
  std::wstring status;
  if (entries_.empty()) status= search_.empty() ? NortText(L"No entries yet.",L"Todav\u00eda no hay entradas.") : NortText(L"No matches.",L"Sin resultados.");
  else status=std::wstring(NortText(L"Page ",L"P\u00e1gina "))+std::to_wstring(cursors_.size());
  SetDlgItemTextW(window_,LIB_STATUS,status.c_str()); UpdateButtons();
}

void LibraryPanel::SelectAction(int id) {
  if (mutation_) return;
  using Op=BrowserData::Op;
  if(id==LIB_FIND) {
    search_=Read(window_,LIB_SEARCH,180); cursors_={BrowserData::kFirstPage}; Query(); return;
  }
  if(request_) return;
  if(id==LIB_OLDER && more_ && !entries_.empty()) { cursors_.push_back(entries_.back().id); Query(); return; }
  if(id==LIB_NEWER && cursors_.size()>1) { cursors_.pop_back(); Query(); return; }
  if(id==LIB_CLEAR && history_) {
    if(MessageBoxW(window_,NortText(L"Delete all visits saved in this profile?",L"\u00bfEliminar todas las visitas guardadas en este perfil?"),
         NortText(L"Clear history",L"Borrar historial"),MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES) return;
    mutation_=data_.Send(Op::ClearHistory);
  } else {
    auto idx=SendDlgItemMessageW(window_,LIB_ROWS,LB_GETCURSEL,0,0);
    if(idx<0 || static_cast<size_t>(idx)>=entries_.size()) return;
    const auto entry=entries_[idx];
    if(id==LIB_OPEN) { DestroyWindow(window_); open_(entry.url); return; }
    if(id==LIB_EDIT && !history_) {
      Edit edit{entry.title,entry.folder,background_,surface_};
      if(DialogBoxParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(IDD_EDIT_BOOKMARK),window_,
           EditProc,reinterpret_cast<LPARAM>(&edit))!=IDOK) return;
      std::wstring path=edit.folder==entry.folder ? L"" : edit.folder.empty() ? L"/" : edit.folder;
      mutation_=data_.Send(Op::EditBookmark,CefString(path).ToString(),CefString(edit.title).ToString(),entry.id);
    } else if(id==LIB_REMOVE) {
      mutation_=data_.Send(history_?Op::RemoveVisit:Op::RemoveBookmark,{},{},entry.id);
    } else return;
  }
  if (!mutation_) SetDlgItemTextW(window_,LIB_STATUS,NortText(L"Could not save the change.",L"No se pudo guardar el cambio."));
  UpdateButtons();
}

LRESULT CALLBACK LibraryPanel::Keyboard(int code,WPARAM wp,LPARAM lp) {
  if(code>=0 && wp==PM_REMOVE && library_window) {
    auto* m=reinterpret_cast<MSG*>(lp);
    if (m->message>=WM_KEYFIRST && m->message<=WM_KEYLAST &&
        (m->hwnd==library_window || IsChild(library_window,m->hwnd))) {
      if(m->message==WM_KEYDOWN && m->wParam==VK_RETURN) {
        int id=GetDlgCtrlID(m->hwnd);
        if(id==LIB_ROWS || id==LIB_SEARCH) {
          PostMessageW(library_window,WM_COMMAND,id==LIB_ROWS?LIB_OPEN:LIB_FIND,0);
          m->message=WM_NULL;
        }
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
    p->window_=w; library_window=w; DarkCaption(w);
    p->background_=CreateSolidBrush(kBackground); p->surface_=CreateSolidBrush(kSurface);
    p->heading_=CreateFontW(-Px(w,23),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,kTypeface);
    SendDlgItemMessageW(w,LIB_HEADING,WM_SETFONT,reinterpret_cast<WPARAM>(p->heading_),TRUE);
    const auto title=p->history_?NortText(L"History",L"Historial"):NortText(L"Favorites",L"Favoritos");
    SetWindowTextW(w,(std::wstring(L"NORT \u00b7 ")+title).c_str()); SetDlgItemTextW(w,LIB_HEADING,title);
    Label(w,LIB_OPEN,L"Open",L"Abrir"); Label(w,LIB_EDIT,L"Edit",L"Editar");
    Label(w,LIB_REMOVE,L"Remove",L"Eliminar"); Label(w,LIB_CLEAR,L"Clear history",L"Borrar historial");
    Label(w,LIB_FIND,L"Search",L"Buscar"); Label(w,LIB_NEWER,L"Previous",L"Anterior");
    Label(w,LIB_OLDER,L"Next",L"Siguiente");
    SendDlgItemMessageW(w,LIB_SEARCH,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(
        NortText(L"Search by title or URL",L"Buscar por t\u00edtulo o URL")));
    SendDlgItemMessageW(w,LIB_SEARCH,EM_SETLIMITTEXT,180,0);
    ShowWindow(GetDlgItem(w,p->history_?LIB_EDIT:LIB_CLEAR),SW_HIDE);
    p->hook_=SetWindowsHookExW(WH_GETMESSAGE,Keyboard,nullptr,GetCurrentThreadId());
    return TRUE;
  }
  if(!p) return FALSE;
  switch(m) {
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORDLG: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX:
      return Colors(m,wp,p->background_,p->surface_);
    case WM_MEASUREITEM: {
      auto* item=reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
      if(item->CtlID!=LIB_ROWS) break;
      size_t i=item->itemID;
      const bool header=p->history_ && i<p->entries_.size() && (!i || p->entries_[i].day!=p->entries_[i-1].day);
      item->itemHeight=Px(w,header ? 70 : 48); return TRUE;
    }
    case WM_DRAWITEM: {
      const auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
      if (d.CtlType==ODT_BUTTON) { Button(d); return TRUE; }
      if(d.CtlID!=LIB_ROWS || d.itemID>=p->entries_.size()) return FALSE;
      const auto& e=p->entries_[d.itemID]; RECT area=d.rcItem;
      const bool high=HighContrast(), selected=(d.itemState & ODS_SELECTED)!=0;
      int saved=SaveDC(d.hDC); SetBkMode(d.hDC,TRANSPARENT);
      HBRUSH bg=CreateSolidBrush(high?GetSysColor(COLOR_WINDOW):kSurface);
      FillRect(d.hDC,&area,bg); DeleteObject(bg);
      RECT line=area; line.left+=Px(w,10); line.right-=Px(w,8);
      auto draw=[&](const std::wstring& s,int height,COLORREF color){
        line.bottom=line.top+Px(w,height); SetTextColor(d.hDC,color);
        DrawTextW(d.hDC,s.c_str(),-1,&line,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
        line.top=line.bottom;
      };
      if (p->history_ && (!d.itemID || e.day!=p->entries_[d.itemID-1].day)) {
        draw(e.day,22,high?GetSysColor(COLOR_WINDOWTEXT):kMuted); area.top=line.top;
      }
      if(selected) {
        HBRUSH mark=CreateSolidBrush(high?GetSysColor(COLOR_HIGHLIGHT):kElevated);
        FillRect(d.hDC,&area,mark); DeleteObject(mark);
      }
      auto color=GetSysColor(selected?COLOR_HIGHLIGHTTEXT:COLOR_WINDOWTEXT);
      line.top+=Px(w,3); draw(e.title,23,high?color:kText); draw(e.detail,18,high?color:kMuted);
      if(d.itemState & ODS_FOCUS) DrawFocusRect(d.hDC,&area);
      RestoreDC(d.hDC,saved); return TRUE;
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
      if(p->heading_) DeleteObject(p->heading_);
      if(p->background_) DeleteObject(p->background_);
      if(p->surface_) DeleteObject(p->surface_);
      p->heading_=nullptr; p->background_=p->surface_=nullptr; return FALSE;
  }
  return FALSE;
}
