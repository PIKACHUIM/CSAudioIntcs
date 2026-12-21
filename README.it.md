<div align="center">

# Pacchetto di driver Windows per ChromeBook/Box

Raccolta di pacchetti di driver per Chromebook/box, con decine di driver per dispositivi Chrome poco comuni

![platform](docs/badges/platform.svg) ![drivers](docs/badges/drivers.svg) ![installer](docs/badges/installer.svg) ![license](docs/badges/license.svg)

[Scarica driver](../../releases) · [Elenco driver](docs/DRIVERS.md) · [Registro patch](docs/PATCH-ANALYSIS.md) · [Differenze di versione](docs/UPSTREAM.md) · [Licenza](LICENSE)

[简体中文](README.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · [한국어](README.ko.md) · [Français](README.fr.md) · [日本語](README.ja.md)

[Deutsch](README.de.md) · [Español](README.es.md) · [Português](README.pt.md) · [**Italiano**](README.it.md) · [Русский](README.ru.md) · [العربية](README.ar.md)

</div>

---

## Panoramica

Pacchetto di driver per ChromeBook / ChromeBox con 40 driver e supporto a 178 ID hardware.

Il progetto è adattato ai diversi dispositivi e include driver di configurazione hardware dedicati, come quelli audio.

| Voce | Contenuto |
|---|---|
| Driver | 40, con supporto a 178 ID hardware |
| Dispositivi | Controller audio, codec, amplificatori, touchpad, touchscreen, impronte digitali, fotocamere, bus EC, DPTF |
| Piattaforme | Intel Skylake fino ad Alder Lake, AMD Rembrandt / Phoenix |
| File | `INF` + `SYS` + `CAT` non compressi, senza archivi né programmi di installazione autoestraenti |
| Strumenti | Microsoft DPInst 2.1, Inno Setup 6 |

## Requisiti di sistema
1. Windows 10 X64 1607 o successivo
2. Windows 11 con aggiornamento di luglio 2026 o successivo: è necessario disattivare il "criterio del certificato incrociato per l'integrità del codice":
    ```pwsh
    CiTool.exe --remove-policy "{8F9CB695-5D48-48D6-A329-7202B44607E3}"
    ```


Le seguenti condizioni **non sono necessarie**:
  1. **Non è necessario** disattivare SecureBoot
  2. **Non è necessario** abilitare la modalità di test
  3. **Non è necessario** disattivare la "lista di blocco dei driver vulnerabili di Microsoft"

## Avvertenze
1. Installare Windows su un Chromebook può renderlo inutilizzabile (brick)
2. Questi driver non sono stati testati a fondo; usali a tuo rischio


## Modalità di installazione

1. Scarica `ChromeBook-Windows-Driver-<versione>-x64.exe` da [Releases](../../releases)
2. Fai clic con il pulsante destro, esegui come amministratore e riavvia al termine dell'installazione

## Processo di installazione

1. Il programma di installazione importa prima le radici di firma, completando anche le CA integrate in Windows
2. Importa il certificato di test e la radice CA incrociata attendibile usati per firmare i driver
3. Chiama DPInst in ordine; i driver della stessa versione già installati vengono saltati

Solo x64. Non esistono pacchetti per Windows a64 e x32.

## Struttura del progetto

```
.
├── drivers/             i driver stessi, suddivisi in audio codec amp bus input camera system
├── installer/           Install.iss (script di pacchettizzazione), payload.list (ordine di installazione)
├── scripts/             preflight, installazione, disinstallazione, importazione radici
├── certs/               programma di installazione delle radici di firma
├── reference/originals/ pacchetti ufficiali originali CoolStar, per il confronto
├── src/ssm4567/         codice sorgente del driver dell'amplificatore SSM4567
├── tools/               DPInst, generatore di documentazione, confronto binario
└── docs/                elenco driver, registro patch, stato delle firme, differenze di versione
```

## Elenco driver

| Categoria | Driver | Versione |
|---|---|---|
| Audio | `csaudiosof4skl` | 1.0.6.0 |
| Audio | `csaudiointcsof` | 1.0.5.1 |
| Audio | `csaudioamdsof` | 1.0.1.0 |
| Audio | `ssm4567` | 1.0.2.0 |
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
| Amplificatori | `max98357a` | 1.0.3.0 |
| Amplificatori | `max98390` | 1.0.2.0 |
| Amplificatori | `opengmaxcodec` | 1.0.1.0 |
| Amplificatori | `rt1011` | 1.0.1.0 |
| Amplificatori | `rt1015` | 1.0.2.0 |
| Amplificatori | `rt1019` | 1.0.0.0 |
| Bus e sistema | `acpbus` | 1.0.0.0 |
| Bus e sistema | `cbtable` | 1.0.1.0 |
| Bus e sistema | `crosecbus` | 2.1.0.0 |
| Bus e sistema | `croseci2c` | 1.0.2.0 |
| Bus e sistema | `crosectypec` | 1.0.1.0 |
| Bus e sistema | `sklhdaudbus` | 1.0.6.0 |
| Bus e sistema | `intelpmc` | 1.0.0.0 |
| Bus e sistema | `inteltcss` | 1.0.0.0 |
| Bus e sistema | `iaLPSS2_SPI` | 30.100.1633.03 |
| Bus e sistema | `iaLPSS2_UART2` | 5.123.1.1023 |
| Bus e sistema | `dptf_acpi` | 8.6.10401.9906 |
| Ingresso e fotocamere | `crostouchpad-synaptics` | 4.1 |
| Ingresso e fotocamere | `crostouchpad-cypress` | 4.1 |
| Ingresso e fotocamere | `crostouchpad-cypress-smbus` | 4.1 |
| Ingresso e fotocamere | `crostouchpad-atmel` | 4.1 |
| Ingresso e fotocamere | `crostouchpad-elan` | 4.1 |
| Ingresso e fotocamere | `crosfingerprint` | 1.0.0.0 |
| Ingresso e fotocamere | `ov5675` | 63.22000.0.13186 |
| Ingresso e fotocamere | `iaisp64_46xx_ADL` | 63.22000.10.18461 |

1. `nau88l25rvp` e `nau8825` condividono lo stesso ID hardware `ACPI\10508825`; per impostazione predefinita viene usata la versione CoolStar.
2. `max98390` offre una versione a quattro canali con altoparlanti sinistro/destro invertiti; questo driver usa una firma WHQL non ufficiale e può essere selezionato per l'installazione dalla versione 27.01.




## Compilazione

Usa [Inno Setup 6](https://jrsoftware.org/isinfo.php) per compilare il pacchetto di installazione.

```bat
:: facoltativo, controlla se mancano file nel payload
powershell -ExecutionPolicy Bypass -File scripts\preflight.ps1

ISCC.exe installer\Install.iss
ISCC.exe /DMyAppVersion=27.01.01 installer\Install.iss
```


## Licenza open source

Questo progetto è distribuito con [licenza MIT](LICENSE).

I binari dei driver appartengono ai rispettivi produttori e non rientrano nella licenza MIT:

| Componente | Licenza |
|---|---|
| Driver audio CoolStar | Licenza commerciale, per macchina |
| `src/ssm4567` | `src/ssm4567/LICENSE.txt` |
| `tools/dpinst/dpinst.exe` | Microsoft, distribuito con il WDK |
| ChromeOS EC, touchpad, fotocamere, DPTF ecc. | Rispettivi produttori |

MIT copre solo le parti aggiunte in questo repository e non modifica lo stato di licenza dei componenti precedenti.

Questo repository non è affiliato a Google, CoolStar o a nessun produttore hardware.
