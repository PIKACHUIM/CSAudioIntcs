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

#ifndef MyOutputSuffix
  #define MyOutputSuffix ""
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
OutputBaseFilename={#MyAppShortName}-{#MyAppVersion}-x64{#MyOutputSuffix}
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

[CustomMessages]
english.TypeFull=Default installation (all driver groups: SOF sound card, MAX98390, other drivers; CoolStar 1.0.6 / 1.0.5-1, normal channels)
english.TypeCustom=Custom installation (uncheck any driver to skip it; choose version / reversed channels / third-party drivers / clean install)
english.SofDesc=SOF sound card (csaudiointcsof)
english.Max98390Desc=MAX98390 amplifier (max98390)
english.AudioDesc=Audio controllers
english.BusDesc=Bus drivers
english.CodecDesc=Audio codecs
english.AmpOtherDesc=Speaker amplifiers
english.InputDesc=Input devices
english.CameraDesc=Cameras
english.SystemDesc=System (DPTF / dptf_acpi)
english.VerGroup=CoolStar driver version (applies to the checked drivers above; choose one)
english.VerNew=New: CoolStar 1.0.6 (2026-03-05)
english.VerLegacy=Legacy: CoolStar 1.0.5 (2024-05-05)
english.RevGroup=Reverse L/R channels (MAX98390 only)
english.RevNormal=Normal channels (default)
english.RevReverse=Reverse L/R channels
english.OssGroup=Third-party open-source audio drivers (extra optional; exclusive with the CoolStar audio drivers above; replaces conflicting audio drivers)
english.OssNone=None - default (use CoolStar audio drivers)
english.OssCbsof=Chromebook SOF Audio (Gemini Lake)
english.OssJinlon=Jinlon Windows Audio (Comet Lake)
english.OssIntel=Intel SOF Windows (Alder Lake-N, experimental)
english.OssReplaceInfo=A third-party scheme is selected: conflicting CoolStar audio drivers checked on the previous page will be replaced. Continue?
english.CleanDesc=Clean install (reboot required after installation)
english.SchemeGroup=Driver scheme (choose one)
english.OssNote=Choosing a third-party scheme replaces conflicting CoolStar audio drivers checked on the previous page.
english.OptPageCaption=Driver version
english.OptPageDesc=Choose the driver scheme, L/R channel reversal and clean install; the next page lists the drivers available for that scheme with their versions.
english.CompPageCaption=Select components
english.CompPageDesc=Check the drivers to install; the version in parentheses matches the selected scheme.
english.SelectVerRequired=Select one CoolStar driver version.
english.SelectRevRequired=Select normal or reversed channels.
english.IconDriverFolder=Driver folder
english.IconDriverList=Driver list (DRIVERS.md)
english.StatusTrustingRoots=Installing signing roots...
english.StatusInstallingDrivers=Installing drivers, please wait...

chinese.TypeFull=默认安装（全部驱动组件：SOF 声卡、MAX98390、其他各类驱动；CoolStar 1.0.6 / 1.0.5-1，正常声道）
chinese.TypeCustom=自定义安装（可取消勾选任意驱动组件；选择驱动版本 / 反转声道 / 第三方驱动 / 清洁安装）
chinese.SofDesc=SOF 声卡（csaudiointcsof）
chinese.Max98390Desc=MAX98390 功放（max98390）
chinese.AudioDesc=音频控制器
chinese.BusDesc=总线驱动
chinese.CodecDesc=音频 Codec
chinese.AmpOtherDesc=功放
chinese.InputDesc=输入设备
chinese.CameraDesc=摄像头
chinese.SystemDesc=系统（DPTF / dptf_acpi）
chinese.VerGroup=CoolStar 驱动版本（仅对上方勾选的驱动生效，单选）
chinese.VerNew=新版：CoolStar 1.0.6（2026-03-05）
chinese.VerLegacy=旧版：CoolStar 1.0.5（2024-05-05）
chinese.RevGroup=反转左右声道（仅 MAX98390）
chinese.RevNormal=正常声道（默认）
chinese.RevReverse=反转左右声道
chinese.OssGroup=第三方开源音频驱动（额外可选；与上方 CoolStar 音频驱动互斥，选中后替换冲突音频驱动）
chinese.OssNone=不使用 —— 默认（使用 CoolStar 音频驱动）
chinese.OssCbsof=Chromebook SOF Audio（Gemini Lake）
chinese.OssJinlon=Jinlon Windows Audio（Comet Lake）
chinese.OssIntel=Intel SOF Windows（Alder Lake-N，实验性）
chinese.OssReplaceInfo=已选择第三方开源方案，会替换上一页勾选的冲突 CoolStar 音频驱动。是否继续？
chinese.CleanDesc=清洁安装（安装完成后需要重启系统）
chinese.SchemeGroup=驱动方案（单选）
chinese.OssNote=选择第三方开源方案会替换上一页勾选的冲突 CoolStar 音频驱动。
chinese.OptPageCaption=驱动版本
chinese.OptPageDesc=选择驱动方案、左右反转与清洁安装；下一页按所选方案列出可安装的驱动及对应版本。
chinese.CompPageCaption=选择组件
chinese.CompPageDesc=勾选要安装的驱动，括号内为当前方案对应的版本。
chinese.SelectVerRequired=请选择一个 CoolStar 驱动版本。
chinese.SelectRevRequired=请选择正常或反转声道。
chinese.IconDriverFolder=驱动文件夹
chinese.IconDriverList=驱动清单 (DRIVERS.md)
chinese.StatusTrustingRoots=正在导入签名根...
chinese.StatusInstallingDrivers=正在安装驱动，请稍候...

chinesetraditional.TypeFull=預設安裝（全部驅動元件：SOF 音效卡、MAX98390、其他各類驅動；CoolStar 1.0.6 / 1.0.5-1，正常聲道）
chinesetraditional.TypeCustom=自訂安裝（可取消勾選任意驅動元件；選擇驅動版本 / 反轉聲道 / 第三方驅動 / 清潔安裝）
chinesetraditional.SofDesc=SOF 音效卡（csaudiointcsof）
chinesetraditional.Max98390Desc=MAX98390 放大器（max98390）
chinesetraditional.AudioDesc=音訊控制器
chinesetraditional.BusDesc=匯流排驅動
chinesetraditional.CodecDesc=音訊 Codec
chinesetraditional.AmpOtherDesc=放大器
chinesetraditional.InputDesc=輸入裝置
chinesetraditional.CameraDesc=相機
chinesetraditional.SystemDesc=系統（DPTF / dptf_acpi）
chinesetraditional.VerGroup=CoolStar 驅動版本（僅對上方勾選的驅動生效，單選）
chinesetraditional.VerNew=新版：CoolStar 1.0.6（2026-03-05）
chinesetraditional.VerLegacy=舊版：CoolStar 1.0.5（2024-05-05）
chinesetraditional.RevGroup=反轉左右聲道（僅 MAX98390）
chinesetraditional.RevNormal=正常聲道（預設）
chinesetraditional.RevReverse=反轉左右聲道
chinesetraditional.OssGroup=第三方開源音訊驅動（額外可選；與上方 CoolStar 音訊驅動互斥，選取後替換衝突音訊驅動）
chinesetraditional.OssNone=不使用 —— 預設（使用 CoolStar 音訊驅動）
chinesetraditional.OssCbsof=Chromebook SOF Audio（Gemini Lake）
chinesetraditional.OssJinlon=Jinlon Windows Audio（Comet Lake）
chinesetraditional.OssIntel=Intel SOF Windows（Alder Lake-N，實驗性）
chinesetraditional.OssReplaceInfo=已選擇第三方開源方案，會替換上一頁勾選的衝突 CoolStar 音訊驅動。是否繼續？
chinesetraditional.CleanDesc=清潔安裝（安裝完成後需要重新開機）
chinesetraditional.SchemeGroup=驅動方案（單選）
chinesetraditional.OssNote=選擇第三方開源方案會替換上一頁勾選的衝突 CoolStar 音訊驅動。
chinesetraditional.OptPageCaption=驅動版本
chinesetraditional.OptPageDesc=選擇驅動方案、左右反轉與清潔安裝；下一頁依所選方案列出可安裝的驅動及對應版本。
chinesetraditional.CompPageCaption=選擇元件
chinesetraditional.CompPageDesc=勾選要安裝的驅動，括號內為目前方案對應的版本。
chinesetraditional.SelectVerRequired=請選擇一個 CoolStar 驅動版本。
chinesetraditional.SelectRevRequired=請選擇正常或反轉聲道。
chinesetraditional.IconDriverFolder=驅動程式資料夾
chinesetraditional.IconDriverList=驅動程式清單 (DRIVERS.md)
chinesetraditional.StatusTrustingRoots=正在匯入簽章根...
chinesetraditional.StatusInstallingDrivers=正在安裝驅動程式，請稍候...

korean.TypeFull=기본 설치 (모든 드라이버 그룹: SOF 사운드 카드, MAX98390, 기타 드라이버; CoolStar 1.0.6 / 1.0.5-1, 정상 채널)
korean.TypeCustom=사용자 지정 설치 (드라이버 그룹을 선택 해제하여 건너뛰기; 버전 / 채널 반전 / 타사 드라이버 / 정리 설치 선택)
korean.SofDesc=SOF 사운드 카드 (csaudiointcsof)
korean.Max98390Desc=MAX98390 앰프 (max98390)
korean.AudioDesc=오디오 컨트롤러
korean.BusDesc=버스 드라이버
korean.CodecDesc=오디오 코덱
korean.AmpOtherDesc=스피커 앰프
korean.InputDesc=입력 장치
korean.CameraDesc=카메라
korean.SystemDesc=시스템 (DPTF / dptf_acpi)
korean.VerGroup=CoolStar 드라이버 버전 (위에서 선택한 드라이버에 적용, 하나 선택)
korean.VerNew=새 버전: CoolStar 1.0.6 (2026-03-05)
korean.VerLegacy=이전 버전: CoolStar 1.0.5 (2024-05-05)
korean.RevGroup=좌우 채널 반전 (MAX98390 전용)
korean.RevNormal=정상 채널 (기본)
korean.RevReverse=좌우 채널 반전
korean.OssGroup=타사 오픈 소스 오디오 드라이버 (추가 선택; 위 CoolStar 오디오 드라이버와 상호 배타, 선택 시 충돌 오디오 드라이버 대체)
korean.OssNone=사용 안 함 - 기본 (CoolStar 오디오 드라이버 사용)
korean.OssCbsof=Chromebook SOF Audio (Gemini Lake)
korean.OssJinlon=Jinlon Windows Audio (Comet Lake)
korean.OssIntel=Intel SOF Windows (Alder Lake-N, 실험적)
korean.OssReplaceInfo=타사 구성을 선택했습니다. 이전 페이지에서 선택한 충돌하는 CoolStar 오디오 드라이버가 대체됩니다. 계속하시겠습니까?
korean.CleanDesc=정리 설치 (설치 완료 후 재부팅 필요)
korean.SchemeGroup=드라이버 구성 (하나 선택)
korean.OssNote=타사 구성을 선택하면 이전 페이지에서 선택한 충돌하는 CoolStar 오디오 드라이버가 대체됩니다.
korean.OptPageCaption=드라이버 버전
korean.OptPageDesc=드라이버 구성과 정리 설치를 선택하세요. 다음 페이지에는 해당 구성에서 사용 가능한 드라이버와 버전이 표시됩니다.
korean.CompPageCaption=구성 요소 선택
korean.CompPageDesc=설치할 드라이버를 선택하세요. 괄호 안은 선택한 구성의 버전입니다.
korean.SelectVerRequired=CoolStar 드라이버 버전을 하나 선택하세요.
korean.SelectRevRequired=정상 또는 반전 채널을 선택하세요.
korean.IconDriverFolder=드라이버 폴더
korean.IconDriverList=드라이버 목록 (DRIVERS.md)
korean.StatusTrustingRoots=서명 루트를 설치하는 중...
korean.StatusInstallingDrivers=드라이버를 설치하는 중입니다. 잠시만 기다려 주세요...

french.TypeFull=Installation par défaut (tous les groupes : carte SOF, MAX98390, autres pilotes ; CoolStar 1.0.6 / 1.0.5-1, canaux normaux)
french.TypeCustom=Installation personnalisée (décochez un pilote pour l'ignorer ; choisissez version / canaux inversés / pilotes tiers / installation propre)
french.SofDesc=Carte son SOF (csaudiointcsof)
french.Max98390Desc=Amplificateur MAX98390 (max98390)
french.AudioDesc=Contrôleurs audio
french.BusDesc=Pilotes de bus
french.CodecDesc=Codecs audio
french.AmpOtherDesc=Amplificateurs
french.InputDesc=Périphériques d'entrée
french.CameraDesc=Caméras
french.SystemDesc=Système (DPTF / dptf_acpi)
french.VerGroup=Version du pilote CoolStar (s'applique aux pilotes cochés ci-dessus, choisir une seule)
french.VerNew=Nouveau : CoolStar 1.0.6 (2026-03-05)
french.VerLegacy=Ancien : CoolStar 1.0.5 (2024-05-05)
french.RevGroup=Inverser les canaux G/D (MAX98390 uniquement)
french.RevNormal=Canaux normaux (par défaut)
french.RevReverse=Inverser les canaux G/D
french.OssGroup=Pilotes audio open source tiers (optionnel ; exclusifs avec les pilotes audio CoolStar ci-dessus ; remplacent les pilotes audio en conflit)
french.OssNone=Aucun - par défaut (utiliser les pilotes audio CoolStar)
french.OssCbsof=Chromebook SOF Audio (Gemini Lake)
french.OssJinlon=Jinlon Windows Audio (Comet Lake)
french.OssIntel=Intel SOF Windows (Alder Lake-N, expérimental)
french.OssReplaceInfo=Un schéma tiers est sélectionné : les pilotes audio CoolStar en conflit cochés sur la page précédente seront remplacés. Continuer ?
french.CleanDesc=Installation propre (redémarrage requis après l’installation)
french.SchemeGroup=Schéma de pilotes (choisir un seul)
french.OssNote=Choisir un schéma tiers remplace les pilotes audio CoolStar en conflit cochés sur la page précédente.
french.OptPageCaption=Version du pilote
french.OptPageDesc=Choisissez le schéma de pilotes et l’installation propre ; la page suivante liste les pilotes disponibles pour ce schéma avec leurs versions.
french.CompPageCaption=Sélection des composants
french.CompPageDesc=Cochez les pilotes à installer ; la version entre parenthèses correspond au schéma choisi.
french.SelectVerRequired=Sélectionnez une version de pilote CoolStar.
french.SelectRevRequired=Sélectionnez canaux normaux ou inversés.
french.IconDriverFolder=Dossier des pilotes
french.IconDriverList=Liste des pilotes (DRIVERS.md)
french.StatusTrustingRoots=Installation des racines de signature...
french.StatusInstallingDrivers=Installation des pilotes, veuillez patienter...

japanese.TypeFull=標準インストール（すべてのドライバーグループ: SOF サウンドカード、MAX98390、その他；CoolStar 1.0.6 / 1.0.5-1、通常チャンネル）
japanese.TypeCustom=カスタムインストール（チェックを外したドライバーグループはスキップ；バージョン / 反転チャンネル / サードパーティ / クリーンインストールを選択）
japanese.SofDesc=SOF サウンドカード（csaudiointcsof）
japanese.Max98390Desc=MAX98390 アンプ（max98390）
japanese.AudioDesc=オーディオコントローラー
japanese.BusDesc=バスドライバー
japanese.CodecDesc=オーディオコーデック
japanese.AmpOtherDesc=スピーカーアンプ
japanese.InputDesc=入力デバイス
japanese.CameraDesc=カメラ
japanese.SystemDesc=システム（DPTF / dptf_acpi）
japanese.VerGroup=CoolStar ドライバーバージョン（上でチェックしたドライバーに適用、1 つ選択）
japanese.VerNew=新: CoolStar 1.0.6（2026-03-05）
japanese.VerLegacy=旧: CoolStar 1.0.5（2024-05-05）
japanese.RevGroup=左右チャンネル反転（MAX98390 のみ）
japanese.RevNormal=通常チャンネル（既定）
japanese.RevReverse=左右チャンネル反転
japanese.OssGroup=サードパーティのオープンソース オーディオ ドライバー（追加オプション；上の CoolStar オーディオ ドライバーと排他、選択した競合オーディオ ドライバーを置換）
japanese.OssNone=使用しない — 既定（CoolStar オーディオ ドライバーを使用）
japanese.OssCbsof=Chromebook SOF Audio（Gemini Lake）
japanese.OssJinlon=Jinlon Windows Audio（Comet Lake）
japanese.OssIntel=Intel SOF Windows（Alder Lake-N、実験的）
japanese.OssReplaceInfo=サードパーティ構成が選択されています。前ページでチェックした競合する CoolStar オーディオ ドライバーが置き換わります。続行しますか？
japanese.CleanDesc=クリーンインストール（インストール完了後に再起動が必要）
japanese.SchemeGroup=ドライバー構成（1 つ選択）
japanese.OssNote=サードパーティ構成を選ぶと、前ページでチェックした競合する CoolStar オーディオ ドライバーが置き換わります。
japanese.OptPageCaption=ドライバーのバージョン
japanese.OptPageDesc=ドライバー構成とクリーンインストールを選択してください。次のページに、その構成で利用可能なドライバーとバージョンが表示されます。
japanese.CompPageCaption=コンポーネントの選択
japanese.CompPageDesc=インストールするドライバーを選択してください。括弧内は選択した構成のバージョンです。
japanese.SelectVerRequired=CoolStar ドライバーバージョンを 1 つ選択してください。
japanese.SelectRevRequired=通常または反転チャンネルを選択してください。
japanese.IconDriverFolder=ドライバーフォルダー
japanese.IconDriverList=ドライバー一覧 (DRIVERS.md)
japanese.StatusTrustingRoots=署名ルートをインストールしています...
japanese.StatusInstallingDrivers=ドライバーをインストールしています。しばらくお待ちください...

german.TypeFull=Standardinstallation (alle Gruppen: SOF-Soundkarte, MAX98390, weitere Treiber; CoolStar 1.0.6 / 1.0.5-1, normale Kanäle)
german.TypeCustom=Benutzerdefinierte Installation (nicht angehakte Gruppen werden übersprungen; Version / umgekehrte Kanäle / Fremdtreiber / saubere Installation wählbar)
german.SofDesc=SOF-Soundkarte (csaudiointcsof)
german.Max98390Desc=MAX98390-Verstärker (max98390)
german.AudioDesc=Audio-Controller
german.BusDesc=Bustreiber
german.CodecDesc=Audio-Codecs
german.AmpOtherDesc=Verstärker
german.InputDesc=Eingabegeräte
german.CameraDesc=Kameras
german.SystemDesc=System (DPTF / dptf_acpi)
german.VerGroup=CoolStar-Treiberversion (gilt für die oben angehakten Treiber, eine auswählen)
german.VerNew=Neu: CoolStar 1.0.6 (2026-03-05)
german.VerLegacy=Alt: CoolStar 1.0.5 (2024-05-05)
german.RevGroup=L/R-Kanäle umkehren (nur MAX98390)
german.RevNormal=Normale Kanäle (Standard)
german.RevReverse=L/R-Kanäle umkehren
german.OssGroup=Open-Source-Audiotreiber von Drittanbietern (optional; exklusiv zu den CoolStar-Audiotreibern oben; ersetzt kollidierende Audiotreiber)
german.OssNone=Keine - Standard (CoolStar-Audiotreiber verwenden)
german.OssCbsof=Chromebook SOF Audio (Gemini Lake)
german.OssJinlon=Jinlon Windows Audio (Comet Lake)
german.OssIntel=Intel SOF Windows (Alder Lake-N, experimentell)
german.OssReplaceInfo=Ein Fremdschema ist ausgewählt: Die auf der vorherigen Seite angehakten kollidierenden CoolStar-Audiotreiber werden ersetzt. Fortfahren?
german.CleanDesc=Saubere Installation (Neustart nach der Installation erforderlich)
german.SchemeGroup=Treiberschema (eine auswählen)
german.OssNote=Ein Fremdschema ersetzt die auf der vorherigen Seite angehakten kollidierenden CoolStar-Audiotreiber.
german.OptPageCaption=Treiberversion
german.OptPageDesc=Wählen Sie Treiberschema und saubere Installation; die nächste Seite listet die für dieses Schema verfügbaren Treiber mit ihren Versionen auf.
german.CompPageCaption=Komponenten auswählen
german.CompPageDesc=Haken Sie die zu installierenden Treiber an; die Version in Klammern entspricht dem gewählten Schema.
german.SelectVerRequired=Wählen Sie eine CoolStar-Treiberversion aus.
german.SelectRevRequired=Wählen Sie normale oder umgekehrte Kanäle aus.
german.IconDriverFolder=Treiberordner
german.IconDriverList=Treiberliste (DRIVERS.md)
german.StatusTrustingRoots=Signaturstammzertifikate werden installiert...
german.StatusInstallingDrivers=Treiber werden installiert, bitte warten...

spanish.TypeFull=Instalación predeterminada (todos los grupos: tarjeta SOF, MAX98390, otros controladores; CoolStar 1.0.6 / 1.0.5-1, canales normales)
spanish.TypeCustom=Instalación personalizada (desmarque un grupo para omitirlo; elija versión / canales invertidos / controladores de terceros / instalación limpia)
spanish.SofDesc=Tarjeta de sonido SOF (csaudiointcsof)
spanish.Max98390Desc=Amplificador MAX98390 (max98390)
spanish.AudioDesc=Controladores de audio
spanish.BusDesc=Controladores de bus
spanish.CodecDesc=Códecs de audio
spanish.AmpOtherDesc=Amplificadores
spanish.InputDesc=Dispositivos de entrada
spanish.CameraDesc=Cámaras
spanish.SystemDesc=Sistema (DPTF / dptf_acpi)
spanish.VerGroup=Versión del controlador CoolStar (se aplica a los controladores marcados arriba, elija una)
spanish.VerNew=Nuevo: CoolStar 1.0.6 (2026-03-05)
spanish.VerLegacy=Antiguo: CoolStar 1.0.5 (2024-05-05)
spanish.RevGroup=Invertir canales I/D (solo MAX98390)
spanish.RevNormal=Canales normales (predeterminado)
spanish.RevReverse=Invertir canales I/D
spanish.OssGroup=Controladores de audio de código abierto de terceros (opcional; exclusivos con los controladores de audio CoolStar de arriba; reemplazan los controladores de audio en conflicto)
spanish.OssNone=Ninguno - predeterminado (usar controladores de audio CoolStar)
spanish.OssCbsof=Chromebook SOF Audio (Gemini Lake)
spanish.OssJinlon=Jinlon Windows Audio (Comet Lake)
spanish.OssIntel=Intel SOF Windows (Alder Lake-N, experimental)
spanish.OssReplaceInfo=Se ha elegido un esquema de terceros: se reemplazarán los controladores de audio CoolStar en conflicto marcados en la página anterior. ¿Continuar?
spanish.CleanDesc=Instalación limpia (es necesario reiniciar tras la instalación)
spanish.SchemeGroup=Esquema de controladores (elija una)
spanish.OssNote=Elegir un esquema de terceros reemplaza los controladores de audio CoolStar en conflicto marcados en la página anterior.
spanish.OptPageCaption=Versión del controlador
spanish.OptPageDesc=Elija el esquema de controladores y la instalación limpia; la página siguiente muestra los controladores disponibles para ese esquema con sus versiones.
spanish.CompPageCaption=Seleccionar componentes
spanish.CompPageDesc=Marque los controladores a instalar; la versión entre paréntesis corresponde al esquema elegido.
spanish.SelectVerRequired=Seleccione una versión de controlador CoolStar.
spanish.SelectRevRequired=Seleccione canales normales o invertidos.
spanish.IconDriverFolder=Carpeta de controladores
spanish.IconDriverList=Lista de controladores (DRIVERS.md)
spanish.StatusTrustingRoots=Instalando raíces de firma...
spanish.StatusInstallingDrivers=Instalando controladores, espere por favor...

portuguese.TypeFull=Instalação padrão (todos os grupos: placa SOF, MAX98390, outros drivers; CoolStar 1.0.6 / 1.0.5-1, canais normais)
portuguese.TypeCustom=Instalação personalizada (desmarque um grupo para ignorá-lo; escolha versão / canais invertidos / drivers de terceiros / instalação limpa)
portuguese.SofDesc=Placa de som SOF (csaudiointcsof)
portuguese.Max98390Desc=Amplificador MAX98390 (max98390)
portuguese.AudioDesc=Controladores de áudio
portuguese.BusDesc=Drivers de barramento
portuguese.CodecDesc=Codecs de áudio
portuguese.AmpOtherDesc=Amplificadores
portuguese.InputDesc=Dispositivos de entrada
portuguese.CameraDesc=Câmeras
portuguese.SystemDesc=Sistema (DPTF / dptf_acpi)
portuguese.VerGroup=Versão do driver CoolStar (aplica-se aos drivers marcados acima, escolha um)
portuguese.VerNew=Novo: CoolStar 1.0.6 (2026-03-05)
portuguese.VerLegacy=Antigo: CoolStar 1.0.5 (2024-05-05)
portuguese.RevGroup=Inverter canais E/D (somente MAX98390)
portuguese.RevNormal=Canais normais (padrão)
portuguese.RevReverse=Inverter canais E/D
portuguese.OssGroup=Drivers de áudio de código aberto de terceiros (opcional; exclusivos com os drivers de áudio CoolStar acima; substituem os drivers de áudio em conflito)
portuguese.OssNone=Nenhum - padrão (usar drivers de áudio CoolStar)
portuguese.OssCbsof=Chromebook SOF Audio (Gemini Lake)
portuguese.OssJinlon=Jinlon Windows Audio (Comet Lake)
portuguese.OssIntel=Intel SOF Windows (Alder Lake-N, experimental)
portuguese.OssReplaceInfo=Um esquema de terceiros foi selecionado: os drivers de áudio CoolStar em conflito marcados na página anterior serão substituídos. Continuar?
portuguese.CleanDesc=Instalação limpa (reinicialização necessária após a instalação)
portuguese.SchemeGroup=Esquema de drivers (escolha um)
portuguese.OssNote=Escolher um esquema de terceiros substitui os drivers de áudio CoolStar em conflito marcados na página anterior.
portuguese.OptPageCaption=Versão do driver
portuguese.OptPageDesc=Escolha o esquema de drivers e a instalação limpa; a página seguinte lista os drivers disponíveis para esse esquema com suas versões.
portuguese.CompPageCaption=Selecionar componentes
portuguese.CompPageDesc=Marque os drivers a instalar; a versão entre parênteses corresponde ao esquema escolhido.
portuguese.SelectVerRequired=Selecione uma versão do driver CoolStar.
portuguese.SelectRevRequired=Selecione canais normais ou invertidos.
portuguese.IconDriverFolder=Pasta de drivers
portuguese.IconDriverList=Lista de drivers (DRIVERS.md)
portuguese.StatusTrustingRoots=Instalando raízes de assinatura...
portuguese.StatusInstallingDrivers=Instalando drivers, aguarde...

italian.TypeFull=Installazione predefinita (tutti i gruppi: scheda SOF, MAX98390, altri driver; CoolStar 1.0.6 / 1.0.5-1, canali normali)
italian.TypeCustom=Installazione personalizzata (deseleziona un gruppo per saltarlo; scegli versione / canali invertiti / driver di terze parti / installazione pulita)
italian.SofDesc=Scheda audio SOF (csaudiointcsof)
italian.Max98390Desc=Amplificatore MAX98390 (max98390)
italian.AudioDesc=Controller audio
italian.BusDesc=Driver di bus
italian.CodecDesc=Codec audio
italian.AmpOtherDesc=Amplificatori
italian.InputDesc=Dispositivi di input
italian.CameraDesc=Fotocamere
italian.SystemDesc=Sistema (DPTF / dptf_acpi)
italian.VerGroup=Versione driver CoolStar (vale per i driver selezionati sopra, scegline uno)
italian.VerNew=Nuovo: CoolStar 1.0.6 (2026-03-05)
italian.VerLegacy=Vecchio: CoolStar 1.0.5 (2024-05-05)
italian.RevGroup=Inverti canali S/D (solo MAX98390)
italian.RevNormal=Canali normali (predefinito)
italian.RevReverse=Inverti canali S/D
italian.OssGroup=Driver audio open source di terze parti (opzionale; esclusivi con i driver audio CoolStar sopra; sostituiscono i driver audio in conflitto)
italian.OssNone=Nessuno - predefinito (usa i driver audio CoolStar)
italian.OssCbsof=Chromebook SOF Audio (Gemini Lake)
italian.OssJinlon=Jinlon Windows Audio (Comet Lake)
italian.OssIntel=Intel SOF Windows (Alder Lake-N, sperimentale)
italian.OssReplaceInfo=È stato scelto uno schema di terze parti: i driver audio CoolStar in conflitto selezionati nella pagina precedente saranno sostituiti. Continuare?
italian.CleanDesc=Installazione pulita (riavvio necessario al termine)
italian.SchemeGroup=Schema driver (scegline uno)
italian.OssNote=Scegliere uno schema di terze parti sostituisce i driver audio CoolStar in conflitto selezionati nella pagina precedente.
italian.OptPageCaption=Versione driver
italian.OptPageDesc=Scegli schema driver e installazione pulita; la pagina successiva elenca i driver disponibili per quello schema con le versioni.
italian.CompPageCaption=Seleziona componenti
italian.CompPageDesc=Seleziona i driver da installare; la versione tra parentesi corrisponde allo schema scelto.
italian.SelectVerRequired=Seleziona una versione del driver CoolStar.
italian.SelectRevRequired=Seleziona canali normali o invertiti.
italian.IconDriverFolder=Cartella driver
italian.IconDriverList=Elenco driver (DRIVERS.md)
italian.StatusTrustingRoots=Installazione delle radici di firma...
italian.StatusInstallingDrivers=Installazione dei driver, attendere...

russian.TypeFull=Стандартная установка (все группы: звуковая карта SOF, MAX98390, другие драйверы; CoolStar 1.0.6 / 1.0.5-1, обычные каналы)
russian.TypeCustom=Выборочная установка (снимите флажок, чтобы пропустить группу; выберите версию / инверсию каналов / сторонние драйверы / чистую установку)
russian.SofDesc=Звуковая карта SOF (csaudiointcsof)
russian.Max98390Desc=Усилитель MAX98390 (max98390)
russian.AudioDesc=Аудиоконтроллеры
russian.BusDesc=Драйверы шин
russian.CodecDesc=Аудиокодеки
russian.AmpOtherDesc=Усилители
russian.InputDesc=Устройства ввода
russian.CameraDesc=Камеры
russian.SystemDesc=Система (DPTF / dptf_acpi)
russian.VerGroup=Версия драйверов CoolStar (применяется к отмеченным выше драйверам, выберите одну)
russian.VerNew=Новый: CoolStar 1.0.6 (2026-03-05)
russian.VerLegacy=Старый: CoolStar 1.0.5 (2024-05-05)
russian.RevGroup=Инверсия каналов Л/П (только MAX98390)
russian.RevNormal=Обычные каналы (по умолчанию)
russian.RevReverse=Инверсия каналов Л/П
russian.OssGroup=Сторонние аудиодрайверы с открытым кодом (опционально; несовместимы с аудиодрайверами CoolStar выше; заменяют конфликтующие аудиодрайверы)
russian.OssNone=Не использовать — по умолчанию (аудиодрайверы CoolStar)
russian.OssCbsof=Chromebook SOF Audio (Gemini Lake)
russian.OssJinlon=Jinlon Windows Audio (Comet Lake)
russian.OssIntel=Intel SOF Windows (Alder Lake-N, экспериментально)
russian.OssReplaceInfo=Выбрана сторонняя схема: конфликтующие аудиодрайверы CoolStar, отмеченные на предыдущей странице, будут заменены. Продолжить?
russian.CleanDesc=Чистая установка (после установки требуется перезагрузка)
russian.SchemeGroup=Схема драйверов (выберите одну)
russian.OssNote=Выбор сторонней схемы заменит конфликтующие аудиодрайверы CoolStar, отмеченные на предыдущей странице.
russian.OptPageCaption=Версия драйверов
russian.OptPageDesc=Выберите схему драйверов и чистую установку; на следующей странице перечислены доступные для этой схемы драйверы с версиями.
russian.CompPageCaption=Выбор компонентов
russian.CompPageDesc=Отметьте драйверы для установки; версия в скобках соответствует выбранной схеме.
russian.SelectVerRequired=Выберите версию драйверов CoolStar.
russian.SelectRevRequired=Выберите обычные или инвертированные каналы.
russian.IconDriverFolder=Папка драйверов
russian.IconDriverList=Список драйверов (DRIVERS.md)
russian.StatusTrustingRoots=Установка корневых сертификатов подписи...
russian.StatusInstallingDrivers=Установка драйверов, подождите...

arabic.TypeFull=التثبيت الافتراضي (جميع مجموعات التشغيل: بطاقة SOF، MAX98390، برامج تشغيل أخرى؛ CoolStar 1.0.6 / 1.0.5-1، قنوات عادية)
arabic.TypeCustom=تثبيت مخصص (أزل العلامة لتخطي أي مجموعة؛ اختر الإصدار / عكس القنوات / برامج تشغيل خارجية / تثبيت نظيف)
arabic.SofDesc=بطاقة صوت SOF (csaudiointcsof)
arabic.Max98390Desc=مضخم MAX98390 (max98390)
arabic.AudioDesc=وحدات تحكم الصوت
arabic.BusDesc=برامج تشغيل الناقل
arabic.CodecDesc=برامج ترميز الصوت
arabic.AmpOtherDesc=مضخمات الصوت
arabic.InputDesc=أجهزة الإدخال
arabic.CameraDesc=الكاميرات
arabic.SystemDesc=النظام (DPTF / dptf_acpi)
arabic.VerGroup=إصدار برامج تشغيل CoolStar (ينطبق على برامج التشغيل المحددة أعلاه، اختر واحدًا)
arabic.VerNew=جديد: CoolStar 1.0.6 (2026-03-05)
arabic.VerLegacy=قديم: CoolStar 1.0.5 (2024-05-05)
arabic.RevGroup=عكس القنوات اليمنى/اليسرى (MAX98390 فقط)
arabic.RevNormal=قنوات عادية (افتراضي)
arabic.RevReverse=عكس القنوات اليمنى/اليسرى
arabic.OssGroup=برامج تشغيل صوتية مفتوحة المصدر من طرف ثالث (اختياري؛ حصرية مع برامج تشغيل الصوت CoolStar أعلاه؛ تستبدل برامج التشغيل الصوتية المتعارضة)
arabic.OssNone=لا شيء - افتراضي (استخدام برامج تشغيل الصوت CoolStar)
arabic.OssCbsof=Chromebook SOF Audio (Gemini Lake)
arabic.OssJinlon=Jinlon Windows Audio (Comet Lake)
arabic.OssIntel=Intel SOF Windows (Alder Lake-N، تجريبي)
arabic.OssReplaceInfo=تم اختيار نظام خارجي: سيتم استبدال برامج تشغيل الصوت CoolStar المتعارضة المحددة في الصفحة السابقة. هل تريد المتابعة؟
arabic.CleanDesc=تثبيت نظيف (يلزم إعادة التشغيل بعد التثبيت)
arabic.SchemeGroup=نظام برامج التشغيل (اختر واحدًا)
arabic.OssNote=اختيار نظام خارجي يستبدل برامج تشغيل الصوت CoolStar المتعارضة المحددة في الصفحة السابقة.
arabic.OptPageCaption=إصدار برامج التشغيل
arabic.OptPageDesc=اختر نظام برامج التشغيل والتثبيت النظيف؛ تعرض الصفحة التالية برامج التشغيل المتاحة لذلك النظام مع إصداراتها.
arabic.CompPageCaption=اختيار المكونات
arabic.CompPageDesc=حدد برامج التشغيل المراد تثبيتها؛ الإصدار بين الأقواس يطابق النظام المختار.
arabic.SelectVerRequired=اختر إصدار برامج تشغيل CoolStar واحدًا.
arabic.SelectRevRequired=اختر قنوات عادية أو معكوسة.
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
; Official CoolStar 1.0.5-1 installer, run only when the clean-install component is checked
Source: "..\tools\official\csaudiointcsof.1.0.5-1-installer.exe"; DestDir: "{app}\tools\official"; Flags: ignoreversion
; CA installer -- puts the root the catalogs chain to into Root and
; TrustedPublisher. Without it pnputil rejects every package with 0xE0000242.
Source: "..\certs\pikachu-certificate-install.exe"; DestDir: "{app}\certs"; Flags: ignoreversion
; install / uninstall helpers
Source: "..\scripts\*.bat";   DestDir: "{app}\scripts";      Flags: ignoreversion
Source: "..\scripts\setup-jinlon.ps1"; DestDir: "{app}\scripts"; Flags: ignoreversion
; open-source audio stacks: third-party licence texts and integration notes
Source: "..\third_party\opensource-audio\prebuilt\chromebook-sof-audio-v0.6.6\licenses\*"; DestDir: "{app}\licenses\opensource\chromebook-sof-audio"; Flags: ignoreversion
Source: "..\third_party\opensource-audio\prebuilt\jinlon-windows-audio-v1.4.0\LICENSE"; DestDir: "{app}\licenses\opensource\jinlon-windows-audio"; Flags: ignoreversion
Source: "..\third_party\opensource-audio\prebuilt\jinlon-windows-audio-v1.4.0\THIRD_PARTY_LICENSES.md"; DestDir: "{app}\licenses\opensource\jinlon-windows-audio"; Flags: ignoreversion
Source: "..\third_party\opensource-audio\prebuilt\intel-sof-windows-v0.1.0-rc.2\LICENSE"; DestDir: "{app}\licenses\opensource\intel-sof-windows"; Flags: ignoreversion
Source: "..\third_party\opensource-audio\README.md"; DestDir: "{app}\docs\opensource-audio"; Flags: ignoreversion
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
Filename: "{app}\scripts\install-drivers.bat"; Parameters: "{code:GetDriversArg} {code:GetVerArg} {code:GetRevArg} {code:GetOssArg} {code:GetCleanArg}"; StatusMsg: "{cm:StatusInstallingDrivers}"; Flags: waituntilterminated runhidden

[UninstallRun]
Filename: "{app}\scripts\uninstall-drivers.bat"; Flags: waituntilterminated runhidden; RunOnceId: "RemoveDrivers"

[Code]
var
  OptPage, CompPage: TWizardPage;
  OptLabel: TNewStaticText;
  SchemePanel, RevPanel: TPanel;
  SchemeNewRadio, SchemeLegacyRadio, SchemeCbsofRadio, SchemeJinlonRadio, SchemeIntelRadio: TNewRadioButton;
  RevNormalRadio, RevReverseRadio: TNewRadioButton;
  CleanCheck: TNewCheckBox;
  CompList: TNewCheckListBox;
  DrvSel: array[0..37] of Boolean;
  DrvRow: array[0..37] of Integer;
  RowCount: Integer;

procedure AddOptionLabel(const Caption: String; var Y: Integer);
begin
  OptLabel := TNewStaticText.Create(OptPage);
  OptLabel.Parent := OptPage.Surface;
  OptLabel.Left := ScaleX(0);
  OptLabel.Top := Y;
  OptLabel.Caption := Caption;
  Y := Y + ScaleY(20);
end;

function AddRadio(const AParent: TPanel; const Caption: String; TopPos: Integer): TNewRadioButton;
var
  R: TNewRadioButton;
begin
  R := TNewRadioButton.Create(OptPage);
  R.Parent := AParent;
  R.Left := ScaleX(8);
  R.Top := TopPos;
  R.Width := AParent.Width - ScaleX(8);
  R.Height := ScaleY(18);
  R.Caption := Caption;
  R.Checked := False;
  Result := R;
end;

function MakeRadioPanel(TopPos, H: Integer): TPanel;
var
  P: TPanel;
begin
  P := TPanel.Create(OptPage);
  P.Parent := OptPage.Surface;
  P.Left := ScaleX(0);
  P.Top := TopPos;
  P.Width := OptPage.SurfaceWidth;
  P.Height := ScaleY(H);
  P.BevelOuter := bvNone;
  P.ParentBackground := True;
  Result := P;
end;

function SchemeCode: Integer;
begin
  if SchemeLegacyRadio.Checked then
    Result := 1
  else if SchemeCbsofRadio.Checked then
    Result := 2
  else if SchemeJinlonRadio.Checked then
    Result := 3
  else if SchemeIntelRadio.Checked then
    Result := 4
  else
    Result := 0;
end;

function IsHidden(Idx: Integer): Boolean;
var
  C: Integer;
begin
  Result := False;
  C := SchemeCode();
  if C <= 1 then
  begin
    if (C = 1) and ((Idx = 19) or (Idx = 20) or (Idx = 21)) then
      Result := True;
  end
  else
  begin
    if (Idx = 1) or (Idx = 2) or (Idx = 8) or (Idx = 22) or (Idx = 23) then
      Result := True;
    if (C = 2) and (Idx = 15) then
      Result := True;
    if (C = 3) and (Idx = 17) then
      Result := True;
  end;
end;

procedure UpdateReverseState;
begin
  if SchemeNewRadio.Checked or SchemeLegacyRadio.Checked then
  begin
    RevNormalRadio.Enabled := True;
    RevReverseRadio.Enabled := True;
  end
  else
  begin
    RevNormalRadio.Enabled := False;
    RevReverseRadio.Enabled := False;
    RevNormalRadio.Checked := True;
  end;
end;

procedure SchemeChanged(Sender: TObject);
begin
  UpdateReverseState();
end;

function DriverCaption(Idx: Integer): String;
var
  Leg, Rev: Boolean;
begin
  Leg := SchemeLegacyRadio.Checked;
  Rev := RevReverseRadio.Checked;
  case Idx of
    0: Result := 'csaudioamdsof (v1.0.1.0)';
    1: Result := 'csaudiointcsof (v1.0.5.1)';
    2: if Leg then Result := 'csaudiosstavs (v1.0.4.0)' else Result := 'csaudiosof4skl (v1.0.6.0)';
    3: Result := 'acpbus (v1.0.0.0)';
    4: Result := 'cbtable (v1.0.1.0)';
    5: Result := 'crosecbus (v2.1.0.0)';
    6: Result := 'croseci2c (v1.0.2.0)';
    7: Result := 'crosectypec (v1.0.1.0)';
    8: if Leg then Result := 'sklhdaudbus (v1.0.5.0)' else Result := 'sklhdaudbus (v1.0.6.0)';
    9: Result := 'intelpmc (v1.0.0.0)';
    10: Result := 'inteltcss (v1.0.0.0)';
    11: Result := 'iaLPSS2_SPI (v30.100.1633.03)';
    12: Result := 'iaLPSS2_UART2 (v5.123.1.1023)';
    13: Result := 'croseccodec (v1.0.1.0)';
    14: if Leg then Result := 'cs42l42 (v1.0.0.0)' else Result := 'cs42l42 (v1.0.1.0)';
    15: Result := 'da7219 (v1.0.1.0)';
    16: Result := 'nau8825 (v1.0.1.0)';
    17: if Leg then Result := 'rt5682 (v1.0.2.0)' else Result := 'rt5682 (v1.0.3.0)';
    18: if Leg then Result := 'rt5682s (v1.0.1.0)' else Result := 'rt5682s (v1.0.2.0)';
    19: Result := 'rt5650 (v1.0.1.0)';
    20: Result := 'rt5514 (v1.0.1.0)';
    21: Result := 'rt5663 (v1.0.1.0)';
    22: Result := 'max98357a (v1.0.3.0)';
    23:
      if Leg then
      begin
        if Rev then Result := 'max98390 (v1.0.1.1)' else Result := 'max98390 (v1.0.1.0)';
      end
      else
      begin
        if Rev then Result := 'max98390 (v1.0.2.1)' else Result := 'max98390 (v1.0.2.0)';
      end;
    24: Result := 'opengmaxcodec (v1.0.1.0)';
    25: Result := 'rt1011 (v1.0.1.0)';
    26: if Leg then Result := 'rt1015 (v1.0.1.0)' else Result := 'rt1015 (v1.0.2.0)';
    27: Result := 'rt1019 (v1.0.0.0)';
    28: if Leg then Result := 'ssm4567 (v1.0.1)' else Result := 'ssm4567 (v1.0.2.0)';
    29: Result := 'crostouchpad-synaptics (v4.1)';
    30: Result := 'crostouchpad-cypress (v4.1)';
    31: Result := 'crostouchpad-cypress-smbus (v4.1)';
    32: Result := 'crostouchpad-atmel (v4.1)';
    33: Result := 'crostouchpad-elan (v4.1)';
    34: Result := 'crosfingerprint (v1.0.0.0)';
    35: Result := 'ov5675 (v63.22000.0.13186)';
    36: Result := 'iaisp64_46xx_ADL (v63.22000.10.18461)';
    37: Result := 'dptf_acpi (v8.6.10401.9906)';
  else
    Result := '';
  end;
end;

procedure AddDriverRow(Idx: Integer);
begin
  if IsHidden(Idx) then exit;
  CompList.AddCheckBox(DriverCaption(Idx), '', 1, DrvSel[Idx], True, False, True, nil);
  DrvRow[Idx] := RowCount;
  RowCount := RowCount + 1;
end;

procedure AddCategory(const Caption: String; I0, I1, I2, I3, I4, I5, I6, I7, I8, I9, I10, I11: Integer);
begin
  CompList.AddCheckBox(Caption, '', 0, True, True, True, True, nil);
  RowCount := RowCount + 1;
  if I0 >= 0 then AddDriverRow(I0);
  if I1 >= 0 then AddDriverRow(I1);
  if I2 >= 0 then AddDriverRow(I2);
  if I3 >= 0 then AddDriverRow(I3);
  if I4 >= 0 then AddDriverRow(I4);
  if I5 >= 0 then AddDriverRow(I5);
  if I6 >= 0 then AddDriverRow(I6);
  if I7 >= 0 then AddDriverRow(I7);
  if I8 >= 0 then AddDriverRow(I8);
  if I9 >= 0 then AddDriverRow(I9);
  if I10 >= 0 then AddDriverRow(I10);
  if I11 >= 0 then AddDriverRow(I11);
end;

procedure BuildCompList;
var
  i: Integer;
begin
  if CompList <> nil then
  begin
    CompList.Free;
    CompList := nil;
  end;
  CompList := TNewCheckListBox.Create(CompPage);
  CompList.Parent := CompPage.Surface;
  CompList.Left := ScaleX(0);
  CompList.Top := ScaleY(0);
  CompList.Width := CompPage.SurfaceWidth;
  CompList.Height := CompPage.SurfaceHeight;
  RowCount := 0;
  for i := 0 to 37 do DrvRow[i] := -1;

  AddCategory(CustomMessage('AudioDesc'), 1, 0, 2, -1, -1, -1, -1, -1, -1, -1, -1, -1);
  AddCategory(CustomMessage('AmpOtherDesc'), 23, 22, 24, 25, 26, 27, 28, -1, -1, -1, -1, -1);
  AddCategory(CustomMessage('BusDesc'), 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, -1, -1);
  AddCategory(CustomMessage('CodecDesc'), 13, 14, 15, 16, 17, 18, 19, 20, 21, -1, -1, -1);
  AddCategory(CustomMessage('InputDesc'), 29, 30, 31, 32, 33, 34, -1, -1, -1, -1, -1, -1);
  AddCategory(CustomMessage('CameraDesc'), 35, 36, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1);
  AddCategory(CustomMessage('SystemDesc'), 37, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1);
end;

procedure SaveDrvSel;
var
  i: Integer;
begin
  if CompList = nil then exit;
  for i := 0 to 37 do
    if DrvRow[i] >= 0 then
      DrvSel[i] := CompList.Checked[DrvRow[i]];
  if not DrvSel[23] then
    RevNormalRadio.Checked := True;
end;

procedure InitializeWizard();
var
  Y, i: Integer;
begin
  for i := 0 to 37 do
  begin
    DrvSel[i] := True;
    DrvRow[i] := -1;
  end;
  CompList := nil;

  OptPage := CreateCustomPage(wpSelectDir, CustomMessage('OptPageCaption'), CustomMessage('OptPageDesc'));
  Y := ScaleY(2);

  AddOptionLabel(CustomMessage('SchemeGroup'), Y);
  SchemePanel := MakeRadioPanel(Y, 92);
  SchemeNewRadio := AddRadio(SchemePanel, CustomMessage('VerNew'), ScaleY(0));
  SchemeLegacyRadio := AddRadio(SchemePanel, CustomMessage('VerLegacy'), ScaleY(18));
  SchemeCbsofRadio := AddRadio(SchemePanel, CustomMessage('OssCbsof'), ScaleY(36));
  SchemeJinlonRadio := AddRadio(SchemePanel, CustomMessage('OssJinlon'), ScaleY(54));
  SchemeIntelRadio := AddRadio(SchemePanel, CustomMessage('OssIntel'), ScaleY(72));
  SchemeNewRadio.Checked := True;
  SchemeNewRadio.OnClick := @SchemeChanged;
  SchemeLegacyRadio.OnClick := @SchemeChanged;
  SchemeCbsofRadio.OnClick := @SchemeChanged;
  SchemeJinlonRadio.OnClick := @SchemeChanged;
  SchemeIntelRadio.OnClick := @SchemeChanged;
  Y := Y + ScaleY(100);

  AddOptionLabel(CustomMessage('RevGroup'), Y);
  RevPanel := MakeRadioPanel(Y, 38);
  RevNormalRadio := AddRadio(RevPanel, CustomMessage('RevNormal'), ScaleY(0));
  RevReverseRadio := AddRadio(RevPanel, CustomMessage('RevReverse'), ScaleY(18));
  RevNormalRadio.Checked := True;
  Y := Y + ScaleY(48);

  CleanCheck := TNewCheckBox.Create(OptPage);
  CleanCheck.Parent := OptPage.Surface;
  CleanCheck.Left := ScaleX(0);
  CleanCheck.Top := Y;
  CleanCheck.Width := OptPage.SurfaceWidth;
  CleanCheck.Height := ScaleY(18);
  CleanCheck.Caption := CustomMessage('CleanDesc');
  CleanCheck.Checked := False;

  UpdateReverseState();

  CompPage := CreateCustomPage(OptPage.ID, CustomMessage('CompPageCaption'), CustomMessage('CompPageDesc'));
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (PageID = wpSelectComponents);
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = OptPage.ID then
    UpdateReverseState();
  if CurPageID = CompPage.ID then
    BuildCompList();
  if CurPageID = wpFinished then
  begin
    if WizardForm.NoRadio.Visible then
      WizardForm.NoRadio.Checked := True;
  end;
end;

function GetDriversArg(Param: String): String;
var
  i: Integer;
begin
  Result := '';
  for i := 0 to 37 do
  begin
    if DrvSel[i] and (not IsHidden(i)) then
      Result := Result + '1'
    else
      Result := Result + '0';
  end;
end;

function GetVerArg(Param: String): String;
begin
  if SchemeLegacyRadio.Checked then
    Result := 'legacy'
  else
    Result := 'new';
end;

function GetRevArg(Param: String): String;
begin
  if (SchemeNewRadio.Checked or SchemeLegacyRadio.Checked) and DrvSel[23] and RevReverseRadio.Checked then
    Result := 'reverse'
  else
    Result := 'normal';
end;

function GetOssArg(Param: String): String;
begin
  if SchemeCbsofRadio.Checked then
    Result := 'cbsof'
  else if SchemeJinlonRadio.Checked then
    Result := 'jinlon'
  else if SchemeIntelRadio.Checked then
    Result := 'intel'
  else
    Result := 'none';
end;

function GetCleanArg(Param: String): String;
begin
  if CleanCheck.Checked then
    Result := 'clean'
  else
    Result := 'noclean';
end;

function NeedRestart(): Boolean;
begin
  Result := True;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if CurPageID = CompPage.ID then
    SaveDrvSel();
end;

function BackButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if CurPageID = CompPage.ID then
    SaveDrvSel();
end;
