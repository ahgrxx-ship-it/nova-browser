#include "profiles.h"
#include "slate_dialog.h"

#include <shlobj.h>
#include <shellapi.h>

#include <array>
#include <atomic>
#include <optional>
#include <string>
#include <vector>

namespace fs = std::filesystem;
namespace {
namespace mono = ::nort::mono;
fs::path root, current;
std::wstring active;
constexpr auto kDefault = L"default";
bool temporary = false;
std::atomic_bool google{false};
std::atomic_bool spanish{false};
bool import_on_start = false;
bool restart_requested = false;
bool download_settings_requested = false;
bool feather_settings_requested = false;
std::optional<bool> welcome_restore;

struct Copy {
  const wchar_t* en;
  const wchar_t* es;
  const wchar_t* Get(bool use_spanish) const { return use_spanish ? es : en; }
};
constexpr Copy steps[] = {{L"Welcome",L"Bienvenida"}, {L"Bookmarks",L"Favoritos"},
                          {L"Preferences",L"Preferencias"}, {L"Finish",L"Finalizar"}};
constexpr Copy welcome_head[] = {
    {L"Welcome to NORT",L"Bienvenido a NORT"}, {L"Bring your favorites",L"Trae tus favoritos"},
    {L"Make NORT yours",L"Personaliza NORT"}, {L"Ready to browse",L"Todo listo"}};
constexpr Copy welcome_body[] = {
    {L"Set up your local browser profile. You can also skip setup and start browsing.",L"Configura tu perfil local. También puedes omitir estos pasos y empezar a navegar."},
    {L"Choose an HTML file exported from Chrome after setup. Review links and folders before importing.",L"Al terminar, podrás elegir un HTML exportado de Chrome y revisar los enlaces y carpetas antes de importarlos."},
    {L"Choose the name and preferences for your personal profile.",L"Elige el nombre y las preferencias de tu perfil personal."},
    {L"Your browsing data stays in this profile on this device.",L"Los datos de navegación se guardarán en este perfil, en tu equipo."}};
constexpr Copy categories[] = {
    {L"General",L"General"},{L"Appearance",L"Apariencia"},{L"Profiles",L"Perfiles"},
    {L"Search engine",L"Buscador"},{L"Privacy & security",L"Privacidad y seguridad"},
    {L"Downloads",L"Descargas"},{L"Performance",L"Rendimiento"},{L"Language",L"Idioma"},
    {L"About NORT",L"Acerca de NORT"}};
// Keep stable storage/UI identifiers while exposing only actionable sections.
constexpr int setting_pages[] = {0,3,5,6,2,7,8};
constexpr Copy setting_body[] = {
    {L"Choose what opens when you start this profile.",L"Elige qué se abre al iniciar este perfil."},
    {L"NORT Slate uses the compass, solid surfaces and native window controls. Windows high contrast takes priority.",L"NORT Slate utiliza la brújula, superficies sólidas y controles de ventana nativos. El contraste alto de Windows tiene prioridad."},
    {L"Each profile keeps its own favorites, history and website data.",L"Cada perfil tiene sus propios favoritos, historial y datos de sitios."},
    {L"Choose the provider for searches from NORT Home.",L"Elige el proveedor para las búsquedas desde NORT Home."},
    {L"Website data is stored locally. To inspect the active Chromium sandbox, open chrome://sandbox/ in the address bar.",L"Los datos de los sitios se guardan en este equipo. Escribe chrome://sandbox/ en la barra de direcciones para revisar el aislamiento activo de Chromium."},
    {L"Manage transfers from the downloads button on the navigation bar.",L"Gestiona las transferencias desde el botón de descargas de la barra de navegación."},
    {L"Inactive tabs retain their page state. Closing a tab releases its browser view.",L"Las pestañas inactivas conservan su estado. Al cerrar una pestaña se libera su vista del navegador."},
    {L"Choose the language used by NORT. Reopen any existing panels to apply it.",L"Elige el idioma de NORT. Vuelve a abrir los paneles que ya estaban abiertos para aplicar el cambio."},
    {L"NORT Browser 0.58.0 Rebirth Preview\nCEF 156 · Chromium 156\n\nMore speed. Less waste.",L"NORT Browser 0.58.0 Rebirth Preview\nCEF 156 · Chromium 156\n\nMore speed. Less waste."}};

bool IsId(const std::wstring& id) {
  if (id == kDefault) return true;
  if (id.size() != 36) return false;
  for (size_t i = 0; i < id.size(); ++i) {
    wchar_t c = id[i];
    if (i == 8 || i == 13 || i == 18 || i == 23) { if (c != L'-') return false; }
    else if (!(c >= L'0' && c <= L'9') && !(c >= L'a' && c <= L'f')) return false;
  }
  return true;
}
bool PlainPath(const fs::path& path) {
  const DWORD attr = GetFileAttributesW(path.c_str());
  if (attr != INVALID_FILE_ATTRIBUTES) return !(attr & FILE_ATTRIBUTE_REPARSE_POINT);
  const DWORD err = GetLastError();
  return err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND;
}
fs::path Directory(const std::wstring& id) {
  return id == kDefault ? root : root / L"Profiles" / id;
}
std::wstring Value(const wchar_t* section, const wchar_t* key, const wchar_t* fallback) {
  wchar_t value[128]{};
  GetPrivateProfileStringW(section, key, fallback, value, 128, (root / L"profiles.ini").c_str());
  return value;
}
bool Write(const wchar_t* section, const wchar_t* key, const wchar_t* value) {
  return WritePrivateProfileStringW(section, key, value, (root / L"profiles.ini").c_str()) != FALSE;
}

bool SystemSpanish() {
  return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH;
}
std::wstring Name(const std::wstring& id) {
  return Value(L"Names", id.c_str(), id==kDefault ? L"Personal" : L"");
}
bool ValidName(const std::wstring& name) {
  if (name.empty() || name.size()>64 || name.find_first_not_of(L" \t")==std::wstring::npos) return false;
  for (wchar_t c:name) if (c<32 || (c>=0x202a && c<=0x202e) || (c>=0x2066 && c<=0x2069)) return false;
  return true;
}
std::wstring InputName(HWND dlg) {
  wchar_t name[65]{};
  GetDlgItemTextW(dlg,112,name,65);
  return name;
}
void Error(HWND dlg, const wchar_t* en, const wchar_t* es) {
  MessageBoxW(dlg,NortText(en,es),L"NORT",MB_OK | MB_ICONERROR);
}
void Visible(HWND dlg, int id, bool show) {
  ShowWindow(GetDlgItem(dlg,id),show ? SW_SHOW : SW_HIDE);
}
void Label(HWND dlg, int id, const wchar_t* text) { SetDlgItemTextW(dlg,id,text); }
int Selection(HWND dlg, int id) {
  return static_cast<int>(SendDlgItemMessageW(dlg,id,LB_GETCURSEL,0,0));
}
void Select(HWND dlg,int id,int index) {
  SendDlgItemMessageW(dlg,id,LB_SETCURSEL,static_cast<WPARAM>(index),0);
}
void Choices(HWND dlg,int id,const std::vector<std::wstring>& names,int selected,int height) {
  HWND list = GetDlgItem(dlg,id);
  SendMessageW(list,WM_SETREDRAW,FALSE,0);
  SendMessageW(list,LB_RESETCONTENT,0,0);
  for (const auto& name:names)
    SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(name.c_str()));
  SendMessageW(list,LB_SETITEMHEIGHT,0,slate::Px(list,height));
  Select(dlg,id,selected);
  SendMessageW(list,WM_SETREDRAW,TRUE,0);
  InvalidateRect(list,nullptr,TRUE);
}

