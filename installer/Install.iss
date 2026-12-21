; ---------------------------------------------------------------------------
;  ChromeBook Windows Drivers -- Inno Setup script
;
;  Build:
;     ISCC.exe installer\Install.iss
;     ISCC.exe /DMyAppVersion=27.01.01 installer\Install.iss
;
;  The version comes from the command line so that CI can drive it
;  (see .github/workflows/release.yml).
; ---------------------------------------------------------------------------

#ifndef MyAppVersion
  #define MyAppVersion "27.01.01"
#endif

#define MyAppName        "ChromeBook Windows Drivers"
#define MyAppShortName   "ChromeBook-Windows-Driver"
#define MyAppPublisher   "CoolStar"
#define MyAppURL         "https://github.com/PIKACHUIM/CSAudioIntcs"

[Setup]
AppId={{DAC7DC88-B76D-49E0-8BED-FB4CE5424E7C}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}/releases
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
AllowNoIcons=yes
LicenseFile=License.rtf
SetupIconFile=dpinsts.ico
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=commandline
OutputDir=..\dist
OutputBaseFilename={#MyAppShortName}-{#MyAppVersion}-x64
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
WizardSizePercent=150
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
ShowLanguageDialog=auto

[Languages]
; The language files under Languages\ are copied from Inno Setup 7.1.1 so the
; build does not depend on the translations bundled with the compiler.
Name: "chinese";           MessagesFile: "Languages\ChineseSimplified.isl"
Name: "chinesetraditional"; MessagesFile: "Languages\ChineseTraditional.isl"
Name: "english";           MessagesFile: "compiler:Default.isl"
Name: "korean";            MessagesFile: "Languages\Korean.isl"
Name: "french";            MessagesFile: "Languages\French.isl"
Name: "japanese";          MessagesFile: "Languages\Japanese.isl"
Name: "german";            MessagesFile: "Languages\German.isl"
Name: "spanish";           MessagesFile: "Languages\Spanish.isl"
Name: "portuguese";        MessagesFile: "Languages\Portuguese.isl"
Name: "italian";           MessagesFile: "Languages\Italian.isl"
Name: "russian";           MessagesFile: "Languages\Russian.isl"
Name: "arabic";            MessagesFile: "Languages\Arabic.isl"

[Types]
Name: "full";   Description: "{cm:TypeFull}"
Name: "custom"; Description: "{cm:TypeCustom}"; Flags: iscustom

[Components]
; Both packages in each group bind the same hardware ID, so each group is exclusive.
Name: "codec";        Description: "{cm:CodecGroup}"
Name: "codec\new";    Description: "{cm:CodecNew}";   Types: full; Flags: exclusive
Name: "codec\old";    Description: "{cm:CodecOld}";                 Flags: exclusive
Name: "amp";          Description: "{cm:AmpGroup}"
Name: "amp\official"; Description: "{cm:AmpOfficial}"; Types: full; Flags: exclusive
Name: "amp\swap";     Description: "{cm:AmpSwap}";                  Flags: exclusive

[CustomMessages]
english.TypeFull=Default installation (new codec + official amplifier)
english.TypeCustom=Custom installation
english.CodecGroup=Audio codec driver (choose one)
english.CodecNew=New: CoolStar nau8825 (1.0.1.0, 2023) - default, recommended
english.CodecOld=Old: Nuvoton Nau88L25Rvp reference driver (17.51.14.673, 2015)
english.AmpGroup=max98390 speaker amplifier (choose one)
english.AmpOfficial=Default official driver (max98390 1.0.2.0)
english.AmpSwap=max98390 four-speaker channel swap (test build 1.0.1.1)
english.SelectCodecRequired=Select one audio codec driver.
english.SelectAmpRequired=Select one max98390 speaker amplifier driver.
english.IconDriverFolder=Driver folder
english.IconDriverList=Driver list (DRIVERS.md)
english.StatusTrustingRoots=Installing signing roots...
english.StatusInstallingDrivers=Installing drivers, please wait...

chinese.TypeFull=默认安装（新版 codec + 官方功放）
chinese.TypeCustom=自定义安装
chinese.CodecGroup=音频 Codec 驱动（二选一）
chinese.CodecNew=新版：CoolStar nau8825（1.0.1.0，2023）—— 默认推荐
chinese.CodecOld=旧版：Nuvoton Nau88L25Rvp 参考驱动（17.51.14.673，2015）
chinese.AmpGroup=max98390 功放驱动（二选一）
chinese.AmpOfficial=默认官方驱动
chinese.AmpSwap=max98390四扬声器反转通道（测试版 1.0.1.1）
chinese.SelectCodecRequired=请选择一个音频 Codec 驱动。
chinese.SelectAmpRequired=请选择一个 max98390 功放驱动。
chinese.IconDriverFolder=驱动文件夹
chinese.IconDriverList=驱动清单 (DRIVERS.md)
chinese.StatusTrustingRoots=正在导入签名根...
chinese.StatusInstallingDrivers=正在安装驱动，请稍候...

chinesetraditional.TypeFull=預設安裝（新版 codec + 官方放大器）
chinesetraditional.TypeCustom=自訂安裝
chinesetraditional.CodecGroup=音訊 Codec 驅動程式（二選一）
chinesetraditional.CodecNew=新版：CoolStar nau8825（1.0.1.0，2023）—— 預設推薦
chinesetraditional.CodecOld=舊版：Nuvoton Nau88L25Rvp 參考驅動程式（17.51.14.673，2015）
chinesetraditional.AmpGroup=max98390 放大器驅動程式（二選一）
chinesetraditional.AmpOfficial=預設官方驅動程式
chinesetraditional.AmpSwap=max98390 四喇叭反轉通道（測試版 1.0.1.1）
chinesetraditional.SelectCodecRequired=請選擇一個音訊 Codec 驅動程式。
chinesetraditional.SelectAmpRequired=請選擇一個 max98390 放大器驅動程式。
chinesetraditional.IconDriverFolder=驅動程式資料夾
chinesetraditional.IconDriverList=驅動程式清單 (DRIVERS.md)
chinesetraditional.StatusTrustingRoots=正在匯入簽章根...
chinesetraditional.StatusInstallingDrivers=正在安裝驅動程式，請稍候...

korean.TypeFull=기본 설치 (새 codec + 공식 앰프)
korean.TypeCustom=사용자 지정 설치
korean.CodecGroup=오디오 Codec 드라이버 (하나 선택)
korean.CodecNew=새 버전: CoolStar nau8825 (1.0.1.0, 2023) - 기본, 권장
korean.CodecOld=이전 버전: Nuvoton Nau88L25Rvp 참조 드라이버 (17.51.14.673, 2015)
korean.AmpGroup=max98390 스피커 앰프 (하나 선택)
korean.AmpOfficial=기본 공식 드라이버 (max98390 1.0.2.0)
korean.AmpSwap=max98390 4스피커 채널 반전 (테스트 빌드 1.0.1.1)
korean.SelectCodecRequired=오디오 Codec 드라이버를 하나 선택하세요.
korean.SelectAmpRequired=max98390 스피커 앰프 드라이버를 하나 선택하세요.
korean.IconDriverFolder=드라이버 폴더
korean.IconDriverList=드라이버 목록 (DRIVERS.md)
korean.StatusTrustingRoots=서명 루트를 설치하는 중...
korean.StatusInstallingDrivers=드라이버를 설치하는 중입니다. 잠시만 기다려 주세요...

french.TypeFull=Installation par défaut (nouveau codec + amplificateur officiel)
french.TypeCustom=Installation personnalisée
french.CodecGroup=Pilote de codec audio (choisir un seul)
french.CodecNew=Nouveau : CoolStar nau8825 (1.0.1.0, 2023) - par défaut, recommandé
french.CodecOld=Ancien : pilote de référence Nuvoton Nau88L25Rvp (17.51.14.673, 2015)
french.AmpGroup=Amplificateur de haut-parleurs max98390 (choisir un seul)
french.AmpOfficial=Pilote officiel par défaut (max98390 1.0.2.0)
french.AmpSwap=max98390 inversion des canaux quatre haut-parleurs (version de test 1.0.1.1)
french.SelectCodecRequired=Sélectionnez un pilote de codec audio.
french.SelectAmpRequired=Sélectionnez un pilote d'amplificateur max98390.
french.IconDriverFolder=Dossier des pilotes
french.IconDriverList=Liste des pilotes (DRIVERS.md)
french.StatusTrustingRoots=Installation des racines de signature...
french.StatusInstallingDrivers=Installation des pilotes, veuillez patienter...

japanese.TypeFull=標準インストール（新しい codec + 公式アンプ）
japanese.TypeCustom=カスタムインストール
japanese.CodecGroup=オーディオ Codec ドライバー（1 つ選択）
japanese.CodecNew=新: CoolStar nau8825（1.0.1.0、2023）— 既定・推奨
japanese.CodecOld=旧: Nuvoton Nau88L25Rvp リファレンスドライバー（17.51.14.673、2015）
japanese.AmpGroup=max98390 スピーカーアンプ（1 つ選択）
japanese.AmpOfficial=既定の公式ドライバー（max98390 1.0.2.0）
japanese.AmpSwap=max98390 4 スピーカーチャンネル反転（テストビルド 1.0.1.1）
japanese.SelectCodecRequired=オーディオ Codec ドライバーを 1 つ選択してください。
japanese.SelectAmpRequired=max98390 スピーカーアンプドライバーを 1 つ選択してください。
japanese.IconDriverFolder=ドライバーフォルダー
japanese.IconDriverList=ドライバー一覧 (DRIVERS.md)
japanese.StatusTrustingRoots=署名ルートをインストールしています...
japanese.StatusInstallingDrivers=ドライバーをインストールしています。しばらくお待ちください...

german.TypeFull=Standardinstallation (neuer Codec + offizieller Verstärker)
german.TypeCustom=Benutzerdefinierte Installation
german.CodecGroup=Audio-Codec-Treiber (einen auswählen)
german.CodecNew=Neu: CoolStar nau8825 (1.0.1.0, 2023) - Standard, empfohlen
german.CodecOld=Alt: Nuvoton Nau88L25Rvp Referenztreiber (17.51.14.673, 2015)
german.AmpGroup=max98390 Lautsprecherverstärker (einen auswählen)
german.AmpOfficial=Standard-Treiber (offiziell, max98390 1.0.2.0)
german.AmpSwap=max98390 Kanaltausch für vier Lautsprecher (Testbuild 1.0.1.1)
german.SelectCodecRequired=Wählen Sie einen Audio-Codec-Treiber aus.
german.SelectAmpRequired=Wählen Sie einen max98390 Lautsprecherverstärker-Treiber aus.
german.IconDriverFolder=Treiberordner
german.IconDriverList=Treiberliste (DRIVERS.md)
german.StatusTrustingRoots=Signaturstammzertifikate werden installiert...
german.StatusInstallingDrivers=Treiber werden installiert, bitte warten...

spanish.TypeFull=Instalación predeterminada (codec nuevo + amplificador oficial)
spanish.TypeCustom=Instalación personalizada
spanish.CodecGroup=Controlador de códec de audio (elija uno)
spanish.CodecNew=Nuevo: CoolStar nau8825 (1.0.1.0, 2023) - predeterminado, recomendado
spanish.CodecOld=Antiguo: controlador de referencia Nuvoton Nau88L25Rvp (17.51.14.673, 2015)
spanish.AmpGroup=Amplificador de altavoces max98390 (elija uno)
spanish.AmpOfficial=Controlador oficial predeterminado (max98390 1.0.2.0)
spanish.AmpSwap=max98390 inversión de canales de cuatro altavoces (compilación de prueba 1.0.1.1)
spanish.SelectCodecRequired=Seleccione un controlador de códec de audio.
spanish.SelectAmpRequired=Seleccione un controlador de amplificador max98390.
spanish.IconDriverFolder=Carpeta de controladores
spanish.IconDriverList=Lista de controladores (DRIVERS.md)
spanish.StatusTrustingRoots=Instalando raíces de firma...
spanish.StatusInstallingDrivers=Instalando controladores, espere por favor...

portuguese.TypeFull=Instalação padrão (codec novo + amplificador oficial)
portuguese.TypeCustom=Instalação personalizada
portuguese.CodecGroup=Driver de codec de áudio (escolha um)
portuguese.CodecNew=Novo: CoolStar nau8825 (1.0.1.0, 2023) - padrão, recomendado
portuguese.CodecOld=Antigo: driver de referência Nuvoton Nau88L25Rvp (17.51.14.673, 2015)
portuguese.AmpGroup=Amplificador de alto-falantes max98390 (escolha um)
portuguese.AmpOfficial=Driver oficial padrão (max98390 1.0.2.0)
portuguese.AmpSwap=max98390 inversão de canais de quatro alto-falantes (build de teste 1.0.1.1)
portuguese.SelectCodecRequired=Selecione um driver de codec de áudio.
portuguese.SelectAmpRequired=Selecione um driver de amplificador max98390.
portuguese.IconDriverFolder=Pasta de drivers
portuguese.IconDriverList=Lista de drivers (DRIVERS.md)
portuguese.StatusTrustingRoots=Instalando raízes de assinatura...
portuguese.StatusInstallingDrivers=Instalando drivers, aguarde...

italian.TypeFull=Installazione predefinita (nuovo codec + amplificatore ufficiale)
italian.TypeCustom=Installazione personalizzata
italian.CodecGroup=Driver codec audio (scegline uno)
italian.CodecNew=Nuovo: CoolStar nau8825 (1.0.1.0, 2023) - predefinito, consigliato
italian.CodecOld=Vecchio: driver di riferimento Nuvoton Nau88L25Rvp (17.51.14.673, 2015)
italian.AmpGroup=Amplificatore per altoparlanti max98390 (scegline uno)
italian.AmpOfficial=Driver ufficiale predefinito (max98390 1.0.2.0)
italian.AmpSwap=max98390 inversione dei canali per quattro altoparlanti (build di test 1.0.1.1)
italian.SelectCodecRequired=Seleziona un driver codec audio.
italian.SelectAmpRequired=Seleziona un driver amplificatore max98390.
italian.IconDriverFolder=Cartella driver
italian.IconDriverList=Elenco driver (DRIVERS.md)
italian.StatusTrustingRoots=Installazione delle radici di firma...
italian.StatusInstallingDrivers=Installazione dei driver, attendere...

russian.TypeFull=Стандартная установка (новый codec + официальный усилитель)
russian.TypeCustom=Выборочная установка
russian.CodecGroup=Аудиодрайвер codec (выберите один)
russian.CodecNew=Новый: CoolStar nau8825 (1.0.1.0, 2023) — по умолчанию, рекомендуется
russian.CodecOld=Старый: эталонный драйвер Nuvoton Nau88L25Rvp (17.51.14.673, 2015)
russian.AmpGroup=Усилитель динамиков max98390 (выберите один)
russian.AmpOfficial=Официальный драйвер по умолчанию (max98390 1.0.2.0)
russian.AmpSwap=max98390 смена каналов для четырёх динамиков (тестовая сборка 1.0.1.1)
russian.SelectCodecRequired=Выберите аудиодрайвер codec.
russian.SelectAmpRequired=Выберите драйвер усилителя max98390.
russian.IconDriverFolder=Папка драйверов
russian.IconDriverList=Список драйверов (DRIVERS.md)
russian.StatusTrustingRoots=Установка корневых сертификатов подписи...
russian.StatusInstallingDrivers=Установка драйверов, подождите...

arabic.TypeFull=التثبيت الافتراضي (codec جديد + مضخم رسمي)
arabic.TypeCustom=تثبيت مخصص
arabic.CodecGroup=برنامج تشغيل codec الصوت (اختر واحدًا)
arabic.CodecNew=جديد: CoolStar nau8825 (1.0.1.0، 2023) - افتراضي وموصى به
arabic.CodecOld=قديم: برنامج تشغيل مرجعي Nuvoton Nau88L25Rvp (17.51.14.673، 2015)
arabic.AmpGroup=مضخم مكبرات الصوت max98390 (اختر واحدًا)
arabic.AmpOfficial=برنامج التشغيل الرسمي الافتراضي (max98390 1.0.2.0)
arabic.AmpSwap=max98390 تبديل قنوات مكبرات الصوت الأربعة (إصدار اختباري 1.0.1.1)
arabic.SelectCodecRequired=اختر برنامج تشغيل codec صوتيًا واحدًا.
arabic.SelectAmpRequired=اختر برنامج تشغيل مضخم max98390 واحدًا.
arabic.IconDriverFolder=مجلد برامج التشغيل
arabic.IconDriverList=قائمة برامج التشغيل (DRIVERS.md)
arabic.StatusTrustingRoots=جارٍ تثبيت جذور التوقيع...
arabic.StatusInstallingDrivers=جارٍ تثبيت برامج التشغيل، يرجى الانتظار...

[Files]
; driver payload -- the only thing that actually matters
Source: "..\drivers\*";       DestDir: "{app}\drivers";      Flags: ignoreversion recursesubdirs createallsubdirs
; install order manifest (both install and uninstall scripts read it)
Source: "..\installer\payload.list"; DestDir: "{app}\installer"; Flags: ignoreversion
; DPInst (Microsoft Driver Package Installer)
Source: "..\tools\dpinst\*";  DestDir: "{app}\tools\dpinst"; Flags: ignoreversion
; CA installer -- puts the root the catalogs chain to into Root and
; TrustedPublisher. Without it pnputil rejects every package with 0xE0000242.
Source: "..\certs\pikachu-certificate-install.exe"; DestDir: "{app}\certs"; Flags: ignoreversion
; install / uninstall helpers
Source: "..\scripts\*.bat";   DestDir: "{app}\scripts";      Flags: ignoreversion
; csaudiointcsof reads this flag from System32\Drivers at load time. Without
; it the speaker pipeline stays 2-channel and only the first two MAX98390 amps
; play on boards like Redrix. install-drivers.bat copies it too; placing it
; here guarantees it exists even if that copy step is skipped.
Source: "..\drivers\audio\csaudiointcsof\sof_enable4ch.txt"; DestDir: "{sys}\Drivers"; Flags: ignoreversion 64bit
; documentation (all languages) + patch analysis + licence
Source: "..\README*.md";      DestDir: "{app}";              Flags: ignoreversion
Source: "..\docs\*.md";       DestDir: "{app}\docs";         Flags: ignoreversion
Source: "..\LICENSE";         DestDir: "{app}";              Flags: ignoreversion

[Icons]
Name: "{group}\{cm:UninstallProgram,{#MyAppName}}"; Filename: "{uninstallexe}"
Name: "{group}\{cm:IconDriverFolder}";              Filename: "{app}\drivers"
Name: "{group}\{cm:IconDriverList}";                Filename: "{app}\docs\DRIVERS.md"

[Run]
; 1) trust the signing root, 2) install the payload -- order matters
Filename: "{app}\certs\pikachu-certificate-install.exe"; Parameters: "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART"; StatusMsg: "{cm:StatusTrustingRoots}"; Flags: waituntilterminated runhidden
Filename: "{app}\scripts\install-drivers.bat"; Parameters: "{code:GetCodecArg} {code:GetAmpArg}"; StatusMsg: "{cm:StatusInstallingDrivers}"; Flags: waituntilterminated runhidden

[UninstallRun]
Filename: "{app}\scripts\uninstall-drivers.bat"; Flags: waituntilterminated runhidden; RunOnceId: "RemoveDrivers"

[Code]
function GetCodecArg(Param: String): String;
begin
  if WizardIsComponentSelected('codec\old') then
    Result := 'nau88l25rvp'
  else
    Result := 'nau8825';
end;

function GetAmpArg(Param: String): String;
begin
  if WizardIsComponentSelected('amp\swap') then
    Result := 'max98390-swap'
  else
    Result := 'max98390';
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if CurPageID = wpSelectComponents then
  begin
    if not (WizardIsComponentSelected('codec\new') or WizardIsComponentSelected('codec\old')) then
    begin
      MsgBox(CustomMessage('SelectCodecRequired'), mbError, MB_OK);
      Result := False;
    end
    else if not (WizardIsComponentSelected('amp\official') or WizardIsComponentSelected('amp\swap')) then
    begin
      MsgBox(CustomMessage('SelectAmpRequired'), mbError, MB_OK);
      Result := False;
    end;
  end;
end;
