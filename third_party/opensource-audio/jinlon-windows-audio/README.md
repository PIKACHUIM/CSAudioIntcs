# Jinlon Windows Audio Driver

Free, open-source Windows 10/11 audio driver for the **HP Elite c1030 Chromebook ("Jinlon")** and identical-hardware Comet Lake ("Hatch") Chromebooks running MrChromebox UEFI firmware.

Runs directly on the Intel SST DSP using community-signed Sound Open Firmware (SOF 2.2.0). No paid drivers required.

> **Disclaimer:** This is a vibecoded (AI-assisted) community project. **Install at your own risk.** Because this is a kernel-mode driver, bugs can cause a BSOD if something goes wrong (see Recovery below). If you need a driver that works without test-signing mode, take a look at CoolStar's commercial driver (reportedly signed; not tested by this project): https://coolstar.org/chromebook/windows-install.html (see also https://docs.chrultrabook.com/).

> [!CAUTION]
> **Games with anti-cheat may not work.** This driver requires Windows test-signing mode, and while it's on, many games with anti-cheat (e.g. **Roblox**) refuse to start. This can't be fixed in the driver. Read [Known Limitations](#known-limitations) before installing if you play online games.

## Supported Models

| Laptop Model | Board | Status |
|---|---|---|
| **HP Elite c1030 Chromebook** | `jinlon` | Verified on hardware |
| **Lenovo IdeaPad Flex 5 Chromebook 13"** | `akemi` | Experimental (untested) |
| **HP Chromebook x360 14c** | `dragonair` | Experimental (untested) |
| **HP Pro c640 Chromebook** | `dratini` | Experimental (untested) |
| **Acer Chromebook 712 (C871)** | `kindred` | Experimental (untested) |
| **Acer Chromebook Spin 713 (CP713-2W)** | `kled` | Experimental (untested) |

Experimental models share the same Comet Lake RT5682 + MAX98357A audio hardware and have their factory ChromeOS speaker profile auto-selected during install. Test reports are welcome via GitHub Issues.

## What Works

- **Speakers:** factory ChromeOS Bang & Olufsen EQ + 3-band DRC built into Windows (`jinlonapo.dll`)
- **Headphones:** bit-exact 24-bit/48 kHz output with automatic 3.5 mm jack detection and inline headset buttons (Play/Pause, Vol+, Vol- on CTIA headsets; Play/Pause on Apple 3.5 mm)
- **Microphones:** built-in 2-mic array with real-time noise suppression, plus headset microphone
- **Battery & sleep:** DSP powers down to D3 after 10 s of silence, wakes cleanly from sleep, crackle-free on battery and under heavy CPU load
- **Tray app (`JinlonAudioTray.exe`):** optional lightweight system tray app to switch speaker profiles (`B&O Stock`, `B&O + Bass`, `Movie / Voice`, `Flat`), adjust volume trim, and toggle mic noise suppression live

## Install

Requires Windows **test-signing mode** (the installer enables it for you, so Secure Boot must be disabled in UEFI).

> [!CAUTION]
> While test-signing mode is on, many games with anti-cheat (e.g. Roblox) will not start. See [Known Limitations](#known-limitations).

> [!NOTE]
> Test-signing mode also shows a **"Test Mode"** watermark in the bottom-right corner of the desktop. This is normal. To hide it, you can use [Universal Watermark Disabler (UWD)](https://winaero.com/download-universal-watermark-disabler/), a third-party tool (use at your own risk). UWD only hides the text: Windows stays in test-signing mode, so games with anti-cheat still won't work.

1. Download and extract the latest `jinlon-windows-audio-*.zip` from **Releases**.
2. Right-click **`install.cmd`** and select **Run as administrator**.
   *(No need to change PowerShell ExecutionPolicy. The installer checks Secure Boot, creates a System Restore point, imports the test certificate, enables test-signing, detects your Chromebook board, and installs all 4 drivers silently without playing test sounds.)*
3. **Reboot** when prompted.
4. *(Optional)* Run `JinlonAudioTray.exe` for the system tray controls.

To uninstall everything and disable test-signing, right-click **`uninstall.cmd`** and select **Run as administrator**.

## Known Limitations

### Many games with anti-cheat don't work

This driver is test-signed, not signed by Microsoft, so Windows only loads it while **test-signing mode** is on. Many anti-cheat systems refuse to run in that mode, so affected games won't start or close right after launch. This affects kernel-level anti-cheats as well as some user-mode ones, because Windows reports test-signing mode to normal processes too. For example:

- **Roblox** (Hyperion/Byfron, user-mode) shows: *"Critical system files are missing or damaged. Please repair or reset your Windows installation."*
- Games protected by **BattlEye** (kernel-level) report that test-signing mode is not supported.
- Other anti-cheats, especially kernel-level ones, are likely affected too. Some games also require Secure Boot, which must stay disabled for test-signing mode.

This comes from test-signing mode itself, not from a bug in the driver, so it can't be fixed on the driver side:

- **Signing isn't an option.** Only Microsoft can sign kernel drivers for normal use, through the Hardware Dev Center. That requires an EV code-signing certificate, which is only issued to registered businesses and costs a few hundred dollars per year. That isn't realistic for a free hobby project.
- **There's no other install method.** Every way of loading an unsigned driver (e.g. disabling driver signature enforcement at boot) affects the whole system and is just as visible to anti-cheat software.
- **No anti-cheat bypass.** Hiding test-signing mode from anti-cheat software is what cheat loaders do. This project won't support it, and trying could get your game account banned.

### What you can do

- **Turn test-signing off while gaming.** Games will work, but this driver won't load (Device Manager shows Code 52), so the built-in speakers and mics stay silent. A USB or Bluetooth headset still works because it uses its own signed drivers. Run in an elevated Command Prompt, then reboot:

  ```cmd
  bcdedit /set testsigning off
  ```

  To get built-in audio back, run this and reboot:

  ```cmd
  bcdedit /set testsigning on
  ```

  Games that also require Secure Boot need it re-enabled in UEFI as well, and disabled again before switching back.
- **Use a signed driver instead.** If you play these games regularly, a Microsoft-signed driver is the only clean solution. CoolStar's commercial driver is reportedly signed and works without test-signing mode. It hasn't been tested by this project, so please check with CoolStar before buying: https://coolstar.org/chromebook/windows-install.html

---

## Advanced / Technical Reference

<details>
<summary><strong>Architecture & DSP Pipeline</strong></summary>

- **Driver stack:** `sklhdaudbus.sys` (HDA/SST bus), `max98357a.sys` (speaker amp), `rt5682.sys` (headphone/headset codec + HID Consumer Control buttons), and `jinlonaudio.sys` (PortCls WaveRT audio driver + SOF 2.2.0 IPC).
- **SOF pipelines (`sof-cml.ri`):**
  - Pipeline 7 (`SSP1`, MAX98357A): Speakers with 150 Hz Butterworth HPF in DSP (`EQ_IIR`) for excursion protection.
  - Pipeline 1 (`SSP0`, RT5682): Headphones, bit-exact 24-bit/48 kHz (no APO attached).
  - Pipeline 2 (`SSP0`, RT5682): Headset Microphone, 0 dB analog boost, +18 dB DSP gain, 100 Hz HPF.
  - Pipeline 3 (`DMIC0`, PDM0): Built-in 2-channel mic array, 100 Hz HPF, Windows linear array geometry (`KSPROPERTY_AUDIO_MIC_ARRAY_GEOMETRY`).
- **Interrupts & power:** HDA BDL IOC interrupts for all streams (no 1 ms polling timer), interrupt-driven DSP IPC (`PPCTL.PIE`), `FifoSize = 1536` (4 ms) + 1 ms timer resolution while streaming, and PortCls runtime D3 idle after 10 s of silence.
- **User-mode APO (`jinlonapo.dll`):** pure C++ COM DLL (zero ATL/MFC dependencies, full COM aggregation + Free-Threaded Marshaler) packaged inside `jinlonaudio.inf`:
  - **Speakers MFX (`{7A4C8F21-9E3B-4D12-B65A-3C8E1D2F4A90}`):** exact ChromeOS `dsp.ini` `[drc]` (3-band Linkwitz-Riley) -> `[eq2]` (stereo speaker EQ) -> `db_at_100` master trim + linear peak limiter. Uses 8-sample control-rate blocks for low CPU usage on battery.
  - **Built-in Mic MFX (`{8B5D9E32-1F4C-4A23-9C7B-4D9F2E3A5B01}`):** 4-band zero-latency adaptive noise suppressor active in `DEFAULT`, `COMMUNICATIONS`, and `SPEECH` modes (bypassed in `RAW` mode or via "Disable all enhancements").
- **Live configuration (`HKLM\SOFTWARE\JinlonAudio`):** watched via `RegNotifyChangeKeyValue` (no service restart required):
  - `BoardId` (`DWORD`): `0=jinlon`, `1=akemi`, `2=dragonair`, `3=dratini`, `4=kindred`, `5=kled`
  - `Profile` (`DWORD`): `0=B&O Stock`, `1=B&O + Bass`, `2=Movie / Voice`, `3=Flat`
  - `TrimDbTenths` (`DWORD`, signed): `-60` to `+30` (`-6.0 dB` to `+3.0 dB`)
  - `MicNsEnabled` (`DWORD`): `1=ON`, `0=OFF`

</details>

<details>
<summary><strong>Optional Scripts & Recovery</strong></summary>

### Optional scripts (in the release ZIP)
- `.\toggle-eq.ps1 -Off` / `.\toggle-eq.ps1 -On`: toggle speaker DSP 150 Hz HPF without rebooting
- `.\cleanup-ghosts.ps1`: remove stale non-present Jinlon audio endpoints after upgrades
- `.\uninstall.ps1`: remove all 4 drivers, remove the test certificate, and disable test-signing

### Recovery
If a driver build ever fails to boot, open Safe Mode / WinRE and disable the service:
```
HKLM\SYSTEM\CurrentControlSet\Services\jinlonaudio\Start = 4
```

</details>

<details>
<summary><strong>Building from Source</strong></summary>

1. Install **Visual Studio 2022 Build Tools** (C++ desktop workload) and NuGet packages for Windows SDK + WDK `10.0.26100.6584` into `packages/` (see `src/Directory.Build.props`).
2. Create a local test-signing certificate and configure it in Visual Studio / WDK signing settings.
3. Build and test-sign `jinlonapo.dll` and copy it into `src/jinlonaudio/`:
   ```powershell
   cd src\jinlonapo
   cmd /c '"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul && cl /nologo /O2 /MT /EHsc /LD /DUNICODE /D_UNICODE /I"..\..\packages\Microsoft.Windows.SDK.CPP.10.0.26100.6584\c\Include\10.0.26100.0\um" /I"..\..\packages\Microsoft.Windows.SDK.CPP.10.0.26100.6584\c\Include\10.0.26100.0\shared" /I"..\..\packages\Microsoft.Windows.SDK.CPP.10.0.26100.6584\c\Include\10.0.26100.0\ucrt" jinlonapo.cpp /Fe:jinlonapo.dll /link /DEF:jinlonapo.def /LIBPATH:"..\..\packages\Microsoft.Windows.SDK.CPP.10.0.26100.6584\c\Lib\10.0.26100.0\um\x64" /LIBPATH:"..\..\packages\Microsoft.Windows.SDK.CPP.10.0.26100.6584\c\Lib\10.0.26100.0\ucrt\x64" ole32.lib uuid.lib kernel32.lib advapi32.lib'
   signtool sign /v /sha1 <CERT_THUMBPRINT> /fd SHA256 jinlonapo.dll
   Copy-Item jinlonapo.dll ..\jinlonaudio\jinlonapo.dll -Force
   ```
4. *(Optional)* Build `JinlonAudioTray.exe`:
   ```powershell
   cd src\jinlontray
   cmd /c '"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul && cl /nologo /O2 /MT /EHsc /I"..\..\packages\Microsoft.Windows.SDK.CPP.10.0.26100.6584\c\Include\10.0.26100.0\um" /I"..\..\packages\Microsoft.Windows.SDK.CPP.10.0.26100.6584\c\Include\10.0.26100.0\shared" /I"..\..\packages\Microsoft.Windows.SDK.CPP.10.0.26100.6584\c\Include\10.0.26100.0\ucrt" jinlontray.cpp /Fe:JinlonAudioTray.exe /link /SUBSYSTEM:WINDOWS /LIBPATH:"..\..\packages\Microsoft.Windows.SDK.CPP.10.0.26100.6584\c\Lib\10.0.26100.0\um\x64" /LIBPATH:"..\..\packages\Microsoft.Windows.SDK.CPP.10.0.26100.6584\c\Lib\10.0.26100.0\ucrt\x64" user32.lib gdi32.lib shell32.lib advapi32.lib'
   ```
5. Build each kernel driver for `Release | x64` with MSBuild:
   - `src/sklhdaudbus/sklhdaudbus.vcxproj`
   - `src/max98357a/max98357a/max98357a.vcxproj`
   - `src/rt5682/rt5682/rt5682.vcxproj`
   - `src/jinlonaudio/jinlonaudio.vcxproj`

### Regenerating the SOF IPC topology header
```powershell
cd src\tools
cmd /c '"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul && cl /nologo /O2 tplg2ipc.c /Fe:tplg2ipc.exe'
.\tplg2ipc.exe ..\jinlonsof\firmware\sof-cml-rt5682-max98357a.tplg ..\jinlonsof\jinlonsof\tplg_spk.h 7 7eq 1 2 2eq 3 3eq
```

</details>

## License

Original code is MIT-licensed (`LICENSE`). Third-party open-source components (`SimpleAudioSample`, `sklhdaudbus`, `max98357a`, `rt5682`, SOF firmware) retain their original permissive licenses (`THIRD_PARTY_LICENSES.md`).