struct Picker {
  slate::Theme theme;
  std::vector<std::wstring> ids;
  std::wstring next;
};
void AddProfile(HWND dlg, Picker& picker, const std::wstring& id) {
  const auto name = Name(id);
  if (name.empty() || Value(L"Archived",id.c_str(),L"0")==L"1") return;
  auto index = SendDlgItemMessageW(dlg,111,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(name.c_str()));
  if (index < 0) return;
  picker.ids.push_back(id);
  if (id == picker.next) Select(dlg,111,static_cast<int>(index));
}
std::wstring SelectedProfile(HWND dlg,const Picker& picker) {
  const auto index = Selection(dlg,111);
  return index>=0 && static_cast<size_t>(index)<picker.ids.size() ? picker.ids[index] : L"";
}
void UpdateProfileActions(HWND dlg,const Picker& picker) {
  const auto id = SelectedProfile(dlg,picker);
  const bool named = ValidName(InputName(dlg));
  EnableWindow(GetDlgItem(dlg,113),named);
  EnableWindow(GetDlgItem(dlg,114),named && !id.empty());
  EnableWindow(GetDlgItem(dlg,115),!id.empty() && id!=kDefault && id!=active && id!=picker.next);
  EnableWindow(GetDlgItem(dlg,119),!id.empty());
  EnableWindow(GetDlgItem(dlg,IDOK),!id.empty() && id!=active);
}

