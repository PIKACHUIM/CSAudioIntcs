<div align="center">

# ChromeBook/Box Windows Driver Pack

A driver pack for Chromebook and Chromebox, covering dozens of uncommon Chrome devices

![platform](docs/badges/platform.svg) ![drivers](docs/badges/drivers.svg) ![installer](docs/badges/installer.svg) ![license](docs/badges/license.svg)

[Download](../../releases) · [Driver list](docs/DRIVERS.md) · [Patch notes](docs/PATCH-ANALYSIS.md) · [Version gaps](docs/UPSTREAM.md) · [Licence](LICENSE)

[简体中文](README.md) · [繁體中文](README.zh-TW.md) · [**English**](README.en.md) · [한국어](README.ko.md) · [Français](README.fr.md) · [日本語](README.ja.md)

[Deutsch](README.de.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md) · [Русский](README.ru.md) · [العربية](README.ar.md)

</div>

---

## Overview

40 drivers covering 178 hardware IDs.

The pack is adapted per device and includes the audio-specific hardware setup drivers.

| Item | Detail |
|---|---|
| Drivers | 40, covering 178 hardware IDs |
| Devices | Audio controllers, codecs, amplifiers, touchpads, touchscreens, fingerprint, cameras, EC bus, DPTF |
| Platforms | Intel Skylake through Alder Lake, AMD Rembrandt / Phoenix |
| Files | Plain `INF` + `SYS` + `CAT`, no archives or self-extracting installers |
| Tooling | Microsoft DPInst 2.1, Inno Setup 6 |

## Requirements
1. Windows 10 x64 1607 or newer
2. Windows 11 with the July 2026 update or newer: turn off the "code integrity cross-signed certificate" policy:
    ```pwsh
    CiTool.exe --remove-policy "{8F9CB695-5D48-48D6-A329-7202B44607E3}"
    ```


None of the following is required:
  1. **No need** to turn off Secure Boot
  2. **No need** to enable test mode
  3. **No need** to turn off the "Microsoft vulnerable driver blocklist"

## Risks
1. Installing Windows on a Chromebook can brick it
2. These drivers have not been thoroughly tested, use at your own risk


## Install

1. Download `ChromeBook-Windows-Driver-<version>-x64.exe` from [Releases](../../releases)
2. Right-click and run as administrator, then reboot

## What the installer does

1. Imports the signing roots first, including the CAs that ship with Windows
2. Imports the test certificate and the trusted cross-CA root used to sign the drivers
3. Calls DPInst for each package in order, skipping packages already installed at the same version

x64 only. a64 and x32 Windows have no matching packages.

## Repository layout

```
.
├── drivers/             the drivers, sorted into audio codec amp bus input camera system
├── installer/           Install.iss (packaging), payload.list (install order)
├── scripts/             preflight, install, uninstall, trust roots
├── certs/               signing root installer
├── reference/originals/ pristine CoolStar packages, used as a diff baseline
├── src/ssm4567/         SSM4567 amplifier driver source
├── tools/               DPInst, doc generator, binary comparison
└── docs/                driver list, patch details, signature status, version gaps
```

## Driver list

| Category | Driver | Version |
|---|---|---|
| Audio | `csaudiosof4skl` | 1.0.6.0 |
| Audio | `csaudiointcsof` | 1.0.5.1 |
| Audio | `csaudioamdsof` | 1.0.1.0 |
| Audio | `ssm4567` | 1.0.2.0 |
| Codecs | `nau8825` | 1.0.1.0 |
| Codecs | `nau88l25rvp` | 17.51.14.673 |
| Codecs | `cs42l42` | 1.0.1.0 |
| Codecs | `da7219` | 1.0.1.0 |
| Codecs | `rt5682` | 1.0.3.0 |
| Codecs | `rt5682s` | 1.0.2.0 |
| Codecs | `rt5650` | 1.0.1.0 |
| Codecs | `rt5514` | 1.0.1.0 |
| Codecs | `rt5663` | 1.0.1.0 |
| Codecs | `croseccodec` | 1.0.1.0 |
| Amplifiers | `max98357a` | 1.0.3.0 |
| Amplifiers | `max98390` | 1.0.2.0 |
| Amplifiers | `opengmaxcodec` | 1.0.1.0 |
| Amplifiers | `rt1011` | 1.0.1.0 |
| Amplifiers | `rt1015` | 1.0.2.0 |
| Amplifiers | `rt1019` | 1.0.0.0 |
| Bus and system | `acpbus` | 1.0.0.0 |
| Bus and system | `cbtable` | 1.0.1.0 |
| Bus and system | `crosecbus` | 2.1.0.0 |
| Bus and system | `croseci2c` | 1.0.2.0 |
| Bus and system | `crosectypec` | 1.0.1.0 |
| Bus and system | `sklhdaudbus` | 1.0.6.0 |
| Bus and system | `intelpmc` | 1.0.0.0 |
| Bus and system | `inteltcss` | 1.0.0.0 |
| Bus and system | `iaLPSS2_SPI` | 30.100.1633.03 |
| Bus and system | `iaLPSS2_UART2` | 5.123.1.1023 |
| Bus and system | `dptf_acpi` | 8.6.10401.9906 |
| Input and cameras | `crostouchpad-synaptics` | 4.1 |
| Input and cameras | `crostouchpad-cypress` | 4.1 |
| Input and cameras | `crostouchpad-cypress-smbus` | 4.1 |
| Input and cameras | `crostouchpad-atmel` | 4.1 |
| Input and cameras | `crostouchpad-elan` | 4.1 |
| Input and cameras | `crosfingerprint` | 1.0.0.0 |
| Input and cameras | `ov5675` | 63.22000.0.13186 |
| Input and cameras | `iaisp64_46xx_ADL` | 63.22000.10.18461 |

1. `nau88l25rvp` and `nau8825` share the same hardware ID, `ACPI\10508825`; the CoolStar build is used by default
2. `max98390` offers a four-channel left/right speaker-swapped version; the driver uses a non-official WHQL signature and can be selected for installation starting with 27.01




## Build

Use [Inno Setup 6](https://jrsoftware.org/isinfo.php) to build the installer.

```bat
:: optional, verifies that the payload has no missing pieces
powershell -ExecutionPolicy Bypass -File scripts\preflight.ps1

ISCC.exe installer\Install.iss
ISCC.exe /DMyAppVersion=27.01.01 installer\Install.iss
```


## Licence

This project is distributed under the [MIT licence](LICENSE).

The driver binaries belong to their vendors and are not covered by MIT:

| Component | Licence |
|---|---|
| CoolStar audio drivers | Commercial, per machine |
| `src/ssm4567` | `src/ssm4567/LICENSE.txt` |
| `tools/dpinst/dpinst.exe` | Microsoft, redistributed with the WDK |
| ChromeOS EC, touchpad, camera, DPTF drivers | Respective vendors |

MIT covers only what this repository adds. It does not alter the licence of anything listed above.

This project is not affiliated with Google, CoolStar or any hardware vendor.
