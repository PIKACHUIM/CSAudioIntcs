<div align="center">

# Paquete de controladores de Windows para ChromeBook/Box

Colección de paquetes de controladores para Chromebook/box, con decenas de controladores para dispositivos Chrome poco comunes

![platform](docs/badges/platform.svg) ![drivers](docs/badges/drivers.svg) ![installer](docs/badges/installer.svg) ![license](docs/badges/license.svg)

[Descargar controladores](../../releases) · [Lista de controladores](docs/DRIVERS.md) · [Registro de parches](docs/PATCH-ANALYSIS.md) · [Diferencias de versión](docs/UPSTREAM.md) · [Licencia](LICENSE)

[简体中文](README.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · [한국어](README.ko.md) · [Français](README.fr.md) · [日本語](README.ja.md)

[Deutsch](README.de.md) · [**Español**](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md) · [Русский](README.ru.md) · [العربية](README.ar.md)

</div>

---

## Descripción general

Paquete de controladores para ChromeBook / ChromeBox con 40 controladores y soporte para 178 identificadores de hardware.

El proyecto está adaptado a distintos dispositivos e incluye controladores de configuración de hardware específicos, como los de audio.

| Elemento | Contenido |
|---|---|
| Controladores | 40, con soporte para 178 identificadores de hardware |
| Dispositivos | Controladores de audio, códecs, amplificadores, paneles táctiles, pantallas táctiles, huellas dactilares, cámaras, bus EC, DPTF |
| Plataformas | Intel Skylake a Alder Lake, AMD Rembrandt / Phoenix |
| Archivos | `INF` + `SYS` + `CAT` sin procesar, sin archivos comprimidos ni instaladores autoextraíbles |
| Herramientas | Microsoft DPInst 2.1, Inno Setup 6 |

## Requisitos del entorno
1. Windows 10 X64 1607 o posterior
2. Windows 11 con la actualización de julio de 2026 o posterior: es necesario desactivar la «directiva de certificado cruzado de integridad de código»:
    ```pwsh
    CiTool.exe --remove-policy "{8F9CB695-5D48-48D6-A329-7202B44607E3}"
    ```


Las siguientes condiciones **no son necesarias**:
  1. **No hace falta** desactivar SecureBoot
  2. **No hace falta** activar el modo de prueba
  3. **No hace falta** desactivar la «lista de bloqueo de controladores vulnerables de Microsoft»

## Advertencias
1. Instalar Windows en un Chromebook conlleva riesgo de dejarlo inservible
2. Estos controladores no se han probado lo suficiente; úselos bajo su propia responsabilidad


## Modo de instalación

1. Descargue `ChromeBook-Windows-Driver-<versión>-x64.exe` desde [Releases](../../releases)
2. Haga clic derecho, ejecútelo como administrador y reinicie tras completar la instalación

## Proceso de instalación

1. El instalador importa primero las raíces de firma, incluyendo la complementación de las CA integradas en Windows
2. Importa el certificado de prueba y la raíz CA cruzada de confianza usados para firmar los controladores
3. Llama a DPInst en orden; si un controlador de la misma versión ya está instalado, se omite

Solo x64. No hay paquetes para Windows a64 ni x32.

## Estructura del proyecto

```
.
├── drivers/             los controladores, clasificados en audio codec amp bus input camera system
├── installer/           Install.iss (script de empaquetado), payload.list (orden de instalación)
├── scripts/             preflight, instalación, desinstalación, importación de raíces
├── certs/               instalador de raíces de firma
├── reference/originals/ paquetes oficiales originales de CoolStar, para comparación
├── src/ssm4567/         código fuente del controlador de amplificador SSM4567
├── tools/               DPInst, generador de documentación, comparación binaria
└── docs/                lista de controladores, registro de parches, estado de firmas, diferencias de versión
```

## Lista de controladores

| Categoría | Controlador | Versión |
|---|---|---|
| Audio | `csaudiosof4skl` | 1.0.6.0 |
| Audio | `csaudiointcsof` | 1.0.5.1 |
| Audio | `csaudioamdsof` | 1.0.1.0 |
| Audio | `ssm4567` | 1.0.2.0 |
| Códecs | `nau8825` | 1.0.1.0 |
| Códecs | `nau88l25rvp` | 17.51.14.673 |
| Códecs | `cs42l42` | 1.0.1.0 |
| Códecs | `da7219` | 1.0.1.0 |
| Códecs | `rt5682` | 1.0.3.0 |
| Códecs | `rt5682s` | 1.0.2.0 |
| Códecs | `rt5650` | 1.0.1.0 |
| Códecs | `rt5514` | 1.0.1.0 |
| Códecs | `rt5663` | 1.0.1.0 |
| Códecs | `croseccodec` | 1.0.1.0 |
| Amplificadores | `max98357a` | 1.0.3.0 |
| Amplificadores | `max98390` | 1.0.2.0 |
| Amplificadores | `opengmaxcodec` | 1.0.1.0 |
| Amplificadores | `rt1011` | 1.0.1.0 |
| Amplificadores | `rt1015` | 1.0.2.0 |
| Amplificadores | `rt1019` | 1.0.0.0 |
| Bus y sistema | `acpbus` | 1.0.0.0 |
| Bus y sistema | `cbtable` | 1.0.1.0 |
| Bus y sistema | `crosecbus` | 2.1.0.0 |
| Bus y sistema | `croseci2c` | 1.0.2.0 |
| Bus y sistema | `crosectypec` | 1.0.1.0 |
| Bus y sistema | `sklhdaudbus` | 1.0.6.0 |
| Bus y sistema | `intelpmc` | 1.0.0.0 |
| Bus y sistema | `inteltcss` | 1.0.0.0 |
| Bus y sistema | `iaLPSS2_SPI` | 30.100.1633.03 |
| Bus y sistema | `iaLPSS2_UART2` | 5.123.1.1023 |
| Bus y sistema | `dptf_acpi` | 8.6.10401.9906 |
| Entrada y cámaras | `crostouchpad-synaptics` | 4.1 |
| Entrada y cámaras | `crostouchpad-cypress` | 4.1 |
| Entrada y cámaras | `crostouchpad-cypress-smbus` | 4.1 |
| Entrada y cámaras | `crostouchpad-atmel` | 4.1 |
| Entrada y cámaras | `crostouchpad-elan` | 4.1 |
| Entrada y cámaras | `crosfingerprint` | 1.0.0.0 |
| Entrada y cámaras | `ov5675` | 63.22000.0.13186 |
| Entrada y cámaras | `iaisp64_46xx_ADL` | 63.22000.10.18461 |

1. `nau88l25rvp` y `nau8825` comparten el mismo identificador de hardware `ACPI\10508825`; de forma predeterminada se usará la versión de CoolStar.
2. `max98390` ofrece una versión de cuatro canales con altavoces izquierdo/derecho invertidos; este controlador usa una firma WHQL no oficial y se puede seleccionar para instalar a partir de la versión 27.01.




## Compilación

Use [Inno Setup 6](https://jrsoftware.org/isinfo.php) para compilar el instalador.

```bat
:: opcional, comprueba si faltan archivos en el payload
powershell -ExecutionPolicy Bypass -File scripts\preflight.ps1

ISCC.exe installer\Install.iss
ISCC.exe /DMyAppVersion=27.01.01 installer\Install.iss
```


## Licencia de código abierto

Este proyecto se distribuye bajo la [licencia MIT](LICENSE).

Los binarios de los controladores pertenecen a sus respectivos fabricantes y no están cubiertos por MIT:

| Componente | Licencia |
|---|---|
| Controladores de audio CoolStar | Licencia comercial, por máquina |
| `src/ssm4567` | `src/ssm4567/LICENSE.txt` |
| `tools/dpinst/dpinst.exe` | Microsoft, distribuido con el WDK |
| ChromeOS EC, paneles táctiles, cámaras, DPTF, etc. | Fabricantes respectivos |

MIT solo cubre las partes añadidas en este repositorio y no modifica el estado de licencia de los componentes anteriores.

Este repositorio no tiene relación con Google, CoolStar ni con ningún fabricante de hardware.