INT_PTR CALLBACK ProfileDialog(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
  auto* picker = reinterpret_cast<Picker*>(GetWindowLongPtrW(dlg,DWLP_USER));
  if (msg == WM_INITDIALOG) {
    picker = reinterpret_cast<Picker*>(lp);
    SetWindowLongPtrW(dlg,DWLP_USER,lp);
    picker->theme.Init(dlg,131);
    SetWindowTextW(dlg,NortText(L"NORT · Profiles",L"NORT · Perfiles"));
    Label(dlg,131,NortText(L"Profiles",L"Perfiles"));
    Label(dlg,132,NortText(L"Choose a profile for your next launch, or restart to switch now.",L"Elige un perfil para el próximo inicio o reinicia para cambiar ahora."));
    Label(dlg,133,NortText(L"Profile name",L"Nombre del perfil"));
    Label(dlg,113,NortText(L"Create",L"Crear"));
    Label(dlg,114,NortText(L"Rename",L"Renombrar"));
    Label(dlg,115,NortText(L"Archive",L"Archivar"));
    Label(dlg,119,NortText(L"Use on next start",L"Usar al iniciar"));
    Label(dlg,IDOK,NortText(L"Restart and switch",L"Reiniciar y cambiar"));
    Label(dlg,IDCANCEL,NortText(L"Close",L"Cerrar"));
    SendDlgItemMessageW(dlg,112,EM_SETLIMITTEXT,64,0);
    SendDlgItemMessageW(dlg,111,LB_SETITEMHEIGHT,0,slate::Px(dlg,44));
    picker->next=Value(L"Startup",L"Profile",kDefault);
    AddProfile(dlg,*picker,kDefault);
    std::error_code ec;
    for (fs::directory_iterator it(root / L"Profiles",ec),end; !ec && it!=end; it.increment(ec)) {
      const auto id=it->path().filename().wstring();
      if (IsId(id) && id!=kDefault && PlainPath(it->path()) && it->is_directory(ec)) AddProfile(dlg,*picker,id);
    }
    UpdateProfileActions(dlg,*picker);
    SetFocus(GetDlgItem(dlg,111));
    return FALSE;
  }
  if (!picker) return FALSE;
  if (msg==WM_SETTINGCHANGE) { picker->theme.Init(dlg,131); InvalidateRect(dlg,nullptr,TRUE); return TRUE; }
  if (const auto color=picker->theme.Colors(msg,wp,lp,131)) return color;
  if (msg==WM_DRAWITEM) {
    const auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
    if (d.CtlType==ODT_BUTTON) picker->theme.Button(d);
    else if (d.CtlID==111 && d.itemID<picker->ids.size()) {
      const auto& id=picker->ids[d.itemID];
      const auto name=slate::RowText(d.hwndItem,d.itemID);
      const bool is_active=id==active;
      const bool is_next=id==picker->next;
      const auto detail = is_active ? NortText(L"Active profile",L"Perfil activo") :
          (is_next ? NortText(L"Next start",L"Próximo inicio") : NortText(L"Local profile",L"Perfil local"));
      const auto badge = is_active ? NortText(L"Active",L"Activo") :
          (is_next ? NortText(L"Next",L"Siguiente") : std::wstring());
      RECT r=d.rcItem;
      mono::RowState state;
      state.selected=(d.itemState & ODS_SELECTED)!=0;
      state.hovered=slate::Hot(d.hwndItem);
      state.focused=(d.itemState & ODS_FOCUS)!=0;
      mono::Fill(d.hDC,r,picker->theme.palette.canvas);
      InflateRect(&r,-slate::Px(d.hwndItem,2),0);
      mono::ListRow(d.hDC,r,state,name,detail,badge,
                    is_active?mono::Tone::Success:mono::Tone::Neutral,{},
                    picker->theme.palette,picker->theme.fonts,
                    static_cast<int>(GetDpiForWindow(d.hwndItem)));
    }
    return TRUE;
  }
  if (msg!=WM_COMMAND) return FALSE;
  const int cmd=LOWORD(wp);
  if (cmd==IDCANCEL) { EndDialog(dlg,0); return TRUE; }
  const auto id=SelectedProfile(dlg,*picker);
  const int index=Selection(dlg,111);
  if ((cmd==111 && HIWORD(wp)==LBN_SELCHANGE) || (cmd==112 && HIWORD(wp)==EN_CHANGE)) {
    if (cmd==111 && !id.empty()) Label(dlg,112,Name(id).c_str());
    UpdateProfileActions(dlg,*picker);
    return TRUE;
  }
  if ((cmd==119 || cmd==IDOK) && !id.empty()) {
    if (cmd==IDOK && id==active) return TRUE;
    if (Write(L"Startup",L"Profile",id.c_str())) {
      restart_requested=cmd==IDOK;
      EndDialog(dlg,1);
    } else Error(dlg,L"Could not save this profile.",L"No se pudo guardar el perfil.");
    return TRUE;
  }
  if (cmd==115 && !id.empty() && id!=kDefault && id!=active && id!=picker->next) {
    if (MessageBoxW(dlg,NortText(L"Archive this profile? Its local files will be retained.",L"¿Archivar este perfil? Se conservarán sus archivos locales."),
                    L"NORT",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES) return TRUE;
    if (Write(L"Archived",id.c_str(),L"1")) {
      picker->ids.erase(picker->ids.begin()+index);
      SendDlgItemMessageW(dlg,111,LB_DELETESTRING,index,0);
      Select(dlg,111,0);
      Label(dlg,112,L"");
      UpdateProfileActions(dlg,*picker);
    } else Error(dlg,L"Could not archive this profile.",L"No se pudo archivar el perfil.");
    return TRUE;
  }
  if (cmd!=113 && cmd!=114) return FALSE;
  const auto name=InputName(dlg);
  if (!ValidName(name)) return TRUE;
  if (cmd==114 && !id.empty()) {
    if (!Write(L"Names",id.c_str(),name.c_str())) {
      Error(dlg,L"Could not rename this profile.",L"No se pudo renombrar el perfil."); return TRUE;
    }
    SendDlgItemMessageW(dlg,111,LB_DELETESTRING,index,0);
    SendDlgItemMessageW(dlg,111,LB_INSERTSTRING,index,reinterpret_cast<LPARAM>(name.c_str()));
    Select(dlg,111,index);
  } else if (cmd==113) {
    GUID guid{}; wchar_t buffer[40]{};
    if (FAILED(CoCreateGuid(&guid)) || !StringFromGUID2(guid,buffer,40)) return TRUE;
    std::wstring new_id(buffer+1,36);
    for (auto& c:new_id) if (c>=L'A' && c<=L'F') c+=L'a'-L'A';
    std::error_code ec;
    if (!fs::create_directories(Directory(new_id),ec) || !Write(L"Names",new_id.c_str(),name.c_str()) ||
        !Write(L"Search",new_id.c_str(),L"1")) {
      Error(dlg,L"Could not create this profile.",L"No se pudo crear el perfil."); return TRUE;
    }
    AddProfile(dlg,*picker,new_id);
    Select(dlg,111,static_cast<int>(picker->ids.size()-1));
  }
  UpdateProfileActions(dlg,*picker);
  return TRUE;
}

struct Welcome {
  slate::Theme theme;
  int page = 0;
  bool es = false;
  bool use_google = false;
  bool restore = true;
  bool import = false;
};

void PaintWelcome(const DRAWITEMSTRUCT& d,const Welcome& w) {
  HDC dc=d.hDC;
  int saved=SaveDC(dc);
  const HWND ctl=d.hwndItem;
  const bool rail=d.CtlID==141;
  const bool hc=w.theme.contrast;
  const auto& palette=w.theme.palette;
  const auto bg=hc ? GetSysColor(COLOR_WINDOW) : (rail ? palette.surface : palette.canvas);
  const auto fg=hc ? GetSysColor(COLOR_WINDOWTEXT) : palette.ink;
  SetDCBrushColor(dc,bg);
  FillRect(dc,&d.rcItem,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
  const int width=d.rcItem.right, height=d.rcItem.bottom;
  const int pad=slate::Px(ctl,16);
  const int size=slate::Px(ctl,rail ? 32 : 68);
  auto icon=static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(32512),
      IMAGE_ICON, size,size, LR_SHARED));
  const int dpi=static_cast<int>(GetDpiForWindow(ctl));
  const auto& fonts=w.theme.fonts;
  if (rail) {
    if (!hc) {
      RECT edge{d.rcItem.right-1,d.rcItem.top,d.rcItem.right,d.rcItem.bottom};
      mono::Fill(dc,edge,palette.line);
    }
    const int logo=slate::Px(ctl,28);
    RECT tile{pad,pad,pad+logo,pad+logo};
    if (!hc) mono::Elevated(dc,tile,palette,dpi,false,mono::Radius::kRow);
    if (icon) DrawIconEx(dc,tile.left+slate::Px(ctl,4),tile.top+slate::Px(ctl,4),icon,
                         logo-slate::Px(ctl,8),logo-slate::Px(ctl,8),0,nullptr,DI_NORMAL);
    RECT brand{tile.right+slate::Px(ctl,8),tile.top-slate::Px(ctl,2),width-pad,tile.top+slate::Px(ctl,15)};
    mono::Label(dc,L"NORT",brand,fg,fonts.body,DT_SINGLELINE|DT_VCENTER|DT_LEFT);
    RECT tag{brand.left,brand.bottom-slate::Px(ctl,1),width-pad,tile.top+slate::Px(ctl,27)};
    mono::Label(dc,L"MONOCHROME",tag,hc?fg:palette.inkMuted,fonts.caption,
                DT_SINGLELINE|DT_TOP|DT_LEFT);
    const mono::Icon marks[4]={mono::Icon::Home,mono::Icon::Star,mono::Icon::Sliders,mono::Icon::Check};
    const int step=slate::Px(ctl,34);
    int top=tile.bottom+slate::Px(ctl,22);
    for (int i=0;i<4;++i) {
      RECT box{slate::Px(ctl,8),top,width-slate::Px(ctl,8),top+step};
      mono::NavRow(dc,box,steps[i].Get(w.es),marks[i],i==w.page,false,palette,fonts,dpi);
      top+=step+slate::Px(ctl,4);
    }
    RECT track{pad,height-pad-slate::Px(ctl,8),width-pad,height-pad-slate::Px(ctl,5)};
    mono::Rounded(dc,track,hc?GetSysColor(COLOR_BTNFACE):palette.smoke,
                  hc?GetSysColor(COLOR_WINDOWTEXT):palette.smoke,2);
    RECT done=track;
    done.right=track.left+(track.right-track.left)*(w.page+1)/4;
    mono::Rounded(dc,done,hc?GetSysColor(COLOR_HIGHLIGHT):palette.accent,
                  hc?GetSysColor(COLOR_HIGHLIGHT):palette.accent,2);
    RECT foot{pad,track.top-slate::Px(ctl,18),width-pad,track.top-slate::Px(ctl,4)};
    const std::wstring position=L"STEP "+std::to_wstring(w.page+1)+L" / 4";
    mono::Label(dc,position,foot,hc?fg:palette.inkMuted,fonts.caption,
                DT_SINGLELINE|DT_VCENTER|DT_LEFT);
  } else {
    mono::Fill(dc,d.rcItem,hc?GetSysColor(COLOR_WINDOW):palette.canvas);
    RECT card=d.rcItem;
    InflateRect(&card,-slate::Px(ctl,10),-slate::Px(ctl,6));
    if (!hc) mono::Glass(dc,card,palette,dpi);
    const int mark=slate::Px(ctl,44);
    RECT tile{(card.left+card.right-mark)/2,card.top+slate::Px(ctl,9),0,0};
    tile.right=tile.left+mark; tile.bottom=tile.top+mark;
    if (!hc) mono::Elevated(dc,tile,palette,dpi,true,mono::Radius::kRow);
    if (icon) DrawIconEx(dc,tile.left+slate::Px(ctl,8),tile.top+slate::Px(ctl,8),icon,
                         mark-slate::Px(ctl,16),mark-slate::Px(ctl,16),0,nullptr,DI_NORMAL);
    RECT word{card.left+slate::Px(ctl,8),tile.bottom+slate::Px(ctl,4),
              card.right-slate::Px(ctl,8),tile.bottom+slate::Px(ctl,22)};
    mono::Label(dc,L"NORT",word,hc?fg:palette.ink,fonts.title,
                DT_SINGLELINE|DT_VCENTER|DT_CENTER);
    RECT motto{card.left+slate::Px(ctl,8),word.bottom,card.right-slate::Px(ctl,8),
               word.bottom+slate::Px(ctl,15)};
    mono::Label(dc,L"More speed. Less waste.",motto,hc?fg:palette.inkMuted,fonts.caption,
                DT_SINGLELINE|DT_VCENTER|DT_CENTER);
  }
  RestoreDC(dc,saved);
}

