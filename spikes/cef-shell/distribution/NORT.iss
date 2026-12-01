[Setup]
#ifdef Connected
AppId=NORT.Connected.Experimental
AppName=NORT Connected Experimental
DefaultDirName={localappdata}\Programs\NORT Connected Experimental
DefaultGroupName=NORT Connected Experimental
OutputBaseFilename=NORT-Connected-Setup-x64
#else
AppId=NORT.Browser.Test
AppName=NORT Browser
DefaultDirName={localappdata}\Programs\NORT Browser
DefaultGroupName=NORT Browser
OutputBaseFilename=NORT-Setup-x64
#endif
AppVersion=0.20.0-preview.5
AppPublisher=NORT Browser
VersionInfoVersion=0.20.0.5
VersionInfoProductName=NORT Browser
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DisableDirPage=no
SetupIconFile=..\resources\nort.ico
UninstallDisplayIcon={app}\NORT.exe
#if Ver >= 0x06060000
WizardStyle=modern dark
#else
WizardStyle=modern
#endif
Compression=lzma2/fast
SolidCompression=yes
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\\Spanish.isl"

[CustomMessages]
english.DesktopShortcut=Create a desktop shortcut
spanish.DesktopShortcut=Crear un acceso directo en el escritorio
english.DefaultApps=Choose default apps in Windows Settings
spanish.DefaultApps=Elegir aplicaciones predeterminadas en Windows
english.OpenBrowser=Open NORT Browser
spanish.OpenBrowser=Abrir NORT Browser

[Tasks]
Name: desktopicon; Description: "{cm:DesktopShortcut}"

[Files]
Source: "{#Package}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs; Excludes: "NORT.portable"

[Icons]
#ifdef Connected
Name: "{userprograms}\NORT Connected Experimental"; Filename: "{app}\NORT-Connected.exe"
Name: "{userdesktop}\NORT Connected Experimental"; Filename: "{app}\NORT-Connected.exe"; Tasks: desktopicon
#else
Name: "{userprograms}\NORT Browser"; Filename: "{app}\NORT.exe"
Name: "{userdesktop}\NORT Browser"; Filename: "{app}\NORT.exe"; Tasks: desktopicon
#endif

[Registry]
#ifndef Connected
Root: HKCU; Subkey: "Software\Classes\NORT.Browser.URL"; ValueType: string; ValueData: "NORT web link"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\NORT.Browser.URL"; ValueType: string; ValueName: "URL Protocol"; ValueData: ""
Root: HKCU; Subkey: "Software\Classes\NORT.Browser.URL\DefaultIcon"; ValueType: string; ValueData: "{app}\NORT.exe,0"
Root: HKCU; Subkey: "Software\Classes\NORT.Browser.URL\shell\open\command"; ValueType: string; ValueData: """{app}\NORT.exe"" ""%1"""
Root: HKCU; Subkey: "Software\NORT Browser\Capabilities"; ValueType: string; ValueName: "ApplicationName"; ValueData: "NORT Browser"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\NORT Browser\Capabilities"; ValueType: string; ValueName: "ApplicationDescription"; ValueData: "NORT Browser for HTTP and HTTPS"
Root: HKCU; Subkey: "Software\NORT Browser\Capabilities\URLAssociations"; ValueType: string; ValueName: "http"; ValueData: "NORT.Browser.URL"
Root: HKCU; Subkey: "Software\NORT Browser\Capabilities\URLAssociations"; ValueType: string; ValueName: "https"; ValueData: "NORT.Browser.URL"
Root: HKCU; Subkey: "Software\RegisteredApplications"; ValueType: string; ValueName: "NORT Browser"; ValueData: "Software\NORT Browser\Capabilities"; Flags: uninsdeletevalue
#endif

[Run]
#ifdef Connected
Filename: "{app}\NORT-Connected.exe"; Description: "{cm:OpenBrowser}"; Flags: nowait postinstall skipifsilent
#else
Filename: "ms-settings:defaultapps?registeredAppUser=NORT%20Browser"; Description: "{cm:DefaultApps}"; Flags: shellexec postinstall unchecked skipifsilent
Filename: "{app}\NORT.exe"; Description: "{cm:OpenBrowser}"; Flags: nowait postinstall skipifsilent
#endif
