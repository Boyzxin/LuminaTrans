; LuminaTrans AI — Inno Setup 6 Windows Installer & Uninstaller Script
; Builds LuminaTrans_Setup.exe with Turkish + English Wizard, Program Files / User Install,
; Desktop Shortcut, Start Menu, Auto-Start Option, and Full Windows Program Ekle/Kaldir Uninstaller!

#define MyAppName "LuminaTrans AI"
#define MyAppVersion "3.5.0"
#define MyAppPublisher "Boyzxin"
#define MyAppURL "https://github.com/Boyzxin/LuminaTrans"
#define MyAppExeName "LuminaTrans.exe"

[Setup]
AppId={{8F4A2B1C-6D3E-4F90-9A1B-7C5E3D2F8A41}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
DefaultDirName={autopf}\LuminaTrans
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
; Allows clean install both with AND without Administrator rights (User chooses!)
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
OutputDir=..\dist
OutputBaseFilename=LuminaTrans_Setup
SetupIconFile=..\assets\app.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
UninstallDisplayName={#MyAppName} {#MyAppVersion}
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
AppMutex=Global\LuminaTransAI_Mutex_v2
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "turkish"; MessagesFile: "compiler:Languages\Turkish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"
Name: "autostart"; Description: "Windows açılışında otomatik başlat (Sistem Tepsisi)"; GroupDescription: "Başlangıç Seçenekleri:"; Flags: unchecked

[Files]
Source: "..\build\Release\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\{#MyAppName} Kaldır (Uninstall)"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "LuminaTransAI"; ValueData: """{app}\{#MyAppExeName}"" --minimized"; Flags: uninsdeletevalue; Tasks: autostart

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{#MyAppName} uygulamasını şimdi başlat"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{userappdata}\LuminaTrans"
Type: dirifempty; Name: "{app}"