void WelcomePage(HWND dlg,Welcome& w) {
  const bool es=w.es;
  SetWindowTextW(dlg,es ? L"NORT · Bienvenida" : L"NORT · Welcome");
  Label(dlg,131,welcome_head[w.page].Get(es));
  Label(dlg,132,welcome_body[w.page].Get(es));
  Label(dlg,144,es ? L"Nombre del perfil" : L"Profile name");
  Label(dlg,145,es ? L"Idioma" : L"Language");
  Label(dlg,147,es ? L"Buscador" : L"Search engine");
  Label(dlg,149,es ? L"Al iniciar NORT" : L"When NORT starts");
  Label(dlg,153,es ? L"Atrás" : L"Back");
  Label(dlg,IDCANCEL,es ? L"Omitir" : L"Skip setup");
  Label(dlg,IDOK,w.page==0 ? (es ? L"Comenzar" : L"Get started") :
        w.page==3 ? (es ? L"Empezar a navegar" : L"Start browsing") : (es ? L"Continuar" : L"Continue"));
  for (int id:{144,112,145,146,147,148,149,150}) Visible(dlg,id,w.page==2);
  Visible(dlg,143,w.page==0);
  Visible(dlg,151,w.page==1);
  Visible(dlg,152,w.page==3);
  Visible(dlg,153,w.page!=0);
  Visible(dlg,IDCANCEL,w.page!=3);
  if (w.page==1)
    Choices(dlg,151,{es ? L"Continuar sin importar" : L"Continue without importing",
                     es ? L"Importar favoritos desde HTML" : L"Import favorites from HTML"},w.import ? 1 : 0,34);
  if (w.page==2) {
    Choices(dlg,146,{L"English",L"Español"},es ? 1 : 0,20);
    Choices(dlg,148,{L"DuckDuckGo",L"Google"},w.use_google ? 1 : 0,20);
    Choices(dlg,150,{es ? L"Restaurar pestañas" : L"Restore tabs",L"NORT Home"},w.restore ? 0 : 1,18);
  }
  if (w.page==3) {
    std::wstring summary = es ? L"Perfil    " : L"Profile    ";
    summary += InputName(dlg)+(es ? L"\r\n\r\nBuscador    " : L"\r\n\r\nSearch engine    ");
    summary += w.use_google ? L"Google" : L"DuckDuckGo";
    summary += es ? L"\r\n\r\nInicio    " : L"\r\n\r\nStartup    ";
    summary += w.restore ? (es ? L"Restaurar pestañas" : L"Restore tabs") : L"NORT Home";
    if (w.import) summary += es ? L"\r\n\r\nAl continuar, se abrirá el selector de HTML." : L"\r\n\r\nYour HTML file picker opens next.";
    Label(dlg,152,summary.c_str());
  }
  InvalidateRect(GetDlgItem(dlg,141),nullptr,TRUE);
}

