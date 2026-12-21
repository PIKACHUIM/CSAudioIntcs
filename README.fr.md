<div align="center">

# Pack de pilotes Windows pour ChromeBook/Box

Collection de packs de pilotes pour Chromebook/box, couvrant des dizaines de périphériques Chrome peu courants

![platform](docs/badges/platform.svg) ![drivers](docs/badges/drivers.svg) ![installer](docs/badges/installer.svg) ![license](docs/badges/license.svg)

[Télécharger les pilotes](../../releases) · [Liste des pilotes](docs/DRIVERS.md) · [Historique des correctifs](docs/PATCH-ANALYSIS.md) · [Écarts de versions](docs/UPSTREAM.md) · [Licence](LICENSE)

[简体中文](README.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · [한국어](README.ko.md) · [**Français**](README.fr.md) · [日本語](README.ja.md)

[Deutsch](README.de.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md) · [Русский](README.ru.md) · [العربية](README.ar.md)

</div>

---

## Présentation

Pack de pilotes pour ChromeBook / ChromeBox : 40 pilotes, 178 identifiants matériels pris en charge.

Le projet est adapté à chaque appareil et inclut des pilotes de configuration matérielle dédiés, notamment pour l'audio.

| Élément | Détail |
|---|---|
| Pilotes | 40, prenant en charge 178 identifiants matériels |
| Périphériques | Contrôleurs audio, codecs, amplificateurs, pavés tactiles, écrans tactiles, lecteur d'empreintes, caméras, bus EC, DPTF |
| Plateformes | Intel Skylake à Alder Lake, AMD Rembrandt / Phoenix |
| Fichiers | `INF` + `SYS` + `CAT` bruts, sans archives ni programmes d'installation auto-extractibles |
| Outils | Microsoft DPInst 2.1, Inno Setup 6 |

## Configuration requise
1. Windows 10 X64 1607 ou version ultérieure
2. Windows 11 avec la mise à jour de juillet 2026 ou ultérieure : désactiver la « stratégie de certificat croisé pour l'intégrité du code » :
    ```pwsh
    CiTool.exe --remove-policy "{8F9CB695-5D48-48D6-A329-7202B44607E3}"
    ```


Les conditions suivantes ne sont **pas nécessaires** :
  1. **Pas besoin** de désactiver Secure Boot
  2. **Pas besoin** d'activer le mode test
  3. **Pas besoin** de désactiver la « liste de blocage des pilotes vulnérables de Microsoft »

## Avertissements
1. Installer Windows sur un Chromebook présente un risque de brique
2. Ces pilotes n'ont pas été suffisamment testés ; utilisez-les à vos risques et périls


## Installation

1. Téléchargez `ChromeBook-Windows-Driver-<version>-x64.exe` depuis [Releases](../../releases)
2. Cliquez avec le bouton droit, exécutez en tant qu'administrateur, puis redémarrez après l'installation

## Déroulement de l'installation

1. Le programme d'installation importe d'abord les racines de signature, et complète les CA intégrées à Windows
2. Il importe le certificat de test et la racine CA croisée approuvée utilisés pour signer les pilotes
3. Il appelle DPInst dans l'ordre ; les pilotes déjà installés dans la même version sont ignorés

Prise en charge x64 uniquement. Aucun pack n'existe pour Windows a64 ou x32.

## Structure du projet

```
.
├── drivers/             pilotes eux-mêmes, classés en audio codec amp bus input camera system
├── installer/           Install.iss (script de packaging), payload.list (ordre d'installation)
├── scripts/             preflight, installation, désinstallation, import des racines
├── certs/               programme d'installation de la racine de signature
├── reference/originals/ paquets officiels CoolStar d'origine, pour comparaison
├── src/ssm4567/         code source du pilote d'amplificateur SSM4567
├── tools/               DPInst, génération de documentation, comparaison binaire
└── docs/                liste des pilotes, historique des correctifs, état des signatures, écarts de versions
```

## Liste des pilotes

| Catégorie | Pilote | Version |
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
| Amplificateurs | `max98357a` | 1.0.3.0 |
| Amplificateurs | `max98390` | 1.0.2.0 |
| Amplificateurs | `opengmaxcodec` | 1.0.1.0 |
| Amplificateurs | `rt1011` | 1.0.1.0 |
| Amplificateurs | `rt1015` | 1.0.2.0 |
| Amplificateurs | `rt1019` | 1.0.0.0 |
| Bus et système | `acpbus` | 1.0.0.0 |
| Bus et système | `cbtable` | 1.0.1.0 |
| Bus et système | `crosecbus` | 2.1.0.0 |
| Bus et système | `croseci2c` | 1.0.2.0 |
| Bus et système | `crosectypec` | 1.0.1.0 |
| Bus et système | `sklhdaudbus` | 1.0.6.0 |
| Bus et système | `intelpmc` | 1.0.0.0 |
| Bus et système | `inteltcss` | 1.0.0.0 |
| Bus et système | `iaLPSS2_SPI` | 30.100.1633.03 |
| Bus et système | `iaLPSS2_UART2` | 5.123.1.1023 |
| Bus et système | `dptf_acpi` | 8.6.10401.9906 |
| Entrée et caméras | `crostouchpad-synaptics` | 4.1 |
| Entrée et caméras | `crostouchpad-cypress` | 4.1 |
| Entrée et caméras | `crostouchpad-cypress-smbus` | 4.1 |
| Entrée et caméras | `crostouchpad-atmel` | 4.1 |
| Entrée et caméras | `crostouchpad-elan` | 4.1 |
| Entrée et caméras | `crosfingerprint` | 1.0.0.0 |
| Entrée et caméras | `ov5675` | 63.22000.0.13186 |
| Entrée et caméras | `iaisp64_46xx_ADL` | 63.22000.10.18461 |

1. `nau88l25rvp` et `nau8825` partagent le même identifiant matériel `ACPI\10508825` ; la version CoolStar est utilisée par défaut.
2. `max98390` propose une version quatre canaux avec inversion des haut-parleurs gauche/droite ; ce pilote utilise une signature WHQL non officielle et peut être sélectionné pour l'installation à partir de la version 27.01.




## Compilation

Utilisez [Inno Setup 6](https://jrsoftware.org/isinfo.php) pour compiler le programme d'installation.

```bat
:: facultatif, vérifie qu'aucun fichier du payload n'est manquant
powershell -ExecutionPolicy Bypass -File scripts\preflight.ps1

ISCC.exe installer\Install.iss
ISCC.exe /DMyAppVersion=27.01.01 installer\Install.iss
```


## Licence

Ce projet est distribué sous [licence MIT](LICENSE).

Les binaires des pilotes appartiennent à leurs fabricants respectifs et ne relèvent pas de la licence MIT :

| Composant | Licence |
|---|---|
| Pilotes audio CoolStar | Licence commerciale, par machine |
| `src/ssm4567` | `src/ssm4567/LICENSE.txt` |
| `tools/dpinst/dpinst.exe` | Microsoft, distribué avec le WDK |
| ChromeOS EC, pavés tactiles, caméras, DPTF, etc. | Fabricants respectifs |

MIT ne couvre que les ajouts propres à ce dépôt et ne modifie pas le régime de licence des composants ci-dessus.

Ce dépôt n'est affilié ni à Google, ni à CoolStar, ni à aucun fabricant de matériel.
