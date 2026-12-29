; Builds the installer of SwiftPic with Inno Setup 7:
;   ISCC.exe /DAppVersion=1.0.8 /DSourceDir=<folder with the program files> /O<output folder> SwiftPic.iss
;
; Started normally it installs for the current user, started as administrator for all users.
; /CURRENTUSER and /ALLUSERS select it explicitly, for example for a deployment.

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
PrivilegesRequiredOverridesAllowed=commandline
; The registration of the image files and the settings of the current user are changed on purpose
UsedUserAreasWarning=no
DefaultDirName={autopf}\{#AppName}
DisableProgramGroupPage=yes
DisableReadyPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
; Asks to close SwiftPic, so that unsaved changes are not lost
AppMutex={#AppName}Instance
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
en.ForAllUsers=Installation for all users
zh.ForAllUsers=为所有用户安装
zhtw.ForAllUsers=為所有使用者安裝
de.ForAllUsers=Installation für alle Benutzer
fr.ForAllUsers=Installation pour tous les utilisateurs
es.ForAllUsers=Instalación para todos los usuarios
ja.ForAllUsers=すべてのユーザー用にインストール
ptbr.ForAllUsers=Instalação para todos os usuários
ru.ForAllUsers=Установка для всех пользователей
en.ForCurrentUser=Installation only for you
zh.ForCurrentUser=只为你安装
zhtw.ForCurrentUser=只為你安裝
de.ForCurrentUser=Installation nur für Sie
fr.ForCurrentUser=Installation uniquement pour vous
es.ForCurrentUser=Instalación solo para usted
ja.ForCurrentUser=現在のユーザー用にインストール
ptbr.ForCurrentUser=Instalação somente para você
ru.ForCurrentUser=Установка только для вас
en.UserCopyExists=SwiftPic is already installed only for you. To update it, choose No and start Setup normally, not as administrator.%n%nDo you want to install a second copy for all users?
zh.UserCopyExists=SwiftPic 已经安装过，只为你一个人安装。要更新它，请选择“否”，然后正常启动安装程序，不要以管理员身份运行。%n%n是否要为所有用户另外安装一份？
zhtw.UserCopyExists=SwiftPic 已經安裝過，只為你一個人安裝。要更新它，請選擇「否」，然後正常啟動安裝程式，不要以系統管理員身分執行。%n%n是否要為所有使用者另外安裝一份？
de.UserCopyExists=SwiftPic ist bereits nur für Sie installiert. Um diese Kopie zu aktualisieren, wählen Sie Nein und starten Sie das Setup normal, nicht als Administrator.%n%nMöchten Sie eine zweite Kopie für alle Benutzer installieren?
fr.UserCopyExists=SwiftPic est déjà installé uniquement pour vous. Pour le mettre à jour, choisissez Non et lancez l'installation normalement, pas en tant qu'administrateur.%n%nVoulez-vous installer une deuxième copie pour tous les utilisateurs ?
es.UserCopyExists=SwiftPic ya está instalado solo para usted. Para actualizarlo, elija No e inicie la instalación normalmente, no como administrador.%n%n¿Quiere instalar una segunda copia para todos los usuarios?
ja.UserCopyExists=SwiftPic は現在のユーザー用にインストール済みです。更新するには「いいえ」を選び、管理者としてではなく通常どおりセットアップを起動してください。%n%nすべてのユーザー用にもう一つインストールしますか？
ptbr.UserCopyExists=O SwiftPic já está instalado somente para você. Para atualizá-lo, escolha Não e inicie a instalação normalmente, não como administrador.%n%nDeseja instalar uma segunda cópia para todos os usuários?
ru.UserCopyExists=SwiftPic уже установлен только для вас. Чтобы обновить его, выберите «Нет» и запустите установку обычным способом, не от имени администратора.%n%nУстановить вторую копию для всех пользователей?
en.AllUsersCopyExists=SwiftPic is already installed for all users. To update it, choose No and start Setup with "Run as administrator".%n%nDo you want to install a second copy only for you?
zh.AllUsersCopyExists=SwiftPic 已经为所有用户安装过。要更新它，请选择“否”，然后右键点击安装程序，选择“以管理员身份运行”。%n%n是否要只为你另外安装一份？
zhtw.AllUsersCopyExists=SwiftPic 已經為所有使用者安裝過。要更新它，請選擇「否」，然後在安裝程式上按右鍵，選擇「以系統管理員身分執行」。%n%n是否要只為你另外安裝一份？
de.AllUsersCopyExists=SwiftPic ist bereits für alle Benutzer installiert. Um diese Kopie zu aktualisieren, wählen Sie Nein und starten Sie das Setup mit „Als Administrator ausführen“.%n%nMöchten Sie eine zweite Kopie nur für sich installieren?
fr.AllUsersCopyExists=SwiftPic est déjà installé pour tous les utilisateurs. Pour le mettre à jour, choisissez Non et lancez l'installation avec « Exécuter en tant qu'administrateur ».%n%nVoulez-vous installer une deuxième copie uniquement pour vous ?
es.AllUsersCopyExists=SwiftPic ya está instalado para todos los usuarios. Para actualizarlo, elija No e inicie la instalación con «Ejecutar como administrador».%n%n¿Quiere instalar una segunda copia solo para usted?
ja.AllUsersCopyExists=SwiftPic はすべてのユーザー用にインストール済みです。更新するには「いいえ」を選び、「管理者として実行」でセットアップを起動してください。%n%n現在のユーザー用にもう一つインストールしますか？
ptbr.AllUsersCopyExists=O SwiftPic já está instalado para todos os usuários. Para atualizá-lo, escolha Não e inicie a instalação com "Executar como administrador".%n%nDeseja instalar uma segunda cópia somente para você?
ru.AllUsersCopyExists=SwiftPic уже установлен для всех пользователей. Чтобы обновить его, выберите «Нет» и запустите установку от имени администратора.%n%nУстановить вторую копию только для вас?

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked
; Only if the image files belong to another copy of SwiftPic, for example an unzipped one
Name: "takeover"; Description: "{cm:TakeOver,{code:OtherCopyFolder}}"; Flags: unchecked; Check: IsOtherCopyRegistered

[InstallDelete]
; Up to version 1.1.1 the licenses were separate files, now they are in the program
Type: files; Name: "{app}\LICENSE.txt"; Check: IsUpgrade
Type: files; Name: "{app}\COPYING.txt"; Check: IsUpgrade
Type: files; Name: "{app}\THIRD-PARTY-LICENSES.txt"; Check: IsUpgrade
Type: files; Name: "{app}\README.txt"; Check: IsUpgrade

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\SwiftPic.exe"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\SwiftPic.exe"; Tasks: desktopicon

[Run]
; "Open with" and the list of default programs, the user selects the default program in the Windows settings
Filename: "{app}\SwiftPic.exe"; Parameters: "/register"; Check: not IsAdminInstallMode and MayRegister
Filename: "{app}\SwiftPic.exe"; Parameters: "/registerall"; Check: IsAdminInstallMode
Filename: "ms-settings:defaultapps?registeredAppUser={#AppName}"; Description: "{cm:SetDefault}"; Flags: shellexec postinstall skipifsilent unchecked; Check: not IsAdminInstallMode and MayRegister
Filename: "ms-settings:defaultapps?registeredAppMachine={#AppName}"; Description: "{cm:SetDefault}"; Flags: shellexec postinstall skipifsilent unchecked; Check: IsAdminInstallMode and MayRegister
Filename: "{app}\SwiftPic.exe"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent; Check: not IsAdminInstallMode
; Update started by the program itself: opens the image again, without the administrator rights of Setup
Filename: "{app}\SwiftPic.exe"; Parameters: "{code:ImageFileParam}"; Flags: nowait runasoriginaluser; Check: HasParam('/RESTARTAPP')
; The Explorer starts it without the administrator rights of Setup
Filename: "{win}\explorer.exe"; Parameters: """{app}\SwiftPic.exe"""; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent; Check: IsAdminInstallMode

[Code]
const
  BaseKey = 'Software\{#AppName}';
  ProgIdKey = 'Software\Classes\{#ProgId}';
  UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{{#AppGuid}}_is1';

var
  UpgradeFolder: String;

procedure ExitProcess(ExitCode: Cardinal);
  external 'ExitProcess@kernel32.dll stdcall';

function HasParam(Name: String): Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), Name) = 0 then
      Result := True;
end;

function ImageFileParam(Param: String): String;
begin
  Result := ExpandConstant('{param:OPENFILE}');
  if Result <> '' then
    Result := '"' + Result + '"';
end;

// Started as administrator, but not yet for all users: starts Setup again in this mode
function RestartForAllUsers: Boolean;
var
  I, ResultCode: Integer;
  Params: String;
begin
  Result := IsAdmin and not IsAdminInstallMode and not HasParam('/CURRENTUSER');
  if not Result then
    Exit;
  Params := '/ALLUSERS';
  for I := 1 to ParamCount do
    // /SL5 is added by Setup itself
    if Pos('/SL5=', Uppercase(ParamStr(I))) <> 1 then
      Params := Params + ' ' + AddQuotes(ParamStr(I));
  // Exec cannot start Setup itself before the installation has begun, so the command processor does it
  Result := Exec(ExpandConstant('{cmd}'), '/c ""' + ExpandConstant('{srcexe}') + '" ' + Params + '"', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  if not Result then
    Exit;
  // Pass on the result, leaving with False always reports a failure
  DelTree(ExpandConstant('{tmp}'), True, True, True);
  ExitProcess(ResultCode);
end;

function InitializeSetup: Boolean;
begin
  Result := False;
  if RestartForAllUsers then
    Exit;
  Result := True;
  if IsAdminInstallMode then
  begin
    // A silent installation for all users was started on purpose
    if RegKeyExists(HKCU, UninstallKey) and not RegKeyExists(HKLM, UninstallKey) and not WizardSilent then
      Result := MsgBox(CustomMessage('UserCopyExists'), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES;
  end
  else if RegKeyExists(HKLM, UninstallKey) and not RegKeyExists(HKCU, UninstallKey) then
    Result := not WizardSilent and
      (MsgBox(CustomMessage('AllUsersCopyExists'), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES);
end;

procedure InitializeWizard;
begin
  // Shown at the bottom of each page
  if IsAdminInstallMode then
    WizardForm.BeveledLabel.Caption := ' ' + CustomMessage('ForAllUsers') + ' '
  else
    WizardForm.BeveledLabel.Caption := ' ' + CustomMessage('ForCurrentUser') + ' ';
  WizardForm.BeveledLabel.Enabled := True;
  WizardForm.BeveledLabel.Visible := True;
end;

function IsUpgrade: Boolean;
begin
  Result := FileExists(ExpandConstant('{app}\unins000.exe'));
end;

procedure RemoveRegistration(RootKey: Integer);
begin
  RegDeleteKeyIncludingSubkeys(RootKey, ProgIdKey);
  RegDeleteValue(RootKey, 'Software\RegisteredApplications', '{#AppName}');
  RegDeleteKeyIncludingSubkeys(RootKey, BaseKey + '\Capabilities');
end;

// File types that were assigned directly by the settings of SwiftPic get their previous program again
procedure RestoreFileTypes(RootKey: Integer);
var
  Extensions: TArrayOfString;
  I: Integer;
  Key, Value: String;
begin
  if not RegGetValueNames(RootKey, BaseKey + '\Capabilities\FileAssociations', Extensions) then
    Exit;
  for I := 0 to GetArrayLength(Extensions) - 1 do
  begin
    Key := 'Software\Classes\' + Extensions[I];
    if RegQueryStringValue(HKCU, Key, '', Value) and (Value = '{#ProgId}') then
    begin
      if RegQueryStringValue(HKCU, Key, 'SwiftPic.Previous', Value) then
        RegWriteStringValue(HKCU, Key, '', Value)
      else
        RegDeleteValue(HKCU, Key, '');
      RegDeleteValue(HKCU, Key, 'SwiftPic.Previous');
      RegDeleteKeyIfEmpty(HKCU, Key);
    end;
  end;
end;

// Removes the registration if it belongs to the program that is uninstalled and not to another copy
procedure RemoveOwnRegistration(RootKey: Integer);
var
  Command: String;
begin
  if RegQueryStringValue(RootKey, ProgIdKey + '\shell\open\command', '', Command) and
    (Pos(Lowercase(ExpandConstant('{app}\')), Lowercase(Command)) > 0) then
  begin
    RestoreFileTypes(RootKey);
    RemoveRegistration(RootKey);
  end;
end;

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

// With an installation for all users the registration of the other copy is removed, so that the common one is used
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssInstall) and IsAdminInstallMode and IsOtherCopyRegistered and WizardIsTaskSelected('takeover') then
    RemoveRegistration(HKCU);
end;

function MayRegister: Boolean;
begin
  Result := not IsOtherCopyRegistered or WizardIsTaskSelected('takeover');
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep <> usPostUninstall then
    Exit;
  RemoveOwnRegistration(HKCU);
  if IsAdminInstallMode then
  begin
    RemoveOwnRegistration(HKLM);
    RegDeleteKeyIfEmpty(HKLM, BaseKey);
  end;
  if RegKeyExists(HKCU, BaseKey + '\Settings') and
    (SuppressibleMsgBox(CustomMessage('RemoveSettings'), mbConfirmation, MB_YESNO or MB_DEFBUTTON2, IDNO) = IDYES) then
    RegDeleteKeyIncludingSubkeys(HKCU, BaseKey + '\Settings');
  RegDeleteKeyIfEmpty(HKCU, BaseKey);
end;
