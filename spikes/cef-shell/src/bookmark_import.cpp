#include "bookmark_import.h"
#include <commdlg.h>
#include <vector>

namespace {
struct Review {
  CefRefPtr<CefListValue> items;
  int skipped;
  std::string selection;
};
INT_PTR CALLBACK PreviewDialog(HWND dlg, UINT message, WPARAM wp, LPARAM lp) {
  auto* review = reinterpret_cast<Review*>(GetWindowLongPtrW(dlg,DWLP_USER));
  if (message == WM_INITDIALOG) {
    review = reinterpret_cast<Review*>(lp);
    SetWindowLongPtrW(dlg,DWLP_USER,lp);
    const auto total = review->items->GetSize();
    const auto summary = std::to_wstring(total) + L" compatible, " +
      std::to_wstring(review->skipped) + L" skipped. Select favorites to import.";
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
    return TRUE;
  }
  if (message != WM_COMMAND || !review) return FALSE;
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
  wchar_t file[32768]{};
  OPENFILENAMEW picker{};
  picker.lStructSize=sizeof(picker); picker.hwndOwner=owner;
  picker.lpstrFilter=L"Chrome bookmarks (*.html;*.htm)\0*.html;*.htm\0";
  picker.lpstrFile=file; picker.nMaxFile=32768;
  picker.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
  if (GetOpenFileNameW(&picker) && !data.Send(BrowserData::Op::PreviewImport,CefString(file).ToString()))
    MessageBoxW(owner,L"Could not queue the import.",L"NORT",MB_OK|MB_ICONERROR);
}
void ReviewBookmarkImport(HWND owner, BrowserData& data, int serial, CefRefPtr<CefDictionaryValue> preview) {
  Review review{preview->GetList("items"),preview->GetInt("skipped"),{}};
  if (!review.items) return;
  const auto result=DialogBoxParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(120),
      owner,PreviewDialog,reinterpret_cast<LPARAM>(&review));
  const auto op=result==IDOK ? BrowserData::Op::ApplyImport : BrowserData::Op::CancelImport;
  if (!data.Send(op,review.selection,{},serial))
    MessageBoxW(owner,L"Could not finish the import.",L"NORT",MB_OK|MB_ICONERROR);
}