INT_PTR CALLBACK WelcomeDialog(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
  auto* w=reinterpret_cast<Welcome*>(GetWindowLongPtrW(dlg,DWLP_USER));
  if (msg==WM_INITDIALOG) {
    w=reinterpret_cast<Welcome*>(lp);
    SetWindowLongPtrW(dlg,DWLP_USER,lp);
    w->theme.Init(dlg,131);
    SendDlgItemMessageW(dlg,112,EM_SETLIMITTEXT,64,0);
    Label(dlg,112,Name(active).c_str());
    WelcomePage(dlg,*w);
    SetFocus(GetDlgItem(dlg,IDOK));
    return FALSE;
  }
  if (!w) return FALSE;
  if (const auto color=w->theme.Colors(msg,wp,lp,131)) return color;
  if (msg==WM_DRAWITEM) {
    const auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
    if (d.CtlType==ODT_BUTTON) w->theme.Button(d);
    else if (d.CtlType==ODT_LISTBOX && d.itemID!=static_cast<UINT>(-1))
      w->theme.Row(d,slate::RowText(d.hwndItem,d.itemID));
    else if (d.CtlID==141 || d.CtlID==143) PaintWelcome(d,*w);
    return TRUE;
  }
  if (msg==WM_ERASEBKGND) {
    RECT area{}; GetClientRect(dlg,&area);
    mono::Backdrop(reinterpret_cast<HDC>(wp),area,w->theme.palette);
    return TRUE;
  }
  if (msg!=WM_COMMAND) return FALSE;
  const int cmd=LOWORD(wp);
  if (cmd==IDCANCEL) { EndDialog(dlg,IDCANCEL); return TRUE; }
  if (HIWORD(wp)==LBN_SELCHANGE) {
    if (cmd==151) w->import=Selection(dlg,151)==1;
    if (cmd==148) w->use_google=Selection(dlg,148)==1;
    if (cmd==150) w->restore=Selection(dlg,150)==0;
    if (cmd==146) {
      w->es=Selection(dlg,146)==1;
      WelcomePage(dlg,*w);
      SetFocus(GetDlgItem(dlg,146));
    }
    return TRUE;
  }
  if (cmd==153 && w->page>0) --w->page;
  else if (cmd==IDOK) {
    if (w->page==2 && !ValidName(InputName(dlg))) {
      SetFocus(GetDlgItem(dlg,112));
      Label(dlg,132,w->es ? L"Escribe un nombre para este perfil." : L"Enter a name for this profile.");
      return TRUE;
    }
    if (w->page==3) {
      const auto name=InputName(dlg);
      if (!Write(L"Names",active.c_str(),name.c_str()) ||
          !Write(L"Search",active.c_str(),w->use_google ? L"1" : L"0") ||
          !Write(L"Language",active.c_str(),w->es ? L"es" : L"en") ||
          !Write(L"Startup",L"Profile",active.c_str()) ||
          !Write(L"Welcome",L"State",L"complete")) {
        Label(dlg,132,w->es ? L"No se pudieron guardar los ajustes. Reintenta o cierra la ventana." :
                              L"Settings could not be saved. Retry or close the window.");
        return TRUE;
      }
      welcome_restore=w->restore;
      import_on_start=w->import;
      EndDialog(dlg,IDOK);
      return TRUE;
    }
    ++w->page;
  } else return FALSE;
  WelcomePage(dlg,*w);
  SetFocus(GetDlgItem(dlg,w->page==2 ? 112 : IDOK));
  return TRUE;
}

