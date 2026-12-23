# 开源驱动签名清单与 Cat 创建脚本

`third_party/opensource-audio/` 下每个驱动目录都已放置 `make-cat.bat`（根目录另有一份通用脚本）。
所有脚本只调用 Windows SDK/WDK 自带的 `Inf2Cat.exe` 生成 `.cat`，**不做任何签名操作**。

## 签名顺序（重要）

1. **先签名 `.sys`（以及 INF 的 `[SourceDisksFiles]`/CopyFiles 里列出的 `.dll`）**。
   签名会改变文件哈希，已生成的 `.cat` 会立刻失效。
2. 在该驱动包目录运行 `make-cat.bat` 重新生成 `.cat`。
3. **再签名生成的 `.cat`**。
4. 用 `signtool verify /kp /v /c <xxx.cat> <xxx.inf>` 和 `pnputil /add-driver <xxx.inf>` 验证。

`make-cat.bat` 的查找逻辑：不带参数时优先使用所在目录（仅当目录里已有带有效 `DriverVer`
的 `.inf` 和同名 `.sys`）；否则自动在相对目录查找 WDK 构建产物：

```
.\x64\Release\<name>      .\x64\Debug\<name>
..\x64\Release\<name>     ..\x64\Debug\<name>
..\out\package\<name>     ..\..\out\package\<name>     ..\..\..\out\package\<name>
..\build\x64\Release\<name> ...
```

也可以显式指定目录：`make-cat.bat <driver-directory>`。脚本使用 `/os:10_X64`。
`.inx` 是 WDK 模板，必须先编译（`stampinf` 生成带 `DriverVer` 的 `.inf`）再运行脚本；
脚本检测到未 stamp 的 `.inf`（如 `DriverVer = ; filled in by stampinf`）会直接报错。

## 需要签名的文件总表

