#include "download_manager.h"
#include "folder_picker.h"
#include "profiles.h"
#include "include/cef_parser.h"
#include <shlobj.h>
#include <wrl/client.h>
#include <algorithm>

namespace {
namespace mono = ::nort::mono;
constexpr int kList=242, kFolder=244, kCancel=245, kReveal=246, kSave=247, kNewer=248, kOlder=249,
              kSubtitle=250, kEmpty=251;
constexpr size_t kPage=12;
const wchar_t* T(const wchar_t* en,const wchar_t* es) {return NortText(en,es);}
std::wstring Bytes(std::int64_t n) {
  if(n<1024) return std::to_wstring(n)+L" B";
  if(n<1024*1024) return std::to_wstring(n/1024)+L" KiB";
  return std::to_wstring(n/(1024*1024))+L" MiB";
}
std::wstring DefaultFolder() {
  PWSTR raw=nullptr;
  if(FAILED(SHGetKnownFolderPath(FOLDERID_Downloads,KF_FLAG_DEFAULT,nullptr,&raw)))return {};
  std::wstring path(raw);
  CoTaskMemFree(raw);
  return path;
}
bool Reveal(const std::wstring& path) {
  if(path.size()<4 || path[1]!=L':' || path[2]!=L'\\' || path.find(L':',2)!=std::wstring::npos) return false;
  if(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES)return false;
  PIDLIST_ABSOLUTE item=ILCreateFromPathW(path.c_str());
  if(!item)return false;
  const HRESULT result=SHOpenFolderAndSelectItems(item,0,nullptr,0);
  ILFree(item);return SUCCEEDED(result);
}
std::int64_t Key(CefRefPtr<CefDownloadItem> item) {return static_cast<std::int64_t>(item->GetId())+1;}
}
DownloadManager::~DownloadManager(){ if(panel_)DestroyWindow(panel_); }
std::uint32_t DownloadManager::Send(const char* command,std::int64_t key,const char* field,const CefString& value) {
  auto d=CefDictionaryValue::Create();
  d->SetString("action",command);
  if(field)d->SetString(field,value);
  auto payload=CefValue::Create();payload->SetDictionary(d);
  return data_.Send(BrowserData::Op::Download,CefWriteJSON(payload,JSON_WRITER_DEFAULT).ToString(),{},key);
}
void DownloadManager::Query() {
  if(cursors_.empty())cursors_.push_back(std::to_string(BrowserData::kFirstPage));
  query_=Send("list",BrowserData::kFirstPage,"before",cursors_.back());
  if(!query_)error_=T(L"Storage unavailable",L"Almacenamiento no disponible");
}
void DownloadManager::Show() {
  if(!panel_) {
    panel_=CreateDialogParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(240),shell_.Window(),
                              DialogProc,reinterpret_cast<LPARAM>(this));
    if(!panel_)return;
  }
  error_.clear();
  Query();Refresh();
  RECT panel_bounds{};
  GetWindowRect(panel_,&panel_bounds);
  const auto anchor=shell_.LibraryAnchor();
  MONITORINFO monitor{sizeof(monitor)};
  if (GetMonitorInfoW(MonitorFromWindow(shell_.Window(),MONITOR_DEFAULTTONEAREST),&monitor)) {
    const int width=panel_bounds.right-panel_bounds.left;
    const int height=panel_bounds.bottom-panel_bounds.top;
    const int left=std::max<int>(monitor.rcWork.left,std::min<int>(anchor.x-width,monitor.rcWork.right-width));
    const int top=std::max<int>(monitor.rcWork.top,std::min<int>(anchor.y,monitor.rcWork.bottom-height));
    SetWindowPos(panel_,nullptr,left,top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
  }
  if (!mono::Fade(panel_, true)) ShowWindow(panel_,SW_SHOWNORMAL);
  SetForegroundWindow(panel_);
}
void DownloadManager::ChooseFolder() {
  Show();
  if(panel_) Action(kFolder);
}
bool DownloadManager::Offer(int browser_id,CefRefPtr<CefDownloadItem> item,const CefString& suggested,
                            CefRefPtr<CefBeforeDownloadCallback> accept) {
  if(!item || !item->IsValid() || live_.size()>=8 || !accept ||
     waiting_close_.count(-1) || waiting_close_.count(browser_id))return false;
  CefURLParts parts;
  if(!CefParseURL(item->GetURL(),parts) || !(CefString(&parts.scheme)=="https" || CefString(&parts.scheme)=="http") ||
     !CefString(&parts.username).empty() || !CefString(&parts.password).empty() ||
     CefString(&parts.host).empty() || CefString(&parts.host)=="nort.invalid")return false;
  auto [it,added]=live_.try_emplace(Key(item));
  if(!added)return false;
  auto& t=it->second;
  t.browser_id=browser_id;
  t.name=suggested.empty()?L"download":suggested.ToWString();
  // Untrusted server-suggested names are validated again by the storage worker.
  // Reject control characters before displaying the prompt.
  if(t.name.size()>160 || t.name.find_first_of(L"<>:\"/\\|?*")!=std::wstring::npos ||
     std::any_of(t.name.begin(),t.name.end(),[](wchar_t c){return c<32 || (c>=0x202a && c<=0x202e) || (c>=0x2066 && c<=0x2069);})) {
    live_.erase(it);return false;
  }
  t.origin=CefString(&parts.host).ToWString();
  // The storage worker keeps only the host of this origin for the privacy
  // inventory; paths and query strings never reach the profile.
  t.source=CefString(&parts.scheme).ToString()+"://"+CefString(&parts.host).ToString();
  t.accept=accept;t.total=item->GetTotalBytes();
  Show();
  if(!panel_) {live_.erase(it);return false;}
  const auto row = std::find_if(rows_.begin(), rows_.end(), [&](const Row& candidate) {
    return candidate.key == Key(item);
  });
  if (row != rows_.end()) {
    SendDlgItemMessageW(panel_, kList, LB_SETCURSEL, row - rows_.begin(), 0);
    Buttons();
  }
  return true;
}
void DownloadManager::Finish(std::int64_t key,const char* state) {
  auto it=live_.find(key);
  if(it==live_.end() || it->second.phase==Phase::Finishing)return;
  const bool submitted = it->second.phase != Phase::Offered;
  it->second.phase=Phase::Finishing;
  it->second.control=nullptr;it->second.accept=nullptr;
  if (!submitted) {
    live_.erase(it);
  } else if (!Send(state, key)) {
    // The bounded Rust queue is full. A worker reply will free capacity.
    it->second.unsent_result = state;
  }
  Refresh();
  ResumeClose();
}
void DownloadManager::RetryFinalizations() {
  for (auto& [key, transfer] : live_) {
    if (transfer.unsent_result.empty()) continue;
    if (!Send(transfer.unsent_result.c_str(), key)) break;
    transfer.unsent_result.clear();
  }
}
void DownloadManager::Update(CefRefPtr<CefDownloadItem> item,CefRefPtr<CefDownloadItemCallback> control) {
  if(!item || !item->IsValid())return;
  auto key=Key(item);auto it=live_.find(key);
  if(it==live_.end() || it->second.phase==Phase::Finishing)return;
  auto& t=it->second;
  t.control=control;
  if(item->IsCanceled() || item->IsInterrupted()) {
    Finish(key,item->IsCanceled()?"canceled":"failed");return;
  }
  if(item->IsComplete()) {
    Finish(key,t.canceled ? "canceled" : t.phase==Phase::Receiving && item->GetFullPath().ToWString()==t.stage?"complete":"failed");
    return;
  }
  if(t.canceled) { RequestCancel(key); return; }
  t.received=item->GetReceivedBytes();t.total=item->GetTotalBytes();t.speed=item->GetCurrentSpeed();
  if(panel_ && IsWindowVisible(panel_) && GetTickCount64()-last_draw_>=200)Refresh();
}
void DownloadManager::RequestCancel(std::int64_t key) {
  const auto it = live_.find(key);
  if (it == live_.end() || it->second.phase == Phase::Finishing) return;
  auto& t = it->second;
  t.canceled = true;
  if (t.phase != Phase::Receiving) {
    // Continue was never invoked. Dropping the offer rejects it at CEF.
    Finish(key, "canceled");
    return;
  }
  if (t.control && !t.cancel_sent) {
    t.cancel_sent = true;
    auto control = t.control;
    control->Cancel();
  }
  // The control can first arrive after Continue. Retain this entry until CEF
  // reports a terminal result, even if cancellation was requested beforehand.
}

