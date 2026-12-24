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
AppPublisher=Luke W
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
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "ja"; MessagesFile: "compiler:Languages\Japanese.isl"
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"

[CustomMessages]
en.RemoveSettings=Do you also want to remove your SwiftPic settings?
zh.RemoveSettings=是否同时删除你的 SwiftPic 设置？
zhtw.RemoveSettings=是否同時刪除你的 SwiftPic 設定？
de.RemoveSettings=Möchten Sie auch Ihre SwiftPic-Einstellungen entfernen?
fr.RemoveSettings=Voulez-vous aussi supprimer vos paramètres SwiftPic ?
es.RemoveSettings=¿Quiere eliminar también su configuración de SwiftPic?
ja.RemoveSettings=SwiftPic の設定も削除しますか？
ptbr.RemoveSettings=Deseja remover também as suas configurações do SwiftPic?
ru.RemoveSettings=Удалить также ваши настройки SwiftPic?
en.TakeOver=Open images with this copy instead of the one in %1
zh.TakeOver=改用这一份打开图片，不再使用 %1 里的那份
zhtw.TakeOver=改用這一份開啟圖片，不再使用 %1 裡的那份
de.TakeOver=Bilder mit dieser Kopie öffnen statt mit der in %1
fr.TakeOver=Ouvrir les images avec cette copie au lieu de celle dans %1
es.TakeOver=Abrir las imágenes con esta copia en lugar de la de %1
ja.TakeOver=%1 の SwiftPic の代わりに、こちらで画像を開く
ptbr.TakeOver=Abrir imagens com esta cópia em vez da que está em %1
ru.TakeOver=Открывать изображения этой копией вместо копии в %1
en.SetDefault=Set as default image viewer (opens the Windows settings)
zh.SetDefault=设为默认看图程序（打开 Windows 设置）
zhtw.SetDefault=設為預設看圖程式（開啟 Windows 設定）
de.SetDefault=Als Standard-Bildbetrachter festlegen (öffnet die Windows-Einstellungen)
fr.SetDefault=Définir comme visionneuse d'images par défaut (ouvre les paramètres Windows)
es.SetDefault=Establecer como visor de imágenes predeterminado (abre la configuración de Windows)
ja.SetDefault=既定の画像ビューアーに設定（Windows の設定を開きます）
ptbr.SetDefault=Definir como visualizador de imagens padrão (abre as configurações do Windows)
ru.SetDefault=Использовать для просмотра изображений по умолчанию (откроются параметры Windows)

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked
; Only if the image files belong to another copy of SwiftPic, for example an unzipped one
Name: "takeover"; Description: "{cm:TakeOver,{code:OtherCopyFolder}}"; Flags: unchecked; Check: IsOtherCopyRegistered

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\SwiftPic.exe"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\SwiftPic.exe"; Tasks: desktopicon

[Run]
; "Open with" and the list of default programs, the user selects the default program in the Windows settings
Filename: "{app}\SwiftPic.exe"; Parameters: "/register"; Check: MayRegister
Filename: "ms-settings:defaultapps?registeredAppUser={#AppName}"; Description: "{cm:SetDefault}"; Flags: shellexec postinstall skipifsilent unchecked; Check: MayRegister
Filename: "{app}\SwiftPic.exe"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

[Code]
const
  BaseKey = 'Software\{#AppName}';
  ProgIdKey = 'Software\Classes\{#ProgId}';

// Folder of another copy of SwiftPic that opens the image files, empty if there is none
function OtherCopyFolder(Param: String): String;
var
  Command: String;
begin
  Result := '';
  if RegQueryStringValue(HKCU, ProgIdKey + '\shell\open\command', '', Command) and (Copy(Command, 1, 1) = '"') then
  begin
    Delete(Command, 1, 1);
    Command := Copy(Command, 1, Pos('"', Command) - 1);
    if FileExists(Command) and (CompareText(ExtractFileDir(Command), RemoveBackslash(WizardDirValue)) <> 0) then
      Result := ExtractFileDir(Command);
  end;
end;

function IsOtherCopyRegistered: Boolean;
begin
  Result := OtherCopyFolder('') <> '';
end;

function MayRegister: Boolean;
begin
  Result := not IsOtherCopyRegistered or WizardIsTaskSelected('takeover');
end;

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
