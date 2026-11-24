[Setup]
AppId=NORT.Browser.Test
AppName=NORT Browser
AppVersion=0.9.0
AppPublisher=NORT Browser
VersionInfoVersion=0.9.0.0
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

[Run]
Filename: "{app}\NORT.exe"; Description: "Open NORT Browser"; Flags: nowait postinstall skipifsilent