| 项目 | 驱动包目录（相对本目录） | 需签名的二进制 | 其余进入 cat 的文件（无需签名） | 生成 cat | 说明 / 脚本位置 |
|---|---|---|---|---|---|
| avs-openaudio | `avs-openaudio/avswin/`（构建产物 `avs-openaudio/x64/Release/avswin/`） | `avswin.sys` | 无（INF 只列 `avswin.sys`） | `avswin.cat` | `avs-openaudio/avswin/make-cat.bat`。`avs-settings.exe` 为用户态工具，不在 INF/cat 内，可选 Authenticode 签名；`avs\` 固件/topology 与 `avswin.cfg` 不签。 |
| chromebook-sof-audio | `chromebook-sof-audio/drivers/cbsof/cbsof/`（产物 `out/package/cbsof/`） | `cbsof.sys` | `sof-glk.ri`、`spk.cbtp`、`mic.cbtp`、`dmic.cbtp` | `cbsof.cat` | 用 `scripts\package.ps1` 或 MSBuild 构建后，固件需与 sys/inf 同目录再跑 `drivers/cbsof/cbsof/make-cat.bat`（自动找 `out/package/cbsof`）。 |
| chromebook-sof-audio | `chromebook-sof-audio/drivers/da7219/da7219/` | `da7219.sys` | 无 | `da7219.cat` | `drivers/da7219/da7219/make-cat.bat` |
| chromebook-sof-audio | `chromebook-sof-audio/drivers/max98357a/max98357a/` | `max98357a.sys` | 无 | `max98357a.cat` | `drivers/max98357a/max98357a/make-cat.bat` |
| chromebook-sof-audio | `chromebook-sof-audio/drivers/sklhdaudbus/sklhdaudbus/` | `sklhdaudbus.sys` | 无 | `sklhdaudbus.cat` | `drivers/sklhdaudbus/sklhdaudbus/make-cat.bat` |
| jinlon-windows-audio | `jinlon-windows-audio/src/jinlonaudio/` | `jinlonaudio.sys`、`jinlonapo.dll`（两个都要 Authenticode 签名） | `sof-cml.ri`（固件，会被 cat 记录哈希但无需签名） | `jinlonaudio.cat` | 先编译并签名 `jinlonapo.dll`，再编译 `jinlonaudio.sys`，将 `jinlonapo.dll` 与 `sof-cml.ri` 放入同一包目录（vcxproj 会自动打包这两个文件到输出目录），再跑 `src/jinlonaudio/make-cat.bat`。 |
| jinlon-windows-audio | `jinlon-windows-audio/src/max98357a/max98357a/` | `max98357a.sys` | 无 | `max98357a.cat` | `src/max98357a/max98357a/make-cat.bat` |
| jinlon-windows-audio | `jinlon-windows-audio/src/rt5682/rt5682/` | `rt5682.sys` | 无 | `rt5682.cat` | `src/rt5682/rt5682/make-cat.bat` |
| jinlon-windows-audio | `jinlon-windows-audio/src/sklhdaudbus/sklhdaudbus/` | `sklhdaudbus.sys` | 无 | `sklhdaudbus.cat` | `src/sklhdaudbus/sklhdaudbus/make-cat.bat` |
| intel-sof-windows | `intel-sof-windows/driver/`（产物 `driver/x64/Debug/sofprobe/` 或 `Release`） | `sofprobe.sys` | 无 | `sofprobe.cat` | master 快照仅有 `sofprobe.inx`，需先用 WDK 构建；`driver/make-cat.bat`。上游 v0.1.0-rc.2 发布包里的 `sofplay.sys`、`sofamp.sys` 来自 `feature/acx-speaker` 分支，如需重签可解压后把本脚本放进各自目录（或 `make-cat.bat <目录>`）。 |
| lenovo-14e-sof-windows | `lenovo-14e-sof-windows/driver/acx/`（产物 `driver/acx/x64/Debug/sofplay/`） | `sofplay.sys` | 无 | `sofplay.cat` | 先用 WDK 构建 `driver/acx/sofplay.vcxproj`；`driver/acx/make-cat.bat`。 |
| lenovo-14e-sof-windows | `lenovo-14e-sof-windows/driver/amp/`（产物 `driver/amp/x64/Debug/sofamp/`） | `sofamp.sys` | 无 | `sofamp.cat` | `driver/amp/make-cat.bat`。 |
| lenovo-14e-sof-windows | `lenovo-14e-sof-windows/driver/codec/`（产物 `driver/codec/x64/Debug/sofrt5682/`） | `sofrt5682.sys` | 无 | `sofrt5682.cat` | `driver/codec/make-cat.bat`。 |
| lenovo-14e-sof-windows | `lenovo-14e-sof-windows/driver/headphone/`（产物 `driver/headphone/x64/Debug/sofheadphone/`） | `sofheadphone.sys` | 无 | `sofheadphone.cat` | `driver/headphone/make-cat.bat`。 |
| lenovo-14e-sof-windows | `lenovo-14e-sof-windows/driver/`（产物 `driver/x64/Debug/sofprobe/`） | `sofprobe.sys` | 无 | `sofprobe.cat` | `driver/make-cat.bat`。 |
| lenovo-14e-sof-windows | 用户态 APO（`apo/` 构建产物） | `lenovo14eapo.dll`（必须签名，使用 `/ph` 页面哈希） | — | 无 cat/INF | 不是驱动包，不走 make-cat。按 `apo/README.md`：`signtool sign /fd SHA256 /ph ... lenovo14eapo.dll`；`lenovo14e-apo-probe.exe` / `lenovo14e-apo-worker.exe` 为测试/安装辅助程序，无强制签名要求（分发时可按需 Authenticode 签名）。 |

## 不需要签名 / 不需要 cat 的内容

- 固件与拓扑：`avs/` 固件、`*.ri`、`*.cbtp`、`*.tplg`（由 INF 收录进 cat 哈希，但不单独签名）。
- `avs-settings.exe`、`JinlonAudioTray.exe`、`lenovo14e-apo-probe.exe`、`lenovo14e-apo-worker.exe`、
  `csaudioendpointswitcher.exe` 一类用户态程序（不在任何驱动的 `[SourceDisksFiles]` 中）。
- `SOFTWARE`、`README`、脚本等非 INF 引用文件。

## 签名命令参考（由你执行）

```bat
:: 1) 先签 .sys（jinlon 还要签 jinlonapo.dll；lenovo APO 用 /ph）
signtool sign /v /fd SHA256 /f mycert.pfx /p <password> driver.sys
signtool sign /v /fd SHA256 /f mycert.pfx /p <password> jinlonapo.dll

:: 2) 生成 .cat
cd /d <驱动包目录>
make-cat.bat

:: 3) 再签 .cat
signtool sign /v /fd SHA256 /f mycert.pfx /p <password> driver.cat

:: 4) 可选验证
signtool verify /kp /v /c driver.cat driver.inf
```

如果 `.cat` 已存在，`Inf2Cat` 会覆盖重新生成；重新签名 `.sys`/`.dll` 后务必重新执行第 2、3 步。