// One vector mark per settings category, so the index reads at a glance. The
// numbers are the stable page ids, not the visible order.
mono::Icon PageIcon(int page) {
  switch (page) {
    case 0: return mono::Icon::Home;
    case 1: return mono::Icon::Palette;
    case 2: return mono::Icon::User;
    case 3: return mono::Icon::Search;
    case 4: return mono::Icon::Shield;
    case 5: return mono::Icon::Download;
    case 6: return mono::Icon::Clock;
    case 7: return mono::Icon::Globe;
    default: return mono::Icon::Info;
  }
}

struct Settings {
  slate::Theme theme;
  bool restore;
  bool use_google;
  bool es;
  int page = 0;
};
void SettingsPage(HWND dlg,Settings& s) {
  const bool es=s.es;
  SetWindowTextW(dlg,es ? L"NORT · Ajustes" : L"NORT · Settings");
  Label(dlg,163,es ? L"Ajustes" : L"Settings");
  Label(dlg,131,categories[s.page].Get(es));
  Label(dlg,132,setting_body[s.page].Get(es));
  Label(dlg,164,es ? L"Gestionar perfiles" : L"Manage profiles");
  Label(dlg,IDCANCEL,es ? L"Cancelar" : L"Cancel");
  Label(dlg,IDOK,es ? L"Guardar" : L"Save");
  std::vector<std::wstring> nav;
  int selected_page=0;
  for (int page:setting_pages) {
    if (page==s.page) selected_page=static_cast<int>(nav.size());
    nav.emplace_back(categories[page].Get(es));
  }
  Choices(dlg,161,nav,selected_page,34);
  Visible(dlg,162,s.page==0 || s.page==3 || s.page==7);
  Visible(dlg,164,s.page==2 || s.page==5 || s.page==6 || s.page==8);
  if (s.page==6) Label(dlg,164,es ? L"Abrir Feather Control Center" : L"Open Feather Control Center");
  if (s.page==5) Label(dlg,164,es ? L"Elegir carpeta de descargas" : L"Choose download folder");
  if (s.page==8) Label(dlg,164,es ? L"Aplicaciones predeterminadas de Windows" : L"Windows default apps");
  if (s.page==0)
    Choices(dlg,162,{es ? L"Restaurar pestañas" : L"Restore tabs",L"NORT Home"},s.restore ? 0 : 1,34);
  if (s.page==3) Choices(dlg,162,{L"DuckDuckGo",L"Google"},s.use_google ? 1 : 0,34);
  if (s.page==7) Choices(dlg,162,{L"English",L"Español"},s.es ? 1 : 0,34);
}
INT_PTR CALLBACK SettingsDialog(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
  auto* s=reinterpret_cast<Settings*>(GetWindowLongPtrW(dlg,DWLP_USER));
  if (msg==WM_INITDIALOG) {
    s=reinterpret_cast<Settings*>(lp); SetWindowLongPtrW(dlg,DWLP_USER,lp);
    s->theme.Init(dlg,131);
    if (s->theme.heading) SendDlgItemMessageW(dlg,163,WM_SETFONT,reinterpret_cast<WPARAM>(s->theme.heading),TRUE);
    SettingsPage(dlg,*s);
    SetFocus(GetDlgItem(dlg,161));
    return FALSE;
  }
  if (!s) return FALSE;
  if (msg==WM_SETTINGCHANGE) { s->theme.Init(dlg,131); InvalidateRect(dlg,nullptr,TRUE); return TRUE; }
  if (const auto color=s->theme.Colors(msg,wp,lp,131,163)) return color;
  if (msg==WM_DRAWITEM) {
    const auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
    if (d.CtlType==ODT_BUTTON) s->theme.Button(d);
    else if (d.CtlType==ODT_LISTBOX && d.itemID!=static_cast<UINT>(-1)) {
      const auto label=slate::RowText(d.hwndItem,d.itemID);
      if (d.CtlID==161) {
        constexpr int pages=static_cast<int>(sizeof(setting_pages)/sizeof(setting_pages[0]));
        const int page=d.itemID<static_cast<UINT>(pages) ? setting_pages[d.itemID] : 0;
        s->theme.NavRow(d,label,PageIcon(page));
      } else {
        s->theme.Row(d,label);
      }
    }
    return TRUE;
  }
  if (msg==WM_ERASEBKGND) {
    RECT area{}; GetClientRect(dlg,&area);
    mono::Backdrop(reinterpret_cast<HDC>(wp),area,s->theme.palette);
    return TRUE;
  }
  if (msg!=WM_COMMAND) return FALSE;
  const int cmd=LOWORD(wp);
  if (cmd==IDCANCEL) {
    download_settings_requested=false;
    EndDialog(dlg,IDCANCEL);return TRUE;
  }
  if (cmd==164) {
    if (s->page==6) {
      feather_settings_requested=true;
      SendMessageW(dlg,WM_COMMAND,IDOK,0);
      return TRUE;
    }
    if (s->page==5) {
      download_settings_requested=true;
      // Apply pending preferences before leaving for the native folder picker.
      SendMessageW(dlg,WM_COMMAND,IDOK,0);
      return TRUE;
    }
    if (s->page==8) {
      if (reinterpret_cast<INT_PTR>(ShellExecuteW(dlg,L"open",
          L"ms-settings:defaultapps?registeredAppUser=NORT%20Browser",nullptr,nullptr,SW_SHOWNORMAL))<=32)
        Label(dlg,132,NortText(L"Could not open Windows Settings.",L"No se pudieron abrir los ajustes de Windows."));
      return TRUE;
    }
    ChooseNextProfile(dlg);
    if (NortRestartRequested()) EndDialog(dlg,IDCANCEL);
    return TRUE;
  }
  if (cmd==161 && HIWORD(wp)==LBN_SELCHANGE) {
    const int index=Selection(dlg,161);
    if (index>=0 && index<static_cast<int>(std::size(setting_pages))) {
      s->page=setting_pages[index]; SettingsPage(dlg,*s);
    }
    return TRUE;
  }
  if (cmd==162 && HIWORD(wp)==LBN_SELCHANGE) {
    const int selection=Selection(dlg,162);
    if (s->page==0) s->restore=selection==0;
    if (s->page==3) s->use_google=selection==1;
    if (s->page==7) {
      s->es=selection==1; SettingsPage(dlg,*s); SetFocus(GetDlgItem(dlg,162));
    }
    return TRUE;
  }
  if (cmd==IDOK) {
    if (!Write(L"Search",active.c_str(),s->use_google ? L"1" : L"0") ||
        !Write(L"Language",active.c_str(),s->es ? L"es" : L"en")) {
      Label(dlg,132,s->es ? L"No se pudieron guardar los ajustes." : L"Settings could not be saved.");
      return TRUE;
    }
    google.store(s->use_google); spanish.store(s->es);
    EndDialog(dlg,IDOK);
    return TRUE;
  }
  return FALSE;
}
} // namespace

