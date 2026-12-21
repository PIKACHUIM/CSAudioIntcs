<div align="center">

# Pacote de drivers Windows para ChromeBook/Box

Coleção de pacotes de drivers para Chromebook/box, com dezenas de drivers de dispositivos Chrome pouco comuns

![platform](docs/badges/platform.svg) ![drivers](docs/badges/drivers.svg) ![installer](docs/badges/installer.svg) ![license](docs/badges/license.svg)

[Baixar drivers](../../releases) · [Lista de drivers](docs/DRIVERS.md) · [Registro de patches](docs/PATCH-ANALYSIS.md) · [Diferenças de versão](docs/UPSTREAM.md) · [Licença](LICENSE)

[简体中文](README.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · [한국어](README.ko.md) · [Français](README.fr.md) · [日本語](README.ja.md)

[Deutsch](README.de.md) · [Español](README.es.md) · [**Português**](README.pt.md) · [Italiano](README.it.md) · [Русский](README.ru.md) · [العربية](README.ar.md)

</div>

---

## Visão geral

Pacote de drivers para ChromeBook / ChromeBox com 40 drivers e suporte a 178 IDs de hardware.

O projeto é adaptado para diferentes dispositivos e inclui drivers de configuração de hardware específicos, como áudio.

| Item | Conteúdo |
|---|---|
| Drivers | 40, com suporte a 178 IDs de hardware |
| Dispositivos | Controladores de áudio, codecs, amplificadores, touchpads, telas sensíveis ao toque, impressão digital, câmeras, barramento EC, DPTF |
| Plataformas | Intel Skylake a Alder Lake, AMD Rembrandt / Phoenix |
| Arquivos | `INF` + `SYS` + `CAT` sem compactação, sem arquivos compactados nem instaladores autoextraíveis |
| Ferramentas | Microsoft DPInst 2.1, Inno Setup 6 |

## Requisitos de ambiente
1. Windows 10 X64 1607 ou superior
2. Windows 11 com a atualização de julho de 2026 ou posterior: é necessário desativar a "política de certificado cruzado de integridade de código":
    ```pwsh
    CiTool.exe --remove-policy "{8F9CB695-5D48-48D6-A329-7202B44607E3}"
    ```


As condições a seguir **não são necessárias**:
  1. **Não é necessário** desativar o SecureBoot
  2. **Não é necessário** ativar o modo de teste
  3. **Não é necessário** desativar a "lista de bloqueio de drivers vulneráveis da Microsoft"

## Avisos de risco
1. Instalar o Windows em um Chromebook pode inutilizá-lo permanentemente (brick)
2. Estes drivers não foram suficientemente testados; use por sua conta e risco


## Forma de instalação

1. Baixe `ChromeBook-Windows-Driver-<versão>-x64.exe` em [Releases](../../releases)
2. Clique com o botão direito, execute como administrador e reinicie após a instalação

## Processo de instalação

1. O instalador primeiro importa as raízes de assinatura, incluindo a complementação das CAs internas do Windows
2. Importa o certificado de teste e a raiz CA cruzada confiável usados para assinar os drivers
3. Chama o DPInst em ordem; se um driver da mesma versão já estiver instalado, ele é ignorado

Somente x64. Não há pacotes de drivers para Windows a64 e x32.

## Estrutura do projeto

```
.
├── drivers/             os próprios drivers, classificados em audio codec amp bus input camera system
├── installer/           Install.iss (script de empacotamento), payload.list (ordem de instalação)
├── scripts/             preflight, instalação, desinstalação, importação de raízes
├── certs/               instalador da raiz de assinatura
├── reference/originals/ pacotes oficiais originais da CoolStar, para comparação
├── src/ssm4567/         código-fonte do driver do amplificador SSM4567
├── tools/               DPInst, gerador de documentação, comparação binária
└── docs/                lista de drivers, registro de patches, estado das assinaturas, diferenças de versão
```

## Lista de drivers

| Categoria | Driver | Versão |
|---|---|---|
| Áudio | `csaudiosof4skl` | 1.0.6.0 |
| Áudio | `csaudiointcsof` | 1.0.5.1 |
| Áudio | `csaudioamdsof` | 1.0.1.0 |
| Áudio | `ssm4567` | 1.0.2.0 |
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
| Amplificadores | `max98357a` | 1.0.3.0 |
| Amplificadores | `max98390` | 1.0.2.0 |
| Amplificadores | `opengmaxcodec` | 1.0.1.0 |
| Amplificadores | `rt1011` | 1.0.1.0 |
| Amplificadores | `rt1015` | 1.0.2.0 |
| Amplificadores | `rt1019` | 1.0.0.0 |
| Barramento e sistema | `acpbus` | 1.0.0.0 |
| Barramento e sistema | `cbtable` | 1.0.1.0 |
| Barramento e sistema | `crosecbus` | 2.1.0.0 |
| Barramento e sistema | `croseci2c` | 1.0.2.0 |
| Barramento e sistema | `crosectypec` | 1.0.1.0 |
| Barramento e sistema | `sklhdaudbus` | 1.0.6.0 |
| Barramento e sistema | `intelpmc` | 1.0.0.0 |
| Barramento e sistema | `inteltcss` | 1.0.0.0 |
| Barramento e sistema | `iaLPSS2_SPI` | 30.100.1633.03 |
| Barramento e sistema | `iaLPSS2_UART2` | 5.123.1.1023 |
| Barramento e sistema | `dptf_acpi` | 8.6.10401.9906 |
| Entrada e câmeras | `crostouchpad-synaptics` | 4.1 |
| Entrada e câmeras | `crostouchpad-cypress` | 4.1 |
| Entrada e câmeras | `crostouchpad-cypress-smbus` | 4.1 |
| Entrada e câmeras | `crostouchpad-atmel` | 4.1 |
| Entrada e câmeras | `crostouchpad-elan` | 4.1 |
| Entrada e câmeras | `crosfingerprint` | 1.0.0.0 |
| Entrada e câmeras | `ov5675` | 63.22000.0.13186 |
| Entrada e câmeras | `iaisp64_46xx_ADL` | 63.22000.10.18461 |

1. `nau88l25rvp` e `nau8825` usam o mesmo ID de hardware `ACPI\10508825`; por padrão, será usada a versão CoolStar.
2. `max98390` oferece uma versão de quatro canais com alto-falantes esquerdo/direito invertidos; este driver usa uma assinatura WHQL não oficial e pode ser selecionado para instalação a partir da versão 27.01.




## Compilação

Use o [Inno Setup 6](https://jrsoftware.org/isinfo.php) para compilar o instalador.

```bat
:: opcional, verifica se há arquivos ausentes no payload
powershell -ExecutionPolicy Bypass -File scripts\preflight.ps1

ISCC.exe installer\Install.iss
ISCC.exe /DMyAppVersion=27.01.01 installer\Install.iss
```


## Licença de código aberto

Este projeto é distribuído sob a [licença MIT](LICENSE).

Os binários dos drivers pertencem aos respectivos fabricantes e não estão cobertos pela MIT:

| Componente | Licença |
|---|---|
| Drivers de áudio CoolStar | Licença comercial, por máquina |
| `src/ssm4567` | `src/ssm4567/LICENSE.txt` |
| `tools/dpinst/dpinst.exe` | Microsoft, distribuído com o WDK |
| ChromeOS EC, touchpads, câmeras, DPTF etc. | Respectivos fabricantes |

A MIT cobre apenas as partes adicionadas neste repositório e não altera o status de licença dos componentes acima.

Este repositório não tem afiliação com Google, CoolStar ou qualquer fabricante de hardware.
