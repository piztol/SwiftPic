; Builds the installer of SwiftPic with Inno Setup 7:
;   ISCC.exe /DAppVersion=1.0.8 /DSourceDir=<folder with the program files> /O<output folder> SwiftPic.iss

#ifndef AppVersion
  #error Set the version with /DAppVersion=x.y.z
#endif
#ifndef SourceDir
  #error Set the folder with the program files with /DSourceDir=...
#endif
; Can be changed to test the installer without touching an installed SwiftPic
#ifndef AppName
  #define AppName "SwiftPic"
#endif
#ifndef AppGuid
  #define AppGuid "6B0E2C5B-7D0C-4C39-9B2A-5F1D3A8E7C41"
#endif
#ifndef ProgId
  #define ProgId "SwiftPicImageFile"
#endif

[Setup]
AppId={{{#AppGuid}}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=Luke.W
AppPublisherURL=https://github.com/piztol/SwiftPic
AppSupportURL=https://github.com/piztol/SwiftPic/issues
AppUpdatesURL=https://github.com/piztol/SwiftPic/releases/latest
VersionInfoVersion={#AppVersion}
PrivilegesRequired=lowest
DefaultDirName={autopf}\{#AppName}
DisableProgramGroupPage=yes
DisableReadyPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
; Asks to close SwiftPic, so that unsaved changes are not lost
AppMutex=SwiftPicInstance
CloseApplications=no
WizardStyle=modern dynamic
WizardImageFile=side.png
WizardSmallImageFile=small.png
WizardImageFileDynamicDark=side.png
WizardSmallImageFileDynamicDark=small.png
SetupIconFile=..\..\src\JPEGView\res\SwiftPic.ico
UninstallDisplayIcon={app}\SwiftPic.exe
OutputBaseFilename={#AppName}-{#AppVersion}-x64-setup
Compression=lzma2/max
SolidCompression=yes
ShowLanguageDialog=no

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "zh"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
Name: "zhtw"; MessagesFile: "compiler:Languages\ChineseTraditional.isl"

[CustomMessages]
en.RemoveSettings=Do you also want to remove your SwiftPic settings?
zh.RemoveSettings=是否同时删除你的 SwiftPic 设置？
zhtw.RemoveSettings=是否同時刪除你的 SwiftPic 設定？

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\SwiftPic.exe"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\SwiftPic.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\SwiftPic.exe"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

[Code]
const
  BaseKey = 'Software\{#AppName}';
  ProgIdKey = 'Software\Classes\{#ProgId}';

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Command: String;
begin
  if CurUninstallStep <> usPostUninstall then
    Exit;
  // The file types may belong to another copy of SwiftPic, for example an unzipped one
  if RegQueryStringValue(HKCU, ProgIdKey + '\shell\open\command', '', Command) and
    (Pos(Lowercase(ExpandConstant('{app}\')), Lowercase(Command)) > 0) then
  begin
    RegDeleteKeyIncludingSubkeys(HKCU, ProgIdKey);
    RegDeleteValue(HKCU, 'Software\RegisteredApplications', '{#AppName}');
    RegDeleteKeyIncludingSubkeys(HKCU, BaseKey + '\Capabilities');
  end;
  if RegKeyExists(HKCU, BaseKey + '\Settings') and
    (SuppressibleMsgBox(CustomMessage('RemoveSettings'), mbConfirmation, MB_YESNO or MB_DEFBUTTON2, IDNO) = IDYES) then
    RegDeleteKeyIncludingSubkeys(HKCU, BaseKey + '\Settings');
  RegDeleteKeyIfEmpty(HKCU, BaseKey);
end;