bool ChooseNextProfile(HWND owner) {
  Picker picker;
  return DialogBoxParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(110),owner,ProfileDialog,
                         reinterpret_cast<LPARAM>(&picker))==1;
}
bool ShowNortSettings(HWND owner,bool& restore_tabs) {
  download_settings_requested=false;
  feather_settings_requested=false;
  Settings s{{},restore_tabs,UseGoogleSearch(),NortSpanish()};
  if (DialogBoxParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(160),owner,SettingsDialog,
                      reinterpret_cast<LPARAM>(&s))!=IDOK) return false;
  restore_tabs=s.restore;
  return true;
}
bool ConsumeDownloadSettingsRequest() {
  const bool requested=download_settings_requested;
  download_settings_requested=false;
  return requested;
}
bool WelcomeRestorePreference(bool& restore_tabs) {
  if (!welcome_restore) return false;
  restore_tabs=*welcome_restore; welcome_restore.reset();
  return true;
}
bool NortRestartRequested() {return restart_requested;}
void CancelNortRestart() {restart_requested=false;}
void RestartNortAfterShutdown() {
  if (!restart_requested) return;
  restart_requested=false;
  wchar_t exe[32768]{};
  const DWORD size=GetModuleFileNameW(nullptr,exe,32768);
  STARTUPINFOW startup{}; startup.cb=sizeof(startup);
  PROCESS_INFORMATION child{};
  if (!size || size>=32768 || !CreateProcessW(exe,nullptr,nullptr,nullptr,FALSE,0,nullptr,nullptr,&startup,&child)) {
    Error(nullptr,L"Open NORT again to start the selected profile.",L"Abre NORT de nuevo para iniciar el perfil seleccionado.");
    return;
  }
  CloseHandle(child.hThread); CloseHandle(child.hProcess);
}
bool SelectStartupProfile() {
  wchar_t connected_mode[2]{};
  const bool connected = GetEnvironmentVariableW(L"NORT_CONNECTED",connected_mode,2)==1 && connected_mode[0]==L'1';
  wchar_t fixture[32768]{};
  DWORD n = GetEnvironmentVariableW(L"NORT_TEST_STORAGE_ROOT",fixture,32768);
  if (n) {
    if (n >= 32768 || !fs::path(fixture).is_absolute()) return false;
    root = fs::path(fixture) / (connected ? L"NORT Connected" : L"NORT Browser");
  } else {
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local))) return false;
    wchar_t exe[32768]{};
    DWORD len = GetModuleFileNameW(nullptr,exe,32768);
    std::error_code ec;
    std::error_code liquid_ec;
    const auto exe_dir = len && len < 32768 ? fs::path(exe).parent_path() : fs::path();
    const bool portable = !exe_dir.empty() && fs::exists(exe_dir/L"NORT.portable",ec);
    // MISSION-018 builds carry a NORT.liquid marker so the experimental edition
    // keeps its own profiles instead of sharing the stable browser's data.
    const bool liquid = !exe_dir.empty() && fs::exists(exe_dir/L"NORT.liquid",liquid_ec);
    root = fs::path(local) / (liquid ? L"NORT Liquid Signature" :
                           connected ? (portable ? L"NORT Connected Portable" : L"NORT Connected") :
                                       (portable ? L"NORT Portable" : L"NORT Browser"));
    CoTaskMemFree(local);
    if (!len || len >= 32768 || ec) return false;
  }
  std::error_code ec;
  if (!PlainPath(root) || !PlainPath(root / L"Profiles") || !PlainPath(root / L"profiles.ini")) return false;
  fs::create_directories(root,ec);
  if (ec) return false;
  active = Value(L"Startup",L"Profile",kDefault);
  if (!IsId(active)) return false;
  const auto language = Value(L"Language",active.c_str(),L"system");
  spanish.store(language==L"es" || (language==L"system" && SystemSpanish()));
  wchar_t show_test_welcome[2]{};
  const bool fixture_welcome = n && GetEnvironmentVariableW(L"NORT_TEST_WELCOME",show_test_welcome,2)==1 &&
                               show_test_welcome[0]==L'1';
  const bool profile_exists=fs::exists(root / L"profiles.ini",ec);
  if (ec) return false;
  // Only a genuinely new configuration gets the new default. A legacy profile
  // without a search key retains its prior DuckDuckGo fallback.
  if (!profile_exists && !Write(L"Search",active.c_str(),L"1")) return false;
  // An existing configuration without this marker belongs to an older release.
  // A pending marker identifies a first run interrupted before its final write.
  if ((!n || fixture_welcome) && (!profile_exists || Value(L"Welcome",L"State",L"")==L"pending")) {
    if (!Write(L"Welcome",L"State",L"pending")) return false;
    Welcome w;
    w.es=NortSpanish();
    w.use_google=Value(L"Search",active.c_str(),L"0")==L"1";
    const auto result=DialogBoxParamW(GetModuleHandleW(L"NORT.dll"),MAKEINTRESOURCEW(140),nullptr,
                                      WelcomeDialog,reinterpret_cast<LPARAM>(&w));
    if (result==-1) return false;
    if (result!=IDOK && (!Write(L"Startup",L"Profile",active.c_str()) ||
                        !Write(L"Welcome",L"State",L"complete"))) return false;
    active = Value(L"Startup",L"Profile",kDefault);
  }
  if (!IsId(active)) return false;
  const auto saved_language=Value(L"Language",active.c_str(),L"system");
  spanish.store(saved_language==L"es" || (saved_language==L"system" && SystemSpanish()));
  google = Value(L"Search",active.c_str(),L"0")==L"1";
  current = Directory(active);
  if (!PlainPath(current) || !PlainPath(current / L"Web") || !PlainPath(current / L"browser.sqlite3") ||
      (active != kDefault && !fs::is_directory(current,ec))) return false;
  wchar_t mode[8]{};
  temporary = n && GetEnvironmentVariableW(L"NORT_TEST_TEMPORARY_CEF",mode,8)==1 && mode[0]==L'1';
  return true;
}
const fs::path& CurrentProfile() { return current; }
bool UseTemporaryEngine() { return temporary; }
bool UseGoogleSearch() { return google.load(); }
bool ImportAtStartup() { return import_on_start; }


bool NortSpanish() {return spanish.load();}
const wchar_t* NortText(const wchar_t* english,const wchar_t* translation) {
  return NortSpanish() ? translation : english;
}

bool ConsumeFeatherSettingsRequest() {
  const bool requested=feather_settings_requested;feather_settings_requested=false;return requested;
}
