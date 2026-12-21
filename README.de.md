<div align="center">

# Windows-Treiberpaket für ChromeBook/Box

Sammlung von Treiberpaketen für Chromebooks/boxes mit Dutzenden seltener Chrome-Gerätetreibern

![platform](docs/badges/platform.svg) ![drivers](docs/badges/drivers.svg) ![installer](docs/badges/installer.svg) ![license](docs/badges/license.svg)

[Herunterladen](../../releases) · [Treiberliste](docs/DRIVERS.md) · [Patch-Protokoll](docs/PATCH-ANALYSIS.md) · [Versionsunterschiede](docs/UPSTREAM.md) · [Lizenz](LICENSE)

[简体中文](README.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · [한국어](README.ko.md) · [Français](README.fr.md) · [日本語](README.ja.md)

[**Deutsch**](README.de.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md) · [Русский](README.ru.md) · [العربية](README.ar.md)

</div>

---

## Überblick

Treiberpaket für ChromeBook / ChromeBox mit 40 Treibern und Unterstützung für 178 Hardware-IDs.

Das Projekt ist für verschiedene Geräte angepasst und enthält spezielle Konfigurationstreiber, unter anderem für Audio.

| Punkt | Inhalt |
|---|---|
| Treiber | 40, Unterstützung für 178 Hardware-IDs |
| Geräte | Audiocontroller, Codecs, Verstärker, Touchpads, Touchscreens, Fingerabdrucksensor, Kameras, EC-Bus, DPTF |
| Plattformen | Intel Skylake bis Alder Lake, AMD Rembrandt / Phoenix |
| Dateien | Reine `INF` + `SYS` + `CAT`, keine Archive oder selbstentpackenden Installer |
| Werkzeuge | Microsoft DPInst 2.1, Inno Setup 6 |

## Systemanforderungen
1. Windows 10 X64 1607 oder neuer
2. Windows 11 mit Update ab Juli 2026: Richtlinie „Kreuzzertifikat für Codeintegritäts-Ausnahmen“ deaktivieren:
    ```pwsh
    CiTool.exe --remove-policy "{8F9CB695-5D48-48D6-A329-7202B44607E3}"
    ```


Folgende Bedingungen sind **nicht erforderlich**:
  1. Secure Boot **muss nicht** deaktiviert werden
  2. Testmodus **muss nicht** aktiviert werden
  3. Die „Blockliste für anfällige Microsoft-Treiber“ **muss nicht** deaktiviert werden

## Risikohinweis
1. Die Installation von Windows auf einem Chromebook kann es unbrauchbar machen (Bricking)
2. Diese Treiber wurden nicht ausreichend getestet; Nutzung auf eigene Gefahr


## Installation

1. Laden Sie `ChromeBook-Windows-Driver-<Version>-x64.exe` unter [Releases](../../releases) herunter
2. Führen Sie die Datei per Rechtsklick als Administrator aus und starten Sie das Gerät nach der Installation neu

## Installationsablauf

1. Der Installer importiert zuerst die Signaturstämme und ergänzt dabei die in Windows integrierten CAs
2. Er importiert das Testzertifikat und die vertrauenswürdige Kreuz-CA-Wurzel zur Signierung der Treiber
3. Er ruft DPInst nacheinander auf und überspringt Treiber, deren gleiche Version bereits installiert ist

Nur x64. Für a64- und x32-Windows gibt es kein Treiberpaket.

## Projektstruktur

```
.
├── drivers/             die Treiber selbst, sortiert nach audio codec amp bus input camera system
├── installer/           Install.iss (Packaging-Skript), payload.list (Installationsreihenfolge)
├── scripts/             preflight, Installation, Deinstallation, Stammzertifikate importieren
├── certs/               Installer für Signaturstammzertifikate
├── reference/originals/ unveränderte offizielle CoolStar-Pakete als Vergleichsbasis
├── src/ssm4567/         Quellcode des SSM4567-Verstärkertreibers
├── tools/               DPInst, Dokumentgenerator, Binärvergleich
└── docs/                Treiberliste, Patch-Protokoll, Signaturstatus, Versionsunterschiede
```

## Treiberliste

| Kategorie | Treiber | Version |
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
| Verstärker | `max98357a` | 1.0.3.0 |
| Verstärker | `max98390` | 1.0.2.0 |
| Verstärker | `opengmaxcodec` | 1.0.1.0 |
| Verstärker | `rt1011` | 1.0.1.0 |
| Verstärker | `rt1015` | 1.0.2.0 |
| Verstärker | `rt1019` | 1.0.0.0 |
| Bus und System | `acpbus` | 1.0.0.0 |
| Bus und System | `cbtable` | 1.0.1.0 |
| Bus und System | `crosecbus` | 2.1.0.0 |
| Bus und System | `croseci2c` | 1.0.2.0 |
| Bus und System | `crosectypec` | 1.0.1.0 |
| Bus und System | `sklhdaudbus` | 1.0.6.0 |
| Bus und System | `intelpmc` | 1.0.0.0 |
| Bus und System | `inteltcss` | 1.0.0.0 |
| Bus und System | `iaLPSS2_SPI` | 30.100.1633.03 |
| Bus und System | `iaLPSS2_UART2` | 5.123.1.1023 |
| Bus und System | `dptf_acpi` | 8.6.10401.9906 |
| Eingabe und Kameras | `crostouchpad-synaptics` | 4.1 |
| Eingabe und Kameras | `crostouchpad-cypress` | 4.1 |
| Eingabe und Kameras | `crostouchpad-cypress-smbus` | 4.1 |
| Eingabe und Kameras | `crostouchpad-atmel` | 4.1 |
| Eingabe und Kameras | `crostouchpad-elan` | 4.1 |
| Eingabe und Kameras | `crosfingerprint` | 1.0.0.0 |
| Eingabe und Kameras | `ov5675` | 63.22000.0.13186 |
| Eingabe und Kameras | `iaisp64_46xx_ADL` | 63.22000.10.18461 |

1. `nau88l25rvp` und `nau8825` verwenden dieselbe Hardware-ID `ACPI\10508825`; standardmäßig wird die CoolStar-Version verwendet.
2. `max98390` bietet eine Version mit vier Kanälen und vertauschten linken/rechten Lautsprechern; dieser Treiber verwendet eine inoffizielle WHQL-Signatur und kann ab Version 27.01 zur Installation ausgewählt werden.




## Build

Erstellen Sie das Installationspaket mit [Inno Setup 6](https://jrsoftware.org/isinfo.php).

```bat
:: optional, prüft, ob im Payload Dateien fehlen
powershell -ExecutionPolicy Bypass -File scripts\preflight.ps1

ISCC.exe installer\Install.iss
ISCC.exe /DMyAppVersion=27.01.01 installer\Install.iss
```


## Open-Source-Lizenz

Dieses Projekt wird unter der [MIT-Lizenz](LICENSE) verteilt.

Die Rechte an den Treiberbinärdateien liegen bei den jeweiligen Herstellern und fallen nicht unter MIT:

| Komponente | Lizenz |
|---|---|
| CoolStar-Audiotreiber | Kommerzielle Lizenz, pro Gerät |
| `src/ssm4567` | `src/ssm4567/LICENSE.txt` |
| `tools/dpinst/dpinst.exe` | Microsoft, mit dem WDK verteilt |
| ChromeOS EC, Touchpads, Kameras, DPTF usw. | Jeweilige Hersteller |

MIT gilt nur für die in diesem Repository hinzugefügten Teile und ändert nichts an den Lizenzen der oben genannten Komponenten.

Dieses Repository steht in keiner Verbindung zu Google, CoolStar oder einem Hardwarehersteller.
