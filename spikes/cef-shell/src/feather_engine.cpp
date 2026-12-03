#include "feather_engine.h"
#include "host_key.h"
#include "profiles.h"
#include "include/cef_parser.h"
#include <tlhelp32.h>
#include <psapi.h>
#include <chrono>
#include <map>
#include <set>
#include <sstream>
#include <array>
#include <iomanip>

extern "C" std::uint32_t nort_feather_sample_seconds(std::uint32_t,std::uint64_t,std::uint64_t,bool);
extern "C" bool nort_feather_can_warm(std::uint32_t,std::uint64_t,std::uint64_t);
extern "C" std::uint32_t nort_feather_pressure(std::uint32_t,std::uint64_t,std::uint64_t);
extern "C" std::uint32_t nort_feather_observation_seconds(std::uint32_t,std::uint64_t,std::uint64_t,bool,bool,std::uint32_t,bool);
namespace {
std::uint64_t Ticks(FILETIME t) { return (static_cast<std::uint64_t>(t.dwHighDateTime)<<32)|t.dwLowDateTime; }
std::wstring MiB(std::uint64_t bytes) { return std::to_wstring(bytes/(1024*1024))+L" MiB"; }
std::wstring Lower(std::wstring text) { for(auto& c:text)if(c>=L'A' && c<=L'Z')c+=L'a'-L'A';return text; }
}
FeatherEngine::~FeatherEngine() {
  {std::lock_guard lock(mutex_);stopping_=true;++generation_;}
  wake_.notify_one();
  if(thread_.joinable())thread_.join();
  if(panel_)DestroyWindow(panel_);
  if(tabs_panel_)DestroyWindow(tabs_panel_);
}
void FeatherEngine::Start(HWND owner) {
  owner_=owner;
  request_=data_.Send(BrowserData::Op::Feather,R"({"action":"read"})");
  try {thread_=std::thread([this]{try {Observe();} catch(...) {std::lock_guard lock(mutex_);sample_.valid=false;}}); } catch(...) {error_=NortText(L"Observer unavailable",L"Observador no disponible");}
}
void FeatherEngine::Wake() { {std::lock_guard lock(mutex_);++generation_;}wake_.notify_one(); }
bool FeatherEngine::Excluded(const std::wstring& host) const {
  // The saved list is validated to lowercase labels; deriving the same key the
  // privacy rows use keeps "example.com." from slipping past an exclusion.
  const auto key=NormalizedHostKey(host);
  return std::find(excluded_.begin(),excluded_.end(),key)!=excluded_.end();
}
bool FeatherEngine::WarmNeighbor() const {
  MEMORYSTATUSEX memory{sizeof(memory)};
  if (!GlobalMemoryStatusEx(&memory)) return false;
  std::lock_guard lock(mutex_);
  return !game_sense_ && sample_.valid &&
      nort_feather_pressure(sample_.pressure,memory.ullTotalPhys,memory.ullAvailPhys)==0 &&
      nort_feather_can_warm(mode_,memory.ullTotalPhys,memory.ullAvailPhys);
}
bool FeatherEngine::BackgroundRestoreReady() const {
  MEMORYSTATUSEX memory{sizeof(memory)};
  if (!GlobalMemoryStatusEx(&memory)) return false;
  std::lock_guard lock(mutex_);
  return !game_sense_ && sample_.valid &&
      nort_feather_pressure(sample_.pressure,memory.ullTotalPhys,memory.ullAvailPhys)==0;
}
bool FeatherEngine::Reply(std::uint32_t serial,CefRefPtr<CefDictionaryValue> reply) {
  if(serial!=request_)return false;
  request_=0;
  const auto options=reply->GetDictionary("feather");
  if(!reply->GetBool("ok") || !options) {
    error_=NortText(L"Could not save. Use up to 32 plain hostnames, without URLs.",L"No se pudo guardar. Usa hasta 32 dominios, sin URL completas.");
  } else {
    mode_=static_cast<unsigned>(options->GetInt("mode"));
    game_sense_=options->GetBool("game_sense");game_choice_=game_sense_;
    excluded_.clear();
    if(const auto hosts=options->GetList("excluded"))for(size_t i=0;i<hosts->GetSize();++i)excluded_.push_back(hosts->GetString(i).ToWString());
    ready_=true;error_.clear();Wake();
    if(panel_) {
      SendDlgItemMessageW(panel_,273,LB_SETCURSEL,mode_,0);
      UpdateGameChoice();
      std::wstring list;for(const auto& h:excluded_)list+=h+L"\r\n";
      SetDlgItemTextW(panel_,275,list.c_str());
    }
  }
  if(panel_)EnableWindow(GetDlgItem(panel_,IDOK),ready_);
  Refresh();return true;
}
void FeatherEngine::Show(std::function<std::wstring()> stats, std::function<std::vector<TabRow>()> rows, std::function<std::wstring(int)> optimize) {
  tab_stats_=std::move(stats);tab_rows_=std::move(rows);optimize_=std::move(optimize);
  if(!ready_ && !request_)request_=data_.Send(BrowserData::Op::Feather,R"({"action":"read"})");
  if(!panel_)panel_=CreateDialogParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(270),owner_,Dialog,reinterpret_cast<LPARAM>(this));
  if(!panel_)return;
  showing_=true;Wake();Refresh();
  ShowWindow(panel_,SW_SHOWNORMAL);SetForegroundWindow(panel_);
}
void FeatherEngine::Observe() {
  using Clock=std::chrono::steady_clock;
  std::map<std::pair<DWORD,std::uint64_t>,std::uint64_t> previous;
  // A PID alone is not an identity: Windows may reuse it after exit. Cache the
  // creation time too, so a reused PID is re-validated by image path.
  std::map<DWORD,std::uint64_t> known_own;
  auto last=Clock::now();
  unsigned pressure=3;
  wchar_t image[32768]{};GetModuleFileNameW(nullptr,image,32768);
  const std::wstring own_image=Lower(image);
  std::array<wchar_t,32768> path;
  const DWORD cores=std::max<DWORD>(1,GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
  bool eco_applied=false;
  // Recover M0026 Opt 3 (lost in REBIRTH): cache the system process snapshot,
  // parent map and descendant id set, refreshing the full enumeration only
  // every few ticks. Our process tree changes on the order of seconds, so a
  // 4-tick refresh (20-120 s) is ample and removes ~75% of the system-wide
  // CreateToolhelp32Snapshot work from the browser process.
  std::map<DWORD,DWORD> parents;
  std::set<DWORD> ids;
  unsigned tick=0;
  for(;;) {
    Sample next;
    MEMORYSTATUSEX memory{sizeof(memory)};
    const bool memory_ok=GlobalMemoryStatusEx(&memory)!=FALSE;
    if(memory_ok){next.total=memory.ullTotalPhys;next.available=memory.ullAvailPhys;}
    pressure=nort_feather_pressure(pressure,next.total,next.available);next.pressure=pressure;
    THREAD_POWER_THROTTLING_STATE qos{};qos.Version=THREAD_POWER_THROTTLING_CURRENT_VERSION;
    const bool eco=game_sense_ && !showing_;
    qos.ControlMask=THREAD_POWER_THROTTLING_EXECUTION_SPEED;
    qos.StateMask=eco ? qos.ControlMask : 0;
    if(eco!=eco_applied) {
      if(SetThreadInformation(GetCurrentThread(),ThreadPowerThrottling,&qos,sizeof(qos)))eco_applied=eco;
      else next.eco_error=GetLastError();
    }
    next.eco=eco_applied;
    PERFORMANCE_INFORMATION system{sizeof(system)};
    if(GetPerformanceInfo(&system,sizeof(system))){next.commit=system.CommitTotal*system.PageSize;next.commit_valid=true;}
    if(tick % 4 == 0 || ids.empty()) {
      const HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
      parents.clear();
      if(snapshot!=INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W entry{sizeof(entry)};
        if(Process32FirstW(snapshot,&entry))do {parents[entry.th32ProcessID]=entry.th32ParentProcessID;}while(Process32NextW(snapshot,&entry));
        CloseHandle(snapshot);
      }
      ids.clear();
      ids.insert(GetCurrentProcessId());
      for(bool changed=true;changed;) {
        changed=false;
        for(const auto& [pid,parent]:parents)if(ids.count(parent) && !ids.count(pid)){ids.insert(pid);changed=true;}
      }
      ++tick;
    }
    std::map<std::pair<DWORD,std::uint64_t>,std::uint64_t> current;
    std::uint64_t delta=0;
    bool matching_counters=true;
    for(const DWORD pid:ids) {
      const HANDLE process=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,pid);
      if(!process){++next.missing;continue;}
      DWORD length=static_cast<DWORD>(path.size());
      PROCESS_MEMORY_COUNTERS_EX counters{};counters.cb=sizeof(counters);
      FILETIME created{},exit{},kernel{},user{};
      bool own=false, missing=false;
      if(GetProcessTimes(process,&created,&exit,&kernel,&user)) {
        const auto cached=known_own.find(pid);
        if(cached!=known_own.end() && cached->second==Ticks(created)) {
          own=true;
        } else if(QueryFullProcessImageNameW(process,0,path.data(),&length) &&
                  CompareStringOrdinal(path.data(),static_cast<int>(length),own_image.data(),
                                       static_cast<int>(own_image.size()),TRUE)==CSTR_EQUAL) {
          own=true;
        }
      } else {
        ++next.missing;missing=true;
      }
      if(own) {
        if(GetProcessMemoryInfo(process,reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),sizeof(counters))) {
          ++next.processes;next.private_bytes+=counters.PrivateUsage;next.working_set+=counters.WorkingSetSize;
          const auto key=std::make_pair(pid,Ticks(created));const auto cpu=Ticks(kernel)+Ticks(user);
          current[key]=cpu;
          next.details.push_back(ProcessSample{pid,counters.PrivateUsage,counters.WorkingSetSize,Ticks(created),cpu});
          if(const auto old=previous.find(key);old!=previous.end() && cpu>=old->second)delta+=cpu-old->second;
          else matching_counters=false;
        } else ++next.missing;
      } else if(!missing) {
        ++next.missing;
      }
      CloseHandle(process);
    }
    known_own.clear();
    for(const auto& d:next.details)known_own[d.pid]=d.created;
    const auto now=Clock::now();
    const double seconds=std::chrono::duration<double>(now-last).count();
    // A renderer born/exited between endpoints cannot be silently counted as
    // zero CPU. Suppress the aggregate until a matching readable cohort exists.
    // Processes that both start and exit between samples can still be missed.
    next.cpu_valid=!previous.empty() && seconds>0 && matching_counters &&
                   next.missing==0 && current.size()==previous.size();
    for(auto& detail:next.details) {
      const auto old=previous.find(std::make_pair(detail.pid,detail.created));
      if(old!=previous.end() && detail.ticks>=old->second && seconds>0) {
        detail.cpu_valid=true;
        detail.cpu=100.0*static_cast<double>(detail.ticks-old->second)/10000000.0/seconds/cores;
      }
    }
    next.cpu=next.cpu_valid ? 100.0*static_cast<double>(delta)/10000000.0/seconds/cores : 0;
    next.valid=memory_ok && !parents.empty() && next.processes>0;
    next.sampled_at=GetTickCount64();
    const bool idle=!showing_ && (owner_==nullptr || IsIconic(owner_) || !IsWindowVisible(owner_));
    next.interval=nort_feather_observation_seconds(mode_,next.total,next.available,showing_,game_sense_,next.pressure,idle);
    previous=std::move(current);last=now;
    std::unique_lock lock(mutex_);sample_=next;
    const auto generation=generation_;
    if(wake_.wait_for(lock,std::chrono::seconds(next.interval),[&]{return stopping_ || generation_!=generation;}) && stopping_)break;
  }
}
void FeatherEngine::Refresh() {
  if(!panel_)return;
  Sample s;{std::lock_guard lock(mutex_);s=sample_;}
  std::wstring text;
  if(!s.valid)text=NortText(L"Collecting process counters…",L"Recogiendo contadores de procesos…");
  else {
    text=NortText(L"NORT private commit: ",L"Compromiso privado NORT: ")+MiB(s.private_bytes)+L"\r\n"+
      NortText(L"Working set sum: ",L"Suma de working sets: ")+MiB(s.working_set)+L"\r\n";
    if(s.cpu_valid) {
      std::wostringstream value;value<<std::fixed<<std::setprecision(2)<<s.cpu;
      text+=L"CPU: "+value.str()+L"% ";
    } else text+=NortText(L"CPU: awaiting stable counters ",L"CPU: esperando contadores estables ");
    text+=NortText(L"(whole machine capacity)   Processes: ",L"(capacidad total del equipo)   Procesos: ")+std::to_wstring(s.processes)+L"\r\n";
    text+=NortText(L"System available: ",L"Disponible del sistema: ")+MiB(s.available)+L" / "+MiB(s.total)+L"\r\n";
    text+=NortText(L"System commit: ",L"Compromiso del sistema: ")+(s.commit_valid ? MiB(s.commit) : L"—")+L"\r\n";
    text+=std::wstring(NortText(L"Memory pressure: ",L"Presión de memoria: "))+(s.pressure==2 ? NortText(L"critical",L"crítica") : s.pressure==1 ? NortText(L"constrained",L"elevada") : s.pressure==0 ? L"normal" : NortText(L"unknown",L"desconocida"));
    text+=L" · "+std::to_wstring(s.interval)+L" s";
    text+=NortText(L" · age ",L" · hace ")+std::to_wstring((GetTickCount64()-s.sampled_at)/1000)+L" s";
    if(s.missing)text+=NortText(L" · incomplete counters",L" · contadores incompletos");
  }
  text+=NortText(L" · GameSense: ",L" · GameSense: ")+std::wstring(game_sense_ ? L"ON" : L"OFF");
  if(game_sense_)text+=s.eco ? L" · observer EcoQoS" : s.eco_error ? L" · EcoQoS error "+std::to_wstring(s.eco_error) : L" · observer standard QoS";
  if(tab_stats_)text+=L"\r\n"+tab_stats_();
  if(text!=last_stats_){SetDlgItemTextW(panel_,272,text.c_str());last_stats_=text;}
  SetDlgItemTextW(panel_,278,error_.c_str());
  std::vector<std::wstring> lines;
  for(const auto& process:s.details) {
    std::wostringstream row;
    row<<L"PID "<<process.pid<<L" · "<<MiB(process.private_bytes)<<L" · WS "<<MiB(process.working_set)<<L" · CPU ";
    if(process.cpu_valid)row<<std::fixed<<std::setprecision(1)<<process.cpu<<L"%";
    else row<<L"—";
    lines.push_back(row.str());
  }
  if(lines!=last_process_lines_) {
    const auto list=GetDlgItem(panel_,280);
    const auto top=SendMessageW(list,LB_GETTOPINDEX,0,0);
    SendMessageW(list,WM_SETREDRAW,FALSE,0);SendMessageW(list,LB_RESETCONTENT,0,0);
    for(const auto& line:lines)SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(line.c_str()));
    if(top>=0)SendMessageW(list,LB_SETTOPINDEX,top,0);
    SendMessageW(list,WM_SETREDRAW,TRUE,0);InvalidateRect(list,nullptr,FALSE);
    last_process_lines_=std::move(lines);
  }
}
void FeatherEngine::UpdateGameChoice() {
  if(!panel_)return;
  std::wstring label=L"GameSense: ";label+=game_choice_ ? L"ON" : L"OFF";
  if(game_choice_!=game_sense_.load())label+=NortText(L" · Save",L" · Guardar");
  SetDlgItemTextW(panel_,281,label.c_str());
}
void FeatherEngine::Save() {
  auto options=CefDictionaryValue::Create();
  const auto mode=SendDlgItemMessageW(panel_,273,LB_GETCURSEL,0,0);
  options->SetInt("mode",static_cast<int>(mode));
  options->SetBool("game_sense",game_choice_);
  wchar_t input[2049]{};GetDlgItemTextW(panel_,275,input,2049);
  std::wistringstream stream(input);std::wstring host;auto hosts=CefListValue::Create();
  while(stream>>host)hosts->SetString(hosts->GetSize(),Lower(host));
  options->SetList("excluded",hosts);
  auto request=CefDictionaryValue::Create();request->SetString("action","save");request->SetDictionary("options",options);
  auto value=CefValue::Create();value->SetDictionary(request);
  request_=data_.Send(BrowserData::Op::Feather,CefWriteJSON(value,JSON_WRITER_DEFAULT).ToString());
  if(!request_)error_=NortText(L"Storage busy; try again",L"Almacenamiento ocupado; inténtalo de nuevo");
  Refresh();
}
INT_PTR CALLBACK FeatherEngine::Dialog(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
  auto* self=reinterpret_cast<FeatherEngine*>(GetWindowLongPtrW(w,DWLP_USER));
  if(msg==WM_INITDIALOG) {
    self=reinterpret_cast<FeatherEngine*>(lp);SetWindowLongPtrW(w,DWLP_USER,lp);self->panel_=w;self->theme_.Init(w,271);
    SetWindowTextW(w,L"NORT · Feather Engine 2");
    SetDlgItemTextW(w,282,NortText(L"Tab lifecycle…",L"Ciclo de pestañas…"));
    self->game_choice_=self->game_sense_;self->UpdateGameChoice();
    SetDlgItemTextW(w,279,NortText(L"Own process counters: PID / private / working set / CPU",L"Procesos propios: PID / privados / working set / CPU"));
    SendDlgItemMessageW(w,280,LB_SETITEMHEIGHT,0,slate::Px(w,26));
    SetDlgItemTextW(w,274,NortText(L"Observation / restore profile",L"Perfil de observación y restauración"));
    SetDlgItemTextW(w,276,NortText(L"Exclusions: one plain hostname per line (max 32)",L"Exclusiones: un dominio por línea (máximo 32)"));
    SetDlgItemTextW(w,277,NortText(L"Pending tabs have no renderer. Loaded pages are never discarded automatically. Exclusions load on restore. Working sets include shared pages; no reliable per-tab memory attribution.",L"Las pendientes no tienen renderizador. No se descartan páginas cargadas. Los excluidos se cargan al restaurar. Working sets incluyen páginas compartidas; no hay atribución fiable por pestaña."));
    SetDlgItemTextW(w,IDOK,NortText(L"Save",L"Guardar"));SetDlgItemTextW(w,IDCANCEL,NortText(L"Close",L"Cerrar"));
    for(const auto* label:{NortText(L"Balanced",L"Equilibrado"),NortText(L"Memory saving",L"Ahorro de memoria"),NortText(L"Maximum fluency",L"Máxima fluidez")})SendDlgItemMessageW(w,273,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(label));
    SendDlgItemMessageW(w,273,LB_SETITEMHEIGHT,0,slate::Px(w,28));SendDlgItemMessageW(w,273,LB_SETCURSEL,self->mode_,0);
    SendDlgItemMessageW(w,275,EM_SETLIMITTEXT,2048,0);
    std::wstring list;for(const auto& h:self->excluded_)list+=h+L"\r\n";SetDlgItemTextW(w,275,list.c_str());
    EnableWindow(GetDlgItem(w,IDOK),self->ready_);SetTimer(w,1,5000,nullptr);return TRUE;
  }
  if(!self)return FALSE;
  if(const auto color=self->theme_.Colors(msg,wp,lp,271))return color;
  if(msg==WM_DRAWITEM) {
    const auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
    if(item.CtlType==ODT_BUTTON)self->theme_.Button(item);
    else if(item.CtlType==ODT_LISTBOX && item.itemID!=static_cast<UINT>(-1))self->theme_.Row(item,slate::RowText(item.hwndItem,item.itemID));
    return TRUE;
  }
  if(msg==WM_TIMER){self->Refresh();return TRUE;}
  if(msg==WM_COMMAND && LOWORD(wp)==281){self->game_choice_=!self->game_choice_;self->UpdateGameChoice();return TRUE;}
  if(msg==WM_COMMAND && LOWORD(wp)==282) {
    if(!self->tabs_panel_)self->tabs_panel_=CreateDialogParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(290),self->owner_,TabsDialog,reinterpret_cast<LPARAM>(self));
    if(self->tabs_panel_){self->RefreshTabs();ShowWindow(self->tabs_panel_,SW_SHOWNORMAL);SetForegroundWindow(self->tabs_panel_);SetTimer(self->tabs_panel_,1,5000,nullptr);}
    return TRUE;
  }
  if(msg==WM_COMMAND && LOWORD(wp)==IDOK){self->Save();return TRUE;}
  if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
    KillTimer(w,1);self->showing_=false;self->Wake();ShowWindow(w,SW_HIDE);return TRUE;
  }
  if(msg==WM_SHOWWINDOW && wp)SetTimer(w,1,5000,nullptr);
  return FALSE;
}


