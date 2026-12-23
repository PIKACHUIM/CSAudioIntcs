<div align="center">

# ChromeBook/Box Windows 专用驱动包

Chromebook/box 专用驱动包合集，包括数十种不常见的Chrome设备驱动

![platform](docs/badges/platform.svg) ![drivers](docs/badges/drivers.svg) ![installer](docs/badges/installer.svg) ![license](docs/badges/license.svg)

[下载驱动](../../releases) · [驱动清单](docs/DRIVERS.md) · [修补记录](docs/PATCH-ANALYSIS.md) · [版本差异](docs/UPSTREAM.md) · [许可证](LICENSE)

[**简体中文**](README.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · [한국어](README.ko.md) · [Français](README.fr.md) · [日本語](README.ja.md)

[Deutsch](README.de.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md) · [Русский](README.ru.md) · [العربية](README.ar.md)

</div>

---

## 项目简介

ChromeBook / ChromeBox 专用驱动包，包括40个驱动，支持178个硬件

本项目针对不同设备做了兼容适配，并支持了音频等专属硬件设置驱动

| 项 | 内容 |
|---|---|
| 驱动 | 40 个，支持硬件 178 个|
| 设备 | 音频控制器、codec、功放、触摸板、触摸屏、指纹、摄像头、EC 总线、DPTF |
| 平台 | Intel Skylake 到 Alder Lake，AMD Rembrandt / Phoenix |
| 文件 | 裸 `INF` + `SYS` + `CAT`，没有压缩包和自解压安装器 |
| 工具 | Microsoft DPInst 2.1、Inno Setup 6 |

## 环境需求
1. Windows 10 X64 1607 及以上版本
2. Windows 11 >= 26年7月更新，需关闭"代码完整性异常策略的交叉证书":
    ```pwsh
    CiTool.exe --remove-policy "{8F9CB695-5D48-48D6-A329-7202B44607E3}"
    ```


以下条件是**不必要**的：
  1. **无需关闭**SecureBoot
  2. **无需开启**测试模式
  3. **无需关闭**"Microsoft 易受攻击的驱动程序阻止列表"

## 风险提示
1. Chromebook 安装 Windows 有变砖风险
2. 本驱动未经充分的测试，使用风险自担


## 安装方式

1. 在 [Releases](../../releases) 下载 `ChromeBook-Windows-Driver-<版本>-x64.exe`
2. 右键以管理员身份运行，安装完成后重启

## 安装过程

1. 安装程序会先导签名根，包括补全Windows系统内置CA
2. 导入测试证书和受信任交叉CA根证书，用于签名驱动
3. 按顺序逐个调 DPInst，同版本的驱动已经装过就跳过

### 安装选项

安装向导顺序：**驱动版本 → 选择组件**。

**第 1 页：驱动版本**

- `驱动方案（单选，默认 CoolStar 1.0.6）`
  - `新版：CoolStar 1.0.6（2026-03-05）`
  - `旧版：CoolStar 1.0.5（2024-05-05）`
  - `Chromebook SOF Audio（Gemini Lake）`
  - `Jinlon Windows Audio（Comet Lake）`
  - `Intel SOF Windows（Alder Lake-N，实验性）`
- `是否反转左右声道（仅 MAX98390）`：正常声道（默认）/ 反转左右声道；选择第三方方案时自动禁用并保持正常声道。
- `清洁安装`（默认不勾选）：先静默运行官方 CoolStar 1.0.5-1 安装器单纯重置声卡/音频端点（不会修复耳机自动切换）；完成后需重启生效。

**第 2 页：选择组件（按所选方案动态显示，每个驱动包独立勾选并标注版本）**

- `音频控制器`：`csaudiointcsof (v1.0.5.1)`、`csaudioamdsof (v1.0.1.0)`、`csaudiosof4skl (v1.0.6.0)`（旧版方案显示 `csaudiosstavs (v1.0.4.0)`）
- `功放`：`max98390 (v1.0.2.0 / 反转 v1.0.2.1；旧版 v1.0.1.0 / 反转 v1.0.1.1)`、`max98357a (v1.0.3.0)`、`opengmaxcodec (v1.0.1.0)`、`rt1011 (v1.0.1.0)`、`rt1015 (v1.0.2.0 / 旧版 v1.0.1.0)`、`rt1019 (v1.0.0.0)`、`ssm4567 (v1.0.2.0 / 旧版 v1.0.1)`
- `总线驱动`、`音频 Codec`、`输入设备`、`摄像头`、`系统`：每项后面同样显示当前方案对应的版本号。
- 选择第三方开源方案时：`csaudiointcsof`、`csaudiosof4skl`、`sklhdaudbus`、`max98357a`、`max98390`（以及 `cbsof` 对应 `da7219`、`jinlon` 对应 `rt5682`）不会显示，自然也无法选择反转；其他不冲突驱动继续显示并可按需勾选。

**安装前/后行为**

- 安装前自动检测当前系统是否已安装驱动；如果检测到已安装驱动（`csaudiointcsof.sys`、`max98390.sys` 或 DriverStore 中残留的新旧/反转/旧版/开源包），先全部卸载当前已安装的托管驱动包，再安装本次勾选的驱动。
- 安装完成后提示“必须重新启动计算机才能完成安装”，默认选中“否，稍后重启计算机”；驱动更新和清洁安装都需要重启后生效。

#### 驱动安装互斥关系

- `驱动方案` 五选一：CoolStar 1.0.6、CoolStar 1.0.5、三个第三方开源音频栈；同一时刻只有一个音频方案。
- `max98390` 正常 / 反转（第一页选择）：`1.0.2.0`、`1.0.2.1`、`1.0.1.0`、`1.0.1.1` 四种变体互斥；官方 `1.0.2.0` / `1.0.1.0` 无反转版，`1.0.2.1` / `1.0.1.1` 是自签 UID 反转版；未勾选 max98390 时自动恢复正常声道。
- 第三方开源方案与 CoolStar 音频驱动互斥：上一页选择后，组件页隐藏对应冲突驱动，安装时也会卸载这些冲突包；输入设备、摄像头、系统等非冲突驱动照常安装。

只支持 x64，a64 和 x32 Windows 没有对应的驱动包。

### Redrix / MAX98390 四扬声器说明

- 官方 1.0.5-1 + `max98390 1.0.2.0` 的正确组合是**默认 2 声道拓扑**，不需要也不写入 `sof_enable4ch.txt` 或 `TopologyOverride\speaker-tplg`。
- 1.0.5.1 的 `csaudiointcsof` 在 ACPI `HDAS._DSD` 的 `speaker-tplg=max98360a` 下把 SSP1 配置成 2 槽 32-bit I2S；`max98390 1.0.2.0` 把 4 颗功放都映射到这两个立体声槽（`PCM_CH_SRC_1 (0x2021) = (UID+1)&1`），四颗喇叭都有声音。
- 之前安装包强制开启的 4 通道 TDM（`sof_enable4ch.txt` + `speaker-tplg=max98390`，6.144 MHz / 4 槽）在官方 `1.0.2.0` 和测试补丁 `1.0.2.3` 下都是无声的，已从安装包移除；安装/卸载脚本会清理这两个旧开关。
- 旧版 `1.0.4` 配套的 `max98390 1.0.1.0` 写的是 `0x2021 = UID&3`，只有 UID0/1 取到 RX 槽 0/1（仅低音响、左右相反）；`1.0.2.0` 的 `(UID+1)&1` 才修复了四扬声器映射。
- 如果这台机器的 BIOS 已经改过 ACPI UID（例如 Redrix 改成了 1/0/3/2），会与反转驱动叠加抵消；这种情况下请选择“正常声道”。

## 项目结构

```
.
├── drivers/             驱动本体，按 audio codec amp bus input camera system 分类
├── installer/           Install.iss（打包脚本）、payload.list（安装顺序）
├── scripts/             preflight、安装、卸载、导根证书
├── certs/               签名根安装器
├── reference/originals/ CoolStar 官方原包，用来做差异比对
├── src/ssm4567/         SSM4567 功放驱动源码
├── third_party/opensource-audio/ 开源音频驱动源码快照（AVS / SOF / CML / ADL-N，不进入默认 payload）
├── tools/               DPInst、文档生成、二进制比对
└── docs/                驱动清单、修补记录、签名状态、版本差异
```

## 驱动清单

| 分类 | 驱动 | 版本 |
|---|---|---|
| 音频 | `csaudiosof4skl` | 1.0.6.0 |
| 音频 | `csaudiointcsof` | 1.0.5.1 |
| 音频 | `csaudioamdsof` | 1.0.1.0 |
| 音频 | `ssm4567` | 1.0.2.0 |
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
| 功放 | `max98357a` | 1.0.3.0 |
| 功放 | `max98390` | 1.0.2.0 |
| 功放 | `opengmaxcodec` | 1.0.1.0 |
| 功放 | `rt1011` | 1.0.1.0 |
| 功放 | `rt1015` | 1.0.2.0 |
| 功放 | `rt1019` | 1.0.0.0 |
| 总线与系统 | `acpbus` | 1.0.0.0 |
| 总线与系统 | `cbtable` | 1.0.1.0 |
| 总线与系统 | `crosecbus` | 2.1.0.0 |
| 总线与系统 | `croseci2c` | 1.0.2.0 |
| 总线与系统 | `crosectypec` | 1.0.1.0 |
| 总线与系统 | `sklhdaudbus` | 1.0.6.0 |
| 总线与系统 | `intelpmc` | 1.0.0.0 |
| 总线与系统 | `inteltcss` | 1.0.0.0 |
| 总线与系统 | `iaLPSS2_SPI` | 30.100.1633.03 |
| 总线与系统 | `iaLPSS2_UART2` | 5.123.1.1023 |
| 总线与系统 | `dptf_acpi` | 8.6.10401.9906 |
| 输入与摄像头 | `crostouchpad-synaptics` | 4.1 |
| 输入与摄像头 | `crostouchpad-cypress` | 4.1 |
| 输入与摄像头 | `crostouchpad-cypress-smbus` | 4.1 |
| 输入与摄像头 | `crostouchpad-atmel` | 4.1 |
| 输入与摄像头 | `crostouchpad-elan` | 4.1 |
| 输入与摄像头 | `crosfingerprint` | 1.0.0.0 |
| 输入与摄像头 | `ov5675` | 63.22000.0.13186 |
| 输入与摄像头 | `iaisp64_46xx_ADL` | 63.22000.10.18461 |

1. `nau88l25rvp` 和 `nau8825` 使用同一个硬件 ID `ACPI\10508825`，默认安装 CoolStar `nau8825`（不再提供选项）
2. `max98390` 默认安装官方 `1.0.2.0`（WHQL）；“反转左右声道”选项使用 `drivers\amp\max98390-swap-1.0.2.1`（新版，已签名）或 `drivers\amp\max98390-swap`（旧版 `1.0.1.1`）
3. 安装界面第一页按分类列出所有驱动包（分组可展开逐项勾选，SOF 声卡归入音频控制器、MAX98390 归入功放）；第二页合并为“驱动方案（CoolStar 新版/旧版/第三方开源）”单选、是否反转左右声道（未勾选 MAX98390 时禁用）和清洁安装；不再单独提供 Codec、4 通道拓扑选项



## 开源音频驱动

`third_party/opensource-audio/` 集成了以下开源 Chromebook 音频驱动项目的源码快照（详见
[`third_party/opensource-audio/README.md`](third_party/opensource-audio/README.md)）。
其中 `chromebook-sof-audio`、`jinlon-windows-audio`、`intel-sof-windows` 的驱动包已用本项目证书重签，
并在安装程序的“驱动版本”选项中作为**可选项**提供；默认仍选择 CoolStar 当前方案。
选择开源栈时安装脚本会自动跳过并卸载与之冲突的 CoolStar 驱动（总线/codec/功放/音频控制器），
切回默认时会先移除开源驱动；`avs-openaudio` 与 `lenovo-14e-sof-windows` 目前仅保留源码，尚未打入安装包。

| 项目 | 平台 / 机型 | 方案 | 许可证 | 状态 |
|---|---|---|---|---|
| `avs-openaudio` | Skylake / Kaby Lake / Apollo Lake；Asus C434 / C523N | Linux AVS 移植（PortCls/WaveRT），需自备 linux-firmware AVS 固件/topology | GPL-2.0-only | 外放、耳机/麦克风可用；不支持 Gemini Lake 及更新平台；仅源码 |
| `chromebook-sof-audio` | Gemini Lake Octopus + DA7219 + MAX98357A（bobba/dorp/fleex 等） | `cbsof.sys`，SOF 2.2 + WaveRT | MIT（含 BSD-3 / Apache-2.0 / MS-PL / Intel 固件许可） | v0.6.6，外放/耳机/麦克风可用；安装包可选 |
| `jinlon-windows-audio` | Comet Lake Hatch + RT5682 + MAX98357A（jinlon 及 5 个实验机型） | `jinlonaudio.sys`，SOF 2.2 + APO | MIT（含 MS-PL / BSD-3 / Apache-2.0 / SOF 固件许可） | v1.4.0，jinlon 实机可用；安装包可选 |
| `intel-sof-windows` | Alder Lake-N N100 + RT5682（Lenovo 14e Gen 3） | 实验性 SOF/ACX 主机驱动 | GPL-2.0-only | 实验性 v0.1.0-rc.2（sofplay + sofamp）；安装包可选 |
| `lenovo-14e-sof-windows` | 同上（Pujjoteen） | 实验性驱动 + 扬声器 DSP / APO | 驱动 GPL-2.0-only；DSP/APO MIT | v0.3.1，仅 APO 效果包；仅源码 |

以上项目均不支持 Redrix / MAX98390 四通道；Redrix 四通道仍使用 `csaudiointcsof` 1.0.5.1 方案。

## 构建教程

使用 [Inno Setup 6](https://jrsoftware.org/isinfo.php) 构建安装包。

```bat
:: 可选，检查 payload 有没有缺文件
powershell -ExecutionPolicy Bypass -File scripts\preflight.ps1

ISCC.exe installer\Install.iss
ISCC.exe /DMyAppVersion=27.01.01 installer\Install.iss
```


## 开源许可

本项目基于[MIT 许可](LICENSE)分发。

驱动二进制的版权归各原厂，不在 MIT 范围内：

| 组件 | 授权 |
|---|---|
| CoolStar 音频驱动 | 商业授权，按机器计费 |
| `src/ssm4567` | `src/ssm4567/LICENSE.txt` |
| `third_party/opensource-audio/*` | 各子目录的 `LICENSE*`（GPL-2.0 / MIT / Apache-2.0 / BSD-3-Clause / MS-PL） |
| `tools/dpinst/dpinst.exe` | Microsoft，随 WDK 分发 |
| ChromeOS EC、触摸板、摄像头、DPTF 等 | 各自厂商 |

MIT 只覆盖本仓库新增的部分，不变更上面这些组件的授权状态。

本仓库和 Google、CoolStar 以及任何硬件厂商都没有隶属关系。
