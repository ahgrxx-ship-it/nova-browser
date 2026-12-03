#include "bookmark_import.h"
#include "profiles.h"
#include "slate_dialog.h"
#include <commdlg.h>
#include <vector>

namespace {
INT_PTR CALLBACK MigrationDialog(HWND dlg,UINT message,WPARAM wp,LPARAM lp) {
  auto* theme=reinterpret_cast<slate::Theme*>(GetWindowLongPtrW(dlg,DWLP_USER));
  if(message==WM_INITDIALOG) {
    theme=reinterpret_cast<slate::Theme*>(lp);SetWindowLongPtrW(dlg,DWLP_USER,lp);theme->Init(dlg,371);
    SetWindowTextW(dlg,NortText(L"NORT · Bring your favorites",L"NORT · Trae tus favoritos"));
    SetDlgItemTextW(dlg,371,NortText(L"From Chrome to NORT",L"De Chrome a NORT"));
    SetDlgItemTextW(dlg,372,NortText(L"1   Export in Chrome",L"1   Exporta desde Chrome"));
    SetDlgItemTextW(dlg,373,NortText(L"Open Chrome's bookmark manager, choose its menu and Export bookmarks. Save the HTML file.",L"Abre el administrador de favoritos de Chrome. En su menú elige Exportar favoritos y guarda el archivo HTML."));
    SetDlgItemTextW(dlg,374,NortText(L"2   Choose and review",L"2   Elige y revisa"));
    SetDlgItemTextW(dlg,375,NortText(L"Choose the HTML export or a Chrome Bookmarks JSON file you provide. Review folders and select favorites before confirming.",L"Elige el HTML exportado o un archivo Bookmarks JSON de Chrome que proporciones. Revisa las carpetas y selecciona los favoritos antes de confirmar."));
    SetDlgItemTextW(dlg,376,NortText(L"Your Chrome data stays unchanged. Passwords, cookies and protected credentials are not imported.",L"Los datos originales de Chrome no se modifican. No se importan contraseñas, cookies ni credenciales protegidas."));
    SetDlgItemTextW(dlg,IDOK,NortText(L"Choose bookmark file",L"Elegir archivo de favoritos"));
    SetDlgItemTextW(dlg,IDCANCEL,NortText(L"Cancel",L"Cancelar"));return TRUE;
  }
  if(!theme)return FALSE;
  if(message==WM_ERASEBKGND){RECT area{};GetClientRect(dlg,&area);
    nort::mono::Backdrop(reinterpret_cast<HDC>(wp),area,theme->palette);return TRUE;}
  if(const auto color=theme->Colors(message,wp,lp,371))return color;
  if(message==WM_DRAWITEM){theme->Button(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;}
  if(message==WM_CLOSE){EndDialog(dlg,IDCANCEL);return TRUE;}
  if(message==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL)){EndDialog(dlg,LOWORD(wp));return TRUE;}
  return FALSE;
}
struct Review {
  CefRefPtr<CefListValue> items;
  int skipped;
  std::string selection;
  slate::Theme theme;
};
INT_PTR CALLBACK PreviewDialog(HWND dlg, UINT message, WPARAM wp, LPARAM lp) {
  auto* review = reinterpret_cast<Review*>(GetWindowLongPtrW(dlg,DWLP_USER));
  if (message == WM_INITDIALOG) {
    review = reinterpret_cast<Review*>(lp);
    SetWindowLongPtrW(dlg,DWLP_USER,lp);
    review->theme.Init(dlg,131);
    SetWindowTextW(dlg,NortText(L"NORT · Import",L"NORT · Importación"));
    SetDlgItemTextW(dlg,131,NortText(L"Import favorites",L"Importar favoritos"));
    SendDlgItemMessageW(dlg,122,LB_SETITEMHEIGHT,0,slate::Px(dlg,40));
    SetDlgItemTextW(dlg,IDOK,NortText(L"Import selected",L"Importar selección"));
    SetDlgItemTextW(dlg,IDCANCEL,NortText(L"Cancel",L"Cancelar"));
    SendDlgItemMessageW(dlg,122,LB_SETITEMHEIGHT,0,slate::Px(dlg,34));
    const auto total = review->items->GetSize();
    const auto summary = std::to_wstring(total) + NortText(L" compatible, ",L" compatibles, ") +
      std::to_wstring(review->skipped) + NortText(L" skipped. Select the favorites to keep.",L" omitidos. Selecciona los favoritos que quieras conservar.");
    SetDlgItemTextW(dlg,121,summary.c_str());
    for (size_t i=0;i<total;++i) {
      auto item = review->items->GetDictionary(i);
      std::wstring label;
      auto folders = item->GetList("folder");
      for (size_t j=0;j<folders->GetSize();++j) label += folders->GetString(j).ToWString()+L" / ";
      label += item->GetString("title").ToWString()+L"   "+item->GetString("url").ToWString();
      if (SendDlgItemMessageW(dlg,122,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str())) < 0) {
        EndDialog(dlg,IDCANCEL); return TRUE;
      }
    }
    SendDlgItemMessageW(dlg,122,LB_SETSEL,TRUE,-1);
    EnableWindow(GetDlgItem(dlg,IDOK),total!=0);
    return TRUE;
  }
  if (!review) return FALSE;
  if (message==WM_ERASEBKGND) { RECT area{}; GetClientRect(dlg,&area);
    nort::mono::Backdrop(reinterpret_cast<HDC>(wp),area,review->theme.palette); return TRUE; }
  if (const auto color=review->theme.Colors(message,wp,lp,131)) return color;
  if (message==WM_DRAWITEM) {
    const auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
    if (d.CtlType==ODT_BUTTON) review->theme.Button(d);
    else if (d.CtlID==122 && d.itemID!=static_cast<UINT>(-1)) {
      auto label=slate::RowText(d.hwndItem,d.itemID);
      const auto split=label.rfind(L"   ");
      review->theme.Row(d,label.substr(0,split),split==std::wstring::npos ? L"" : label.substr(split+3));
    }
    return TRUE;
  }
  if (message != WM_COMMAND) return FALSE;
  if (LOWORD(wp)==122 && HIWORD(wp)==LBN_SELCHANGE) {
    EnableWindow(GetDlgItem(dlg,IDOK),SendDlgItemMessageW(dlg,122,LB_GETSELCOUNT,0,0)>0);
    return TRUE;
  }
  if (LOWORD(wp)==IDOK) {
    review->selection = "[";
    for (size_t i=0;i<review->items->GetSize();++i) {
      if (SendDlgItemMessageW(dlg,122,LB_GETSEL,i,0) != 1) continue;
      if (review->selection.size()>1) review->selection += ",";
      review->selection += std::to_string(i);
    }
    review->selection += "]";
    EndDialog(dlg,IDOK); return TRUE;
  }
  if (LOWORD(wp)==IDCANCEL) { EndDialog(dlg,IDCANCEL); return TRUE; }
  return FALSE;
}
}
void ChooseBookmarkFile(HWND owner, BrowserData& data) {
  slate::Theme theme;
  if(DialogBoxParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(370),owner,
                    MigrationDialog,reinterpret_cast<LPARAM>(&theme))!=IDOK)return;
  wchar_t file[32768]{};
  OPENFILENAMEW picker{};
  picker.lStructSize=sizeof(picker); picker.hwndOwner=owner;
  picker.lpstrFilter=NortText(L"Bookmark exports (*.html;*.htm;*.json)\0*.html;*.htm;*.json\0Chrome Bookmarks file\0Bookmarks\0",
                              L"Favoritos exportados (*.html;*.htm;*.json)\0*.html;*.htm;*.json\0Archivo Bookmarks de Chrome\0Bookmarks\0");
  picker.lpstrFile=file; picker.nMaxFile=32768;
  picker.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
  if (GetOpenFileNameW(&picker) && !data.Send(BrowserData::Op::PreviewImport,CefString(file).ToString()))
    MessageBoxW(owner,NortText(L"Could not queue the import.",L"No se pudo iniciar la importación."),L"NORT",MB_OK|MB_ICONERROR);
}
void ReviewBookmarkImport(HWND owner, BrowserData& data, int serial, CefRefPtr<CefDictionaryValue> preview) {
  Review review{preview->GetList("items"),preview->GetInt("skipped"),{},{}};
  if (!review.items) return;
  const auto result=DialogBoxParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(120),
      owner,PreviewDialog,reinterpret_cast<LPARAM>(&review));
  const auto op=result==IDOK ? BrowserData::Op::ApplyImport : BrowserData::Op::CancelImport;
  if (!data.Send(op,review.selection,{},serial))
    MessageBoxW(owner,NortText(L"Could not finish the import.",L"No se pudo completar la importación."),L"NORT",MB_OK|MB_ICONERROR);
}