void FeatherEngine::RefreshTabs() {
  if(!tabs_panel_ || !tab_rows_)return;
  const auto list=GetDlgItem(tabs_panel_,292);
  const auto choice=SendMessageW(list,LB_GETCURSEL,0,0);
  const int selected=choice>=0 && static_cast<size_t>(choice)<shown_tabs_.size() ? shown_tabs_[choice].id : 0;
  auto rows=tab_rows_();
  bool same=rows.size()==shown_tabs_.size();
  if(same)for(size_t i=0;i<rows.size();++i)if(rows[i].id!=shown_tabs_[i].id || rows[i].label!=shown_tabs_[i].label){same=false;break;}
  if(same)return;
  shown_tabs_=std::move(rows);
  SendMessageW(list,WM_SETREDRAW,FALSE,0);SendMessageW(list,LB_RESETCONTENT,0,0);
  int index=0,keep=0;
  for(const auto& row:shown_tabs_){SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(row.label.c_str()));if(row.id==selected)keep=index;++index;}
  SendMessageW(list,LB_SETCURSEL,keep,0);SendMessageW(list,WM_SETREDRAW,TRUE,0);InvalidateRect(list,nullptr,FALSE);
}
INT_PTR CALLBACK FeatherEngine::TabsDialog(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
  auto* self=reinterpret_cast<FeatherEngine*>(GetWindowLongPtrW(w,DWLP_USER));
  if(msg==WM_INITDIALOG){self=reinterpret_cast<FeatherEngine*>(lp);SetWindowLongPtrW(w,DWLP_USER,lp);self->tabs_panel_=w;self->tabs_theme_.Init(w,291);
    SetWindowTextW(w,NortText(L"NORT · Tab lifecycle",L"NORT · Ciclo de pestañas"));
    SetDlgItemTextW(w,291,NortText(L"Tab lifecycle",L"Ciclo de pestañas"));
    SetDlgItemTextW(w,294,NortText(L"Loaded pages are protected by default. Manual unload keeps URL/title only; forms, page state and back/forward history may be lost. No automatic discard of unknown activity.",L"Las páginas cargadas están protegidas. La descarga manual conserva solo URL/título; pueden perderse formularios, estado e historial Atrás/Adelante. Nunca se descarta automáticamente actividad desconocida."));
    SetDlgItemTextW(w,295,NortText(L"Review manual unload…",L"Revisar descarga manual…"));SetDlgItemTextW(w,IDCANCEL,NortText(L"Close",L"Cerrar"));
    SendDlgItemMessageW(w,292,LB_SETITEMHEIGHT,0,slate::Px(w,50));SetTimer(w,1,5000,nullptr);return TRUE;}
  if(!self)return FALSE;
  if(const auto color=self->tabs_theme_.Colors(msg,wp,lp,291))return color;
  if(msg==WM_DRAWITEM){const auto& draw=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);if(draw.CtlType==ODT_BUTTON)self->tabs_theme_.Button(draw);else if(draw.CtlType==ODT_LISTBOX && draw.itemID!=static_cast<UINT>(-1)){const auto text=slate::RowText(draw.hwndItem,draw.itemID);const auto split=text.find(L'\n');self->tabs_theme_.Row(draw,text.substr(0,split),split==std::wstring::npos ? L"" : text.substr(split+1));}return TRUE;}
  if(msg==WM_SHOWWINDOW && wp)SetTimer(w,1,5000,nullptr);
  if(msg==WM_TIMER){self->RefreshTabs();return TRUE;}
  if(msg==WM_COMMAND && LOWORD(wp)==295){const auto choice=SendDlgItemMessageW(w,292,LB_GETCURSEL,0,0);if(choice>=0 && static_cast<size_t>(choice)<self->shown_tabs_.size() && self->optimize_){const int id=self->shown_tabs_[choice].id;const auto result=self->optimize_(id);SetDlgItemTextW(w,293,result.c_str());self->RefreshTabs();}return TRUE;}
  if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){KillTimer(w,1);ShowWindow(w,SW_HIDE);return TRUE;}
  return FALSE;
}
