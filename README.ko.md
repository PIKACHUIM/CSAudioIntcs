<div align="center">

# ChromeBook/Box Windows 전용 드라이버 팩

Chromebook/box용 드라이버 팩 모음으로, 일반적이지 않은 Chrome 기기 드라이버 수십 종을 포함합니다

![platform](docs/badges/platform.svg) ![drivers](docs/badges/drivers.svg) ![installer](docs/badges/installer.svg) ![license](docs/badges/license.svg)

[드라이버 다운로드](../../releases) · [드라이버 목록](docs/DRIVERS.md) · [패치 기록](docs/PATCH-ANALYSIS.md) · [버전 차이](docs/UPSTREAM.md) · [라이선스](LICENSE)

[简体中文](README.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · [**한국어**](README.ko.md) · [Français](README.fr.md) · [日本語](README.ja.md)

[Deutsch](README.de.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md) · [Русский](README.ru.md) · [العربية](README.ar.md)

</div>

---

## 개요

ChromeBook / ChromeBox 전용 드라이버 팩으로, 40개 드라이버와 178개 하드웨어 ID를 지원합니다.

이 프로젝트는 기기별 호환성을 조정했으며 오디오 등 전용 하드웨어 설정용 드라이버도 포함합니다.

| 항목 | 내용 |
|---|---|
| 드라이버 | 40개, 지원 하드웨어 178개 |
| 기기 | 오디오 컨트롤러, codec, 앰프, 터치패드, 터치스크린, 지문 인식, 카메라, EC 버스, DPTF |
| 플랫폼 | Intel Skylake ~ Alder Lake, AMD Rembrandt / Phoenix |
| 파일 | 순수 `INF` + `SYS` + `CAT`, 압축 파일이나 자동 압축 해제 설치 프로그램 없음 |
| 도구 | Microsoft DPInst 2.1, Inno Setup 6 |

## 환경 요구 사항
1. Windows 10 X64 1607 이상
2. Windows 11 2026년 7월 업데이트 이상: "코드 무결성 예외 정책의 교차 인증서"를 꺼야 합니다:
    ```pwsh
    CiTool.exe --remove-policy "{8F9CB695-5D48-48D6-A329-7202B44607E3}"
    ```


다음 조건은 **필요 없습니다**:
  1. Secure Boot를 **끌 필요 없음**
  2. 테스트 모드를 **켤 필요 없음**
  3. "Microsoft 취약한 드라이버 차단 목록"을 **끌 필요 없음**

## 위험 안내
1. Chromebook에 Windows를 설치하면 벽돌(brick)이 될 위험이 있습니다
2. 이 드라이버는 충분히 테스트되지 않았으므로 사용 위험은 사용자 부담입니다


## 설치 방법

1. [Releases](../../releases)에서 `ChromeBook-Windows-Driver-<버전>-x64.exe` 다운로드
2. 관리자 권한으로 실행한 뒤 설치 완료 후 재부팅

## 설치 과정

1. 설치 프로그램은 먼저 서명 루트를 가져오며 Windows 기본 CA도 보완합니다
2. 드라이버 서명에 사용하는 테스트 인증서와 신뢰할 수 있는 교차 CA 루트 인증서를 가져옵니다
3. 순서대로 DPInst를 호출하며 같은 버전의 드라이버가 이미 설치되어 있으면 건너뜁니다

x64만 지원하며 a64 및 x32 Windows용 드라이버 패키지는 없습니다.

## 프로젝트 구조

```
.
├── drivers/             드라이버 본체, audio codec amp bus input camera system 으로 분류
├── installer/           Install.iss(패키징 스크립트), payload.list(설치 순서)
├── scripts/             preflight, 설치, 제거, 루트 인증서 가져오기
├── certs/               서명 루트 설치 프로그램
├── reference/originals/ CoolStar 공식 원본 패키지, 차이 비교용
├── src/ssm4567/         SSM4567 앰프 드라이버 소스
├── tools/               DPInst, 문서 생성, 바이너리 비교
└── docs/                드라이버 목록, 패치 기록, 서명 상태, 버전 차이
```

## 드라이버 목록

| 분류 | 드라이버 | 버전 |
|---|---|---|
| 오디오 | `csaudiosof4skl` | 1.0.6.0 |
| 오디오 | `csaudiointcsof` | 1.0.5.1 |
| 오디오 | `csaudioamdsof` | 1.0.1.0 |
| 오디오 | `ssm4567` | 1.0.2.0 |
| Codec | `nau8825` | 1.0.1.0 |
| Codec | `nau88l25rvp` | 17.51.14.673 |
| Codec | `cs42l42` | 1.0.1.0 |
| Codec | `da7219` | 1.0.1.0 |
| Codec | `rt5682` | 1.0.3.0 |
| Codec | `rt5682s` | 1.0.2.0 |
| Codec | `rt5650` | 1.0.1.0 |
| Codec | `rt5514` | 1.0.1.0 |
| Codec | `rt5663` | 1.0.1.0 |
| Codec | `croseccodec` | 1.0.1.0 |
| 앰프 | `max98357a` | 1.0.3.0 |
| 앰프 | `max98390` | 1.0.2.0 |
| 앰프 | `opengmaxcodec` | 1.0.1.0 |
| 앰프 | `rt1011` | 1.0.1.0 |
| 앰프 | `rt1015` | 1.0.2.0 |
| 앰프 | `rt1019` | 1.0.0.0 |
| 버스 및 시스템 | `acpbus` | 1.0.0.0 |
| 버스 및 시스템 | `cbtable` | 1.0.1.0 |
| 버스 및 시스템 | `crosecbus` | 2.1.0.0 |
| 버스 및 시스템 | `croseci2c` | 1.0.2.0 |
| 버스 및 시스템 | `crosectypec` | 1.0.1.0 |
| 버스 및 시스템 | `sklhdaudbus` | 1.0.6.0 |
| 버스 및 시스템 | `intelpmc` | 1.0.0.0 |
| 버스 및 시스템 | `inteltcss` | 1.0.0.0 |
| 버스 및 시스템 | `iaLPSS2_SPI` | 30.100.1633.03 |
| 버스 및 시스템 | `iaLPSS2_UART2` | 5.123.1.1023 |
| 버스 및 시스템 | `dptf_acpi` | 8.6.10401.9906 |
| 입력 및 카메라 | `crostouchpad-synaptics` | 4.1 |
| 입력 및 카메라 | `crostouchpad-cypress` | 4.1 |
| 입력 및 카메라 | `crostouchpad-cypress-smbus` | 4.1 |
| 입력 및 카메라 | `crostouchpad-atmel` | 4.1 |
| 입력 및 카메라 | `crostouchpad-elan` | 4.1 |
| 입력 및 카메라 | `crosfingerprint` | 1.0.0.0 |
| 입력 및 카메라 | `ov5675` | 63.22000.0.13186 |
| 입력 및 카메라 | `iaisp64_46xx_ADL` | 63.22000.10.18461 |

1. `nau88l25rvp`와 `nau8825`는 동일한 하드웨어 ID `ACPI\10508825`를 사용하며, 기본적으로 CoolStar 버전이 사용됩니다
2. `max98390`은 4채널 좌우 스피커 반전 버전을 제공하며, 이 드라이버는 비공식 WHQL 서명을 사용하고 27.01 버전부터 선택하여 설치할 수 있습니다




## 빌드 방법

[Inno Setup 6](https://jrsoftware.org/isinfo.php)으로 설치 패키지를 빌드합니다.

```bat
:: 선택 사항, payload에 누락된 파일이 없는지 확인
powershell -ExecutionPolicy Bypass -File scripts\preflight.ps1

ISCC.exe installer\Install.iss
ISCC.exe /DMyAppVersion=27.01.01 installer\Install.iss
```


## 오픈 소스 라이선스

이 프로젝트는 [MIT 라이선스](LICENSE)에 따라 배포됩니다.

드라이버 바이너리의 저작권은 각 원 제조사에 있으며 MIT 범위에 포함되지 않습니다:

| 구성 요소 | 라이선스 |
|---|---|
| CoolStar 오디오 드라이버 | 상용 라이선스, 기기별 과금 |
| `src/ssm4567` | `src/ssm4567/LICENSE.txt` |
| `tools/dpinst/dpinst.exe` | Microsoft, WDK와 함께 배포 |
| ChromeOS EC, 터치패드, 카메라, DPTF 등 | 각 제조사 |

MIT는 이 저장소에서 추가한 부분에만 적용되며, 위 구성 요소의 라이선스 상태를 변경하지 않습니다.

이 저장소는 Google, CoolStar 및 어떤 하드웨어 제조사와도 제휴 관계가 없습니다.
