#define MyAppName "SaveSync"
#define MyAppVersion "0.1.4"
#define MyAppPublisher "Luccas Melo"
#define MyAppExeName "savesync.exe"

[Setup]
AppId={{8F3A1C2E-5B7D-4E9F-1A2B-3C4D5E6F7A8B}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={localappdata}\Programs\SaveSync\app
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputBaseFilename=SaveSync-Setup-{#MyAppVersion}
OutputDir=..\..\release
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no
UninstallDisplayIcon={app}\{#MyAppExeName}
SetupIconFile=..\ui\public\favicon.ico

[Languages]
Name: "portuguese"; MessagesFile: "compiler:Languages\Portuguese.isl"

[Tasks]
Name: "desktopicon"; Description: "Criar atalho na Área de Trabalho"; GroupDescription: "Atalhos:"

[Files]
Source: "..\build\savesync.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\savesync-cli.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\manifest.bin"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\WebView2Loader.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\portable-games.json"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\switch-media.bin"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\switch-media.idx"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\switch-catalog.tsv"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\TITLEDB-LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\webui\*"; DestDir: "{app}\webui"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch {#MyAppName}"; Flags: nowait postinstall skipifsilent