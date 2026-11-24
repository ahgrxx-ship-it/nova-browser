[Setup]
AppId=NORT.Browser.Test
AppName=NORT Browser
AppVersion=0.10.0
AppPublisher=NORT Browser
VersionInfoVersion=0.10.0.0
VersionInfoProductName=NORT Browser
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DefaultDirName={localappdata}\Programs\NORT Browser
DisableDirPage=no
DefaultGroupName=NORT Browser
OutputBaseFilename=NORT-Setup-x64
SetupIconFile=..\resources\nort.ico
UninstallDisplayIcon={app}\NORT.exe
WizardStyle=modern
Compression=lzma2/fast
SolidCompression=yes
CloseApplications=yes
RestartApplications=no

[Tasks]
Name: desktopicon; Description: "Create a desktop shortcut"

[Files]
Source: "{#Package}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs; Excludes: "NORT.portable"

[Icons]
Name: "{userprograms}\NORT Browser"; Filename: "{app}\NORT.exe"
Name: "{userdesktop}\NORT Browser"; Filename: "{app}\NORT.exe"; Tasks: desktopicon

[Registry]
Root: HKCU; Subkey: "Software\Classes\NORT.Browser.URL"; ValueType: string; ValueData: "NORT web link"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\NORT.Browser.URL"; ValueType: string; ValueName: "URL Protocol"; ValueData: ""
Root: HKCU; Subkey: "Software\Classes\NORT.Browser.URL\DefaultIcon"; ValueType: string; ValueData: "{app}\NORT.exe,0"
Root: HKCU; Subkey: "Software\Classes\NORT.Browser.URL\shell\open\command"; ValueType: string; ValueData: """{app}\NORT.exe"" ""%1"""
Root: HKCU; Subkey: "Software\NORT Browser\Capabilities"; ValueType: string; ValueName: "ApplicationName"; ValueData: "NORT Browser"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\NORT Browser\Capabilities"; ValueType: string; ValueName: "ApplicationDescription"; ValueData: "NORT Browser for HTTP and HTTPS"
Root: HKCU; Subkey: "Software\NORT Browser\Capabilities\URLAssociations"; ValueType: string; ValueName: "http"; ValueData: "NORT.Browser.URL"
Root: HKCU; Subkey: "Software\NORT Browser\Capabilities\URLAssociations"; ValueType: string; ValueName: "https"; ValueData: "NORT.Browser.URL"
Root: HKCU; Subkey: "Software\RegisteredApplications"; ValueType: string; ValueName: "NORT Browser"; ValueData: "Software\NORT Browser\Capabilities"; Flags: uninsdeletevalue

[Run]
Filename: "ms-settings:defaultapps?registeredAppUser=NORT%20Browser"; Description: "Choose default apps in Windows Settings"; Flags: shellexec postinstall unchecked skipifsilent
Filename: "{app}\NORT.exe"; Description: "Open NORT Browser"; Flags: nowait postinstall skipifsilent
