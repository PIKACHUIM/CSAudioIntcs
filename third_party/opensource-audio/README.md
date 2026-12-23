# 第三方开源音频驱动集成

本目录是下列开源 Chromebook 音频驱动项目的 **源码快照**，用于后续移植、参考和单独构建。
它们各自保留上游的许可证（见各子目录内的 `LICENSE` / `THIRD-PARTY*` 文件），不在本仓库
根目录 MIT 许可的覆盖范围内。

这些驱动均为 **测试签名（test-signed）**，需要开启 Windows 测试模式；且没有一个支持
Alder Lake / Redrix / 4x MAX98390 四通道外放。因此目前 **不并入** `drivers/`、不加入
`installer/payload.list`，避免与默认安装包里的 CoolStar 驱动冲突或破坏“无需测试模式”的
安装流程。

## 已集成项目

> 需要给这些驱动重新签名时，见 [`SIGNING.md`](SIGNING.md)：其中列出了需要签名的 `.sys`/`.dll`/`.cat`，且每个驱动目录都已放置 `make-cat.bat` 用于生成 `.cat`。

| 目录 | 上游项目 | 快照提交（日期） | 最近发布 | 许可证 | 平台 / 机型 | 状态 |
|---|---|---|---|---|---|---|
| `avs-openaudio/` | [0xBlackMonkey/AVS-OpenAudio-Driver-Project](https://github.com/0xBlackMonkey/AVS-OpenAudio-Driver-Project) | `d89462fe`（2026-12-20，main） | v0.2.0 | GPL-2.0-only（含 Linux AVS 移植代码） | Skylake / Kaby Lake / Apollo Lake cAVS 1.5；实测 Asus C434（shyvana）、C523N（babytiger） | 可工作：外放、耳机/耳麦、内置麦克风、休眠唤醒。明确不支持 Gemini Lake 及更新平台。 |
| `chromebook-sof-audio/` | [ferrellsl/Chromebook-SOF-Audio](https://github.com/ferrellsl/Chromebook-SOF-Audio) | `64d96f18`（2026-12-21，main） | v0.6.6 | MIT；附带 BSD-3/Apache-2.0/MS-PL 及 Intel SOF 固件许可（见 `THIRD-PARTY-NOTICES.md`） | Gemini Lake Octopus + DA7219 + MAX98357A：bobba、dorp、fleex、garg、phaser360 等 | 可工作：外放/耳机/麦克风/自动切换；0.6.6 修复 Fleex 睡眠唤醒蓝屏；不支持 RT5682。 |
| `jinlon-windows-audio/` | [M3C-Owx/jinlon-windows-audio](https://github.com/M3C-Owx/jinlon-windows-audio) | `b7d05439`（2026-12-03，main） | v1.4.0 | MIT；附带 MS-PL/BSD-3/Apache-2.0 及 SOF 固件 BSD-3（见 `THIRD_PARTY_LICENSES.md`） | Comet Lake Hatch + RT5682 + MAX98357A：jinlon（HP Elite c1030）已实测；akemi、dragonair、dratini、kindred、kled 为实验机型 | 可工作：外放（内置 B&O EQ+DRC APO）、耳机/耳麦、麦克风降噪、托盘切换；AI 辅助项目。 |
| `intel-sof-windows/` | [chevydan6/intel-sof-windows](https://github.com/chevydan6/intel-sof-windows) | `3c9f24f2`（2026-10-16，master） | v0.1.0-rc.2（`feature/acx-speaker` 分支） | GPL-2.0-only | Alder Lake-N（`8086:54c8`）+ RT5682，Lenovo 14e Chromebook Gen 3 / N100 | 实验性：master 明确“Audio still does not work”，仅完成 DSP 探针/固件加载/IPC3 验证；测试签名。 |
| `lenovo-14e-sof-windows/` | [chevydan6/lenovo-14e-sof-windows](https://github.com/chevydan6/lenovo-14e-sof-windows) | `8084d05a`（2026-10-16，main） | v0.3.1（Speaker DSP APO） | 驱动 GPL-2.0-only；`audio-dsp/` 与 `apo/` MIT | 同上，Lenovo 14e Gen 3 / Pujjoteen（ADL-N） | 实验性：发布包为测试签名扬声器 APO 效果包，仍依赖实验性驱动与后续签名。 |

## 与默认安装包的关系

- `chromebook-sof-audio`、`jinlon-windows-audio`、`intel-sof-windows` 的预编译驱动包（`prebuilt/`）
  已用本项目证书重新签名，并复制到 `drivers/opensource/` 作为安装程序的“开源音频驱动栈”可选组件；
  默认仍选择 CoolStar 当前方案。选择开源栈时会自动卸载并跳过冲突的 CoolStar 驱动，切回默认时会移除开源栈。
- `avs-openaudio` 与 `lenovo-14e-sof-windows` 目前只有源码快照，尚无构建并签名的驱动包，暂未打入安装包。
- 这些项目会与 `drivers/audio/` 下的 CoolStar 音频控制器占用相同的 `CSAUDIO\ADSP` / HDA DSP
  设备，**不能与 `csaudiointcsof` / `csaudiosof4skl` 同时生效**。
- 它们都需要测试签名和不受 SecureBoot 拦截的环境，与主安装包“无需测试模式”的目标不同；
  安装程序中作为可选项提供，使用前应确认目标机型与证书信任状态。
- AVS 项目还需要从 linux-firmware 取得 AVS 固件与 topology 放到
  `C:\Windows\System32\drivers\avs\`（上游仓库不附带）；另外三个 SOF 项目已在各自
  `firmware/` 目录内附带所需固件/拓扑并保留许可文件。
- 对 Redrix（Alder Lake，4 颗 MAX98390）四通道问题，这五个项目目前都帮不上忙：没有任何
  一个包含 MAX98390 四通道 TDM 支持；Redrix 仍需回到 `csaudiointcsof` 1.0.5.1 方案定位。

## 上游发布包（未随本仓库分发）

以下为快照时上游最新发布资产及 SHA256，仅作记录；需要二进制时请从上游 Releases 下载
并自行确认测试签名/许可证要求：

| 项目 | 发布 | 资产 | SHA256 |
|---|---|---|---|
| avs-openaudio | v0.2.0 | `avs-openaudio-setup-0.2.0.exe` | `c0d52ac565bb2dac6ce85121f0f368f9363e6ab729fa4a5cdc820cce344b91af` |
| chromebook-sof-audio | v0.6.6 | `cbsof-0.6.6.zip` | `c12c5cdc58e94388591a3c3de798045755b3cc9f416927b1095ac9cf967859ba` |
| jinlon-windows-audio | v1.4.0 | `jinlon-windows-audio-v1.4.0.zip` | `6466d6003bd9190d8fe2d500df4a45cb4556d1fdabeeae641c6e68cbdde65388` |
| intel-sof-windows | v0.1.0-rc.2 | `windows-sof-stereo-0db-v0.1.0-rc.2.zip` | `ddcb302b82db50315457f626e0b44b07a9153643b0a45ef30d1b8b51b6b135c3` |
| lenovo-14e-sof-windows | v0.3.1 | `lenovo14e-speaker-dsp-v0.3.1.zip` | `437b97ba154a82b47af430336f468b861d49a7814ebe868b2afe14bfe5360f76` |

## 许可证文件位置

- `avs-openaudio/LICENSE`（GPL-2.0）
- `chromebook-sof-audio/LICENSE`、`THIRD-PARTY-NOTICES.md`、`drivers/*/LICENSE.txt`
- `jinlon-windows-audio/LICENSE`、`THIRD_PARTY_LICENSES.md`、`src/*/LICENSE*`
- `intel-sof-windows/LICENSE`（GPL-2.0）
- `lenovo-14e-sof-windows/LICENSE`（GPL-2.0）、`audio-dsp/LICENSE`、`apo/LICENSE`（MIT）