void DownloadManager::CancelAndThen(int id, std::function<void()> on_done) {
  if (waiting_close_.count(-1)) return;
  if (id == -1) waiting_close_.clear();
  waiting_close_.insert_or_assign(id, std::move(on_done));
  std::vector<std::int64_t> keys;
  for (const auto& [key, transfer] : live_) {
    if (id == -1 || transfer.browser_id == id) keys.push_back(key);
  }
  for (auto key : keys) RequestCancel(key);
  Refresh();
  ResumeClose();
}

void DownloadManager::ResumeClose() {
  std::vector<std::function<void()>> ready;
  for (auto it = waiting_close_.begin(); it != waiting_close_.end();) {
    if (HasTransfers(it->first)) { ++it; continue; }
    ready.push_back(std::move(it->second));
    it = waiting_close_.erase(it);
  }
  for (auto& close : ready) close();
}

void DownloadManager::CloseBrowser(int browser_id) {
  std::vector<std::int64_t> closed;
  for(const auto& [key,t]:live_)if(t.browser_id==browser_id && t.phase!=Phase::Finishing)closed.push_back(key);
  for(const auto key:closed){
    auto it=live_.find(key);if(it==live_.end())continue;
    auto callback=it->second.control;
    if(callback)callback->Cancel();
    Finish(key,"canceled");
  }
}
void DownloadManager::Reply(CefRefPtr<CefDictionaryValue> reply) {
  const auto key=_wtoi64(reply->GetString("download_key").ToWString().c_str());
  auto it=live_.find(key);
  auto result=reply->GetDictionary("download");
  if(!reply->GetBool("ok") || !result) {
    if(it!=live_.end())live_.erase(it);
    error_=T(L"Could not save. Choose a local folder and a valid file name.",L"No se pudo guardar. Elige una carpeta local y un nombre de archivo válido.");
    Refresh();ResumeClose();return;
  }
  const auto action=result->GetString("action");
  if(action=="list") {
    if(static_cast<std::uint32_t>(reply->GetInt("serial"))!=query_)return;
    // Own the page: a borrowed child becomes invalid when the reply is destroyed.
    const auto rows=result->GetList("rows");
    history_=rows ? rows->Copy() : nullptr;
    folder_=result->GetString("folder").ToWString();
    if(folder_.empty())folder_=DefaultFolder();
    options_ready_=true;
  } else if(action=="folder"){
    folder_=result->GetString("folder").ToWString();error_.clear();
  } else if(action=="ready") {
    if(it!=live_.end() && it->second.phase==Phase::Preparing && !it->second.canceled && it->second.accept) {
      auto& t=it->second;t.phase=Phase::Receiving;t.record=result->GetString("row").ToString();
      t.stage=result->GetString("stage").ToWString();
      auto callback=t.accept;t.accept=nullptr;callback->Continue(t.stage,false);
    } // A canceled preparation already has a terminal command queued.
  } else if(action=="finished"){
    if(it!=live_.end())live_.erase(it);
    if (result->GetString("state") == "failed") {
      error_ = result->GetBool("retained")
          ? T(L"Could not publish. Show in folder to locate the retained file.", L"No se pudo publicar. Usa Ver en carpeta para localizar el archivo conservado.")
          : T(L"Transfer failed.", L"Falló la descarga.");
      const auto diagnostic = result->GetString("error").ToWString();
      if (!diagnostic.empty()) error_ += L" (" + diagnostic + L")";
    }
    if(panel_ && IsWindowVisible(panel_))Query();
  }
  Refresh();
  ResumeClose();
}
void DownloadManager::Refresh() {
  shell_.SetDownloadActivity(std::any_of(live_.begin(),live_.end(),[](const auto& e){return e.second.phase!=Phase::Offered;}));
  if(!panel_)return;
  auto list=GetDlgItem(panel_,kList);
  const auto previous=SendMessageW(list,LB_GETCURSEL,0,0);
  const auto selected=previous>=0 && static_cast<size_t>(previous)<rows_.size()?rows_[previous].key:0;
  std::vector<Row> fresh;
  for(const auto& [key,t]:live_) {
    Row row{key,t.name,t.origin,{}};
    row.detail=t.origin;
    if(t.canceled) {
      row.badge=T(L"Canceling",L"Cancelando");
      row.tone=mono::Tone::Warn;
    } else if(t.phase==Phase::Offered) {
      row.badge=T(L"Waiting",L"Pendiente");
      row.tone=mono::Tone::Warn;
    } else if(t.phase==Phase::Preparing) {
      row.badge=T(L"Saving",L"Guardando");
    } else if(t.phase==Phase::Finishing) {
      row.badge=T(L"Finishing",L"Finalizando");
    } else {
      row.detail+=L"  ·  "+Bytes(t.received);
      if(t.total>0) {
        const auto percent=static_cast<int>(std::clamp(
            static_cast<double>(t.received)*100.0/static_cast<double>(t.total),0.0,100.0));
        row.detail+=L" / "+Bytes(t.total);
        row.permille=static_cast<int>(std::clamp(
            static_cast<double>(t.received)*1000.0/static_cast<double>(t.total),0.0,1000.0));
        row.badge=std::to_wstring(percent)+L"%";
      }
      if(t.speed>0)row.detail+=L"  ·  "+Bytes(t.speed)+L"/s";
    }
    fresh.push_back(std::move(row));
  }
  if(history_)for(size_t i=0;i<std::min(history_->GetSize(),kPage);++i){
    const auto row=history_->GetDictionary(i);if(!row)continue;
    const auto id=row->GetString("id").ToString();
    if(std::any_of(live_.begin(),live_.end(),[&](const auto& p){return p.second.record==id;}))continue;
    auto status=row->GetString("state");
    Row entry{-_wtoi64(row->GetString("id").ToWString().c_str()),row->GetString("name").ToWString(),{},
              row->GetString("path").ToWString()};
    if(status=="complete") { entry.badge=T(L"Done",L"Completada"); entry.tone=mono::Tone::Success; }
    else if(status=="canceled") { entry.badge=T(L"Canceled",L"Cancelada"); }
    else if(status=="failed") { entry.badge=T(L"Failed",L"Fallida"); entry.tone=mono::Tone::Danger; }
    else { entry.badge=T(L"Interrupted",L"Interrumpida"); entry.tone=mono::Tone::Warn; }
    if(status=="complete")entry.detail+=Bytes(_wtoi64(row->GetString("size").ToWString().c_str()));
    // The origin is the host the storage worker attributed this download to.
    const auto source=row->GetString("source").ToWString();
    if(!source.empty())entry.detail+=(entry.detail.empty()?L"":L"  ·  ")+source;
    fresh.push_back(std::move(entry));
  }
  const bool rebuild=fresh.size()!=rows_.size() ||
    !std::equal(fresh.begin(),fresh.end(),rows_.begin(),[](const Row& a,const Row& b){return a.key==b.key && a.name==b.name;});
  rows_=std::move(fresh);
  if(rebuild){
    SendMessageW(list,WM_SETREDRAW,FALSE,0);SendMessageW(list,LB_RESETCONTENT,0,0);
    int pick=0;
    for(size_t i=0;i<rows_.size();++i){
      SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(rows_[i].name.c_str()));
      if(rows_[i].key==selected)pick=static_cast<int>(i);
    }
    if(!rows_.empty())SendMessageW(list,LB_SETCURSEL,pick,0);
    SendMessageW(list,WM_SETREDRAW,TRUE,0);
  }
  InvalidateRect(list,nullptr,FALSE);
  const bool empty=rows_.empty();
  ShowWindow(list,empty?SW_HIDE:SW_SHOW);
  ShowWindow(GetDlgItem(panel_,kEmpty),empty?SW_SHOW:SW_HIDE);
  InvalidateRect(GetDlgItem(panel_,kEmpty),nullptr,TRUE);
  const auto label=!error_.empty()?error_:folder_.empty()?std::wstring(T(L"Choose a download folder",L"Elige una carpeta de descargas")):folder_;
  SetDlgItemTextW(panel_,243,label.c_str());
  SetDlgItemTextW(panel_,kSubtitle,!error_.empty()?T(L"Action needed",L"Requiere acci\u00f3n"):
      T(L"Transfers for this profile. A file is only written after you approve it.",
        L"Transferencias de este perfil. Un archivo solo se escribe cuando lo apruebas."));
  last_draw_=GetTickCount64();Buttons();
}
void DownloadManager::Buttons() {
  const auto idx=SendDlgItemMessageW(panel_,kList,LB_GETCURSEL,0,0);
  const auto* row=idx>=0 && static_cast<size_t>(idx)<rows_.size()?&rows_[idx]:nullptr;
  const auto it=row?live_.find(row->key):live_.end();
  EnableWindow(GetDlgItem(panel_,kSave),it!=live_.end() && it->second.phase==Phase::Offered && options_ready_ && !folder_.empty());
  EnableWindow(GetDlgItem(panel_,kCancel),it!=live_.end() && !it->second.canceled && it->second.phase!=Phase::Finishing);
  EnableWindow(GetDlgItem(panel_,kReveal),row && !row->path.empty());
  EnableWindow(GetDlgItem(panel_,kOlder),history_ && history_->GetSize()>kPage);
  EnableWindow(GetDlgItem(panel_,kNewer),cursors_.size()>1);
}
void DownloadManager::Action(int command) {
  if(command==kFolder){const auto dir=PickFolder(panel_);if(!dir.empty() && !Send("folder",BrowserData::kFirstPage,"folder",dir))error_=T(L"Storage busy",L"Almacenamiento ocupado");Refresh();return;}
  if(command==kOlder && history_ && history_->GetSize()>kPage){cursors_.push_back(history_->GetDictionary(kPage-1)->GetString("id").ToString());Query();return;}
  if(command==kNewer && cursors_.size()>1){cursors_.pop_back();Query();return;}
  const auto idx=SendDlgItemMessageW(panel_,kList,LB_GETCURSEL,0,0);
  if(idx<0 || static_cast<size_t>(idx)>=rows_.size())return;
  const auto row=rows_[idx];
  if(command==kReveal && !row.path.empty()) {
    if(!Reveal(row.path)){error_=T(L"File unavailable",L"Archivo no disponible");Refresh();}
    return;
  }
  auto it=live_.find(row.key);if(it==live_.end())return;
  auto& t=it->second;
  if(command==kSave && t.phase==Phase::Offered && options_ready_ && !folder_.empty()){
    auto d=CefDictionaryValue::Create();d->SetString("action","prepare");d->SetString("folder",folder_);d->SetString("name",t.name);d->SetString("origin",t.source);
    auto value=CefValue::Create();value->SetDictionary(d);
    if(data_.Send(BrowserData::Op::Download,CefWriteJSON(value,JSON_WRITER_DEFAULT).ToString(),{},row.key)){
      t.phase=Phase::Preparing;error_.clear();
    }else error_=T(L"Storage busy",L"Almacenamiento ocupado");
  } else if(command==kCancel){
    RequestCancel(row.key);
  }
  Refresh();
}
INT_PTR CALLBACK DownloadManager::DialogProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
  auto self=reinterpret_cast<DownloadManager*>(GetWindowLongPtrW(w,DWLP_USER));
  if(msg==WM_INITDIALOG){
    self=reinterpret_cast<DownloadManager*>(lp);self->panel_=w;SetWindowLongPtrW(w,DWLP_USER,lp);
    self->theme_.Init(w,241);
    self->theme_ready_=true;
    SetWindowTextW(w,T(L"NORT · Downloads",L"NORT · Descargas"));
    SetDlgItemTextW(w,241,T(L"Downloads",L"Descargas"));
    SetDlgItemTextW(w,kSave,T(L"Save file",L"Guardar archivo"));
    SetDlgItemTextW(w,kCancel,T(L"Cancel",L"Cancelar"));
    SetDlgItemTextW(w,kFolder,T(L"Change",L"Cambiar"));
    SetDlgItemTextW(w,kReveal,T(L"Show in folder",L"Ver en carpeta"));
    SetDlgItemTextW(w,kOlder,T(L"Prev",L"Anterior"));
    SetDlgItemTextW(w,kNewer,T(L"Next",L"Siguiente"));
    ShowWindow(GetDlgItem(w,kEmpty),SW_HIDE);
    return TRUE;
  }
  if(!self)return FALSE;
  if(msg==WM_ERASEBKGND && self->theme_ready_){
    RECT area{};GetClientRect(w,&area);
    mono::Backdrop(reinterpret_cast<HDC>(wp),area,self->theme_.palette);
    return TRUE;
  }
  if(const auto color=self->theme_.Colors(msg,wp,lp,241))return color;
  if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){ShowWindow(w,SW_HIDE);return TRUE;}
  if(msg==WM_NCDESTROY){self->panel_=nullptr;return FALSE;}
  if(msg==WM_MEASUREITEM){
    auto* item=reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
    if(item->CtlID==kList)item->itemHeight=slate::Px(w,52);
    return TRUE;
  }
  if(msg==WM_SETTINGCHANGE || msg==WM_SYSCOLORCHANGE){
    if(self->theme_ready_){self->theme_.Init(w,241);InvalidateRect(w,nullptr,TRUE);}
    return TRUE;
  }
  if(msg==WM_DRAWITEM){
    const auto& draw=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
    const auto& palette=self->theme_.palette;
    const int dpi=static_cast<int>(GetDpiForWindow(w));
    if(draw.CtlType==ODT_STATIC && draw.CtlID==kEmpty){
      RECT area=draw.rcItem;
      mono::Fill(draw.hDC,area,palette.canvas);
      mono::Card(draw.hDC,area,palette,dpi);
      InflateRect(&area,-slate::Px(w,16),-slate::Px(w,8));
      if(!self->error_.empty()){
        mono::ErrorState(draw.hDC,area,T(L"Transfers are unavailable",L"Las transferencias no est\u00e1n disponibles"),
            T(L"The local storage worker did not answer. Nothing was written; choose a folder and try again.",
              L"El almacenamiento local no respondi\u00f3. No se escribi\u00f3 nada; elige una carpeta y reintenta."),
            palette,self->theme_.fonts,dpi);
        return TRUE;
      }
      mono::EmptyState(draw.hDC,area,T(L"No transfers yet",L"Todav\u00eda no hay transferencias"),
          T(L"Files you download appear here with their progress, origin and final state. Nothing is saved until you approve it.",
            L"Los archivos que descargues aparecen aqu\u00ed con su progreso, origen y estado final. Nada se guarda hasta que lo apruebes."),
          palette,self->theme_.fonts,dpi,mono::Icon::Download);
      return TRUE;
    }
    if(draw.CtlID==kList){
      if(draw.itemID<self->rows_.size()){
        const auto& row=self->rows_[draw.itemID];
        mono::RowState state;
        state.selected=(draw.itemState & ODS_SELECTED)!=0;
        state.focused=(draw.itemState & ODS_FOCUS)!=0;
        state.hovered=slate::Hot(draw.hwndItem);
        mono::Fill(draw.hDC,draw.rcItem,palette.surface);
        RECT area=draw.rcItem;
        InflateRect(&area,-slate::Px(w,2),0);
        const auto glyph = row.permille>=0 ? mono::Icon::Download
            : row.tone==mono::Tone::Danger ? mono::Icon::Alert
            : row.tone==mono::Tone::Success ? mono::Icon::Check
            : row.tone==mono::Tone::Warn ? mono::Icon::Info
            : mono::Icon::External;
        if(row.permille>=0){
          RECT progress=area;
          progress.bottom-=slate::Px(w,4);
          mono::ListRow(draw.hDC,progress,state,row.name,row.detail,row.badge,row.tone,
                        std::wstring(),palette,self->theme_.fonts,dpi,glyph);
          RECT bar=area;
          bar.left+=slate::Px(w,44);bar.right-=slate::Px(w,12);bar.bottom-=slate::Px(w,2);
          mono::Progress(draw.hDC,bar,row.permille,palette,dpi);
        }else{
          mono::ListRow(draw.hDC,area,state,row.name,row.detail,row.badge,row.tone,
                        std::wstring(),palette,self->theme_.fonts,dpi,glyph);
        }
      }
    }else self->theme_.Button(draw,kSave);
    return TRUE;
  }
  if(msg==WM_COMMAND){
    if(LOWORD(wp)==kList && HIWORD(wp)==LBN_SELCHANGE)self->Buttons();
    else self->Action(LOWORD(wp));
    return TRUE;
  }
  return FALSE;
}
