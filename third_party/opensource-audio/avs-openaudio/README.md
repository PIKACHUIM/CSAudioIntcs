# AVS OpenAudio Driver Project (avswin)

An open-source Windows 10/11 audio driver for the Intel **Skylake / Kaby Lake / Apollo Lake audio DSP** ("AVS", cAVS 1.5) on Chromebooks that run Windows.

The DSP side is a port of the Linux `sound/soc/intel/avs` driver. It loads the same DSP base firmware and the same ALSA topology files as Linux. On top of that, a PortCls/WaveRT miniport exposes normal Windows audio endpoints.

The driver works out the board by itself: like Linux' `board_selection.c`, it matches the codec ACPI IDs against a table per platform, and picks the SSP and topology for each codec. Boards wired differently can switch to detection from the firmware's NHLT table, or have the values set by hand (see [Board detection](#board-detection)).

Gemini Lake and newer Chromebooks are not supported: their DSP accepts only SOF firmware.

> Not affiliated with or supported by Intel, Google or CoolStar. Experimental: no warranty (GPL-2.0).

## Status

Tested on Windows 10 and 11:

| | Asus Chromebook Flip C434 (*shyvana*) | Asus Chromebook C523N (*babytiger*) |
|---|---|---|
| Platform | Kaby Lake, PCI `8086:9D71` | Apollo Lake, PCI `8086:5A98` |
| Speakers | MAX98927 on SSP0: working | MAX98357A on SSP5: working |
| Headphones, headset mic | DA7219 on SSP1: working, jack detection with auto-switching | DA7219 on SSP1: working, same |
| Built-in microphones | PCH DMIC: working | PCH DMIC: working |
| Sleep/resume, device disable/enable | working | working |

## How it fits together

```
 Windows audio engine
        |  WaveRT (Wave<n> + Topo<n> filters per endpoint)
 avswin.sys  ── PortCls miniports (adapter.cpp, minwavert.cpp, mintopo.cpp)
        |       C driver: DSP boot (SKL/KBL: CLDMA; APL: ROM + HDA host stream),
        |       IPC, board detection, HDA host DMA streams, jack
        |       port/: Linux avs core (topology parser, paths, messages)
        |  GUID_ADSP_BUS_INTERFACE
 sklhdaudbus.sys (CoolStar)  ── child PDO CSAUDIO\ADSP&CTLR_VEN_8086&CTLR_DEV_xxxx
        |
 Intel HDA controller + audio DSP ── SSP<n>: speaker amp   (e.g. opengmaxcodec.sys, max98357a.sys)
                                     SSP<n>: headset codec (e.g. da7219.sys, I2C + jack HID)
                                     DMIC
```

avswin talks only to the DSP. The codec chips are configured by CoolStar's codec drivers:

- avswin tells the codec drivers when an endpoint starts or stops, through the CSAudio callback;
- it reads the headphone jack state from the headset codec driver's HID collection (da7219.sys, nau8825.sys, rt5663.sys report it the same way).

## Repository layout

```
avswin.sln               Visual Studio solution: the driver + the settings utility
avswin/                  the driver project: avswin.vcxproj, sources, avswin.inf
  port/                  ported Linux avs core (GPL-2.0)
avswin.cfg               default configuration
tools/avs-settings/      AVS Audio Settings: GUI for avswin.cfg (plain Win32 C)
tools/avs_diag.ps1       shows which audio interfaces/endpoints Windows created
third_party/             the same opengmaxcodec change as a patch file
```

## Building

Requirements:

- Visual Studio 2022 with the *Desktop development with C++* workload;
- the **Windows Driver Kit** matching the installed Windows SDK.

Open `avswin.sln`, choose **Release | x64** (or Debug), then **Build**. Both projects build into `x64\Release\` at the solution root:

- the driver package `avswin\`, with `avswin.sys`, `avswin.inf` and `avswin.cat`. Both configurations log the same way (`DbgPrintEx`);
- `avs-settings.exe`, the settings utility. It is built with the static C runtime, so it runs without the VC++ Redistributable.

The project is test-signed. If no certificate is chosen, the WDK creates a test certificate on the first build. To use your own, pick it under Driver Signing → Test Certificate; that choice is stored in your local `.vcxproj.user`, not in the repository. If you also build CoolStar's drivers, sign all of them with the same certificate: then one `.cer` covers everything. One way to create one:

```powershell
$cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject "CN=My AVS Test" `
    -CertStoreLocation Cert:\CurrentUser\My -KeyAlgorithm RSA -KeyLength 2048 `
    -HashAlgorithm SHA256 -NotAfter (Get-Date).AddYears(10)
Export-Certificate -Cert $cert -FilePath my-avs-test.cer
```

## Installing (manually)

You need four things.

1. **Test mode.** Windows x64 loads only Microsoft-signed kernel drivers unless test signing is on. Secure Boot must be off. Restart afterwards.
   ```bat
   bcdedit /set testsigning on
   ```
2. **CoolStar's drivers** for the bus and the codecs:
   - [sklhdaudbus](https://github.com/coolstar/sklhdaudbus): HD Audio bus, creates the ADSP device avswin attaches to;
   - the codec drivers your board needs: amplifiers [opengmaxcodec](https://github.com/coolstar/opengmaxcodec) (MAX98927, MAX98373), [max98357a](https://github.com/coolstar/max98357a), [ssm4567](https://github.com/coolstar/ssm4567); headset codecs [da7219](https://github.com/coolstar/da7219), [nau8825](https://github.com/coolstar/nau8825), [rt5663](https://github.com/coolstar/rt5663).

   Builds from their GitHub sources work, and so do CoolStar's signed builds. Do **not** install CoolStar's `csaudiosof4skl.sys`: it drives the same DSP device as avswin.
3. **Data files** in `C:\Windows\System32\drivers\avs\`:
   - the AVS base firmware, from linux-firmware: `intel/avs/skl/dsp_basefw.bin` goes to `avs\skl\` (Skylake and Kaby Lake), `intel/avs/apl/dsp_basefw.bin` to `avs\apl\` (Apollo Lake);
   - the topology files, from linux-firmware `intel/avs/`, decompressed if they are `.zst`, all together in `avs\` itself. The driver loads the ones its board needs: `max98927-tplg.bin`, `da7219-tplg.bin` and `dmic-tplg.bin` on the C434; `max98357a-tplg.bin`, `da7219-tplg.bin` and `dmic-tplg.bin` on the C523N;
   - `avswin.cfg` from this repository.

   Firmware and topologies are not in this repository. Their licenses are listed in linux-firmware's `WHENCE`: Intel's `LICENCE.adsp_sst` for the firmware and Apache-2.0 for the topologies. Ship those license files along if you redistribute them.
4. **The driver:**
   ```bat
   certutil -addstore Root my-avs-test.cer
   certutil -addstore TrustedPublisher my-avs-test.cer
   pnputil /add-driver avswin.inf /install
   ```

### Louder speakers on MAX98927 boards (optional)

Stock opengmaxcodec programs the MAX98927 at +2 dB total gain, while Linux uses +13 dB. Speakers on Windows are therefore noticeably quieter than on Linux, whatever avswin does.

[opengmaxcodec-mod](https://github.com/0xBlackMonkey/opengmaxcodec-mod), a fork of CoolStar's driver with one commit, switches the amp to the Linux defaults and makes the gain adjustable. Build it instead of the original. The same change is in `third_party/opengmaxcodec-gain.patch`, for `git apply` in your own opengmaxcodec clone.

No configuration is needed: without registry values the amp already uses the Linux defaults. To fine-tune, the amp reads these REG_DWORD values from its device key at every power-up:

| Value | Range | Default |
|---|---|---|
| `SpeakerGain` | 1..6 = +3..+18 dB | 5 |
| `DigitalVolume` | 0..0x7F = −16 dB + 0.25 dB/step (0x40 = 0 dB; above clips loud passages) | 0x38 |
| `BoostCurrentLimit` | register R0042, 0x3E = 4.1 A (max) | 0x3E |

To set them, run this as Administrator, then restart the amps (or Windows):

```powershell
Get-PnpDevice | Where-Object { $_.HardwareID -like 'ACPI\MX98927*' } | ForEach-Object {
    $k = "HKLM:\SYSTEM\CurrentControlSet\Enum\$($_.InstanceId)\Device Parameters"
    Set-ItemProperty $k -Name SpeakerGain   -Value 6    -Type DWord
    Set-ItemProperty $k -Name DigitalVolume -Value 0x40 -Type DWord
}
```

On the C434, `SpeakerGain=6`, `DigitalVolume=0x40` and `DspVolumePercent=200` give loud, clean sound.

## Configuration: `avswin.cfg`

The driver reads `C:\Windows\System32\drivers\avs\avswin.cfg` once, at device start. After editing it, disable and enable the device in Device Manager, or restart. The settings utility does that itself.

Format:

- one `Key=Value` per line; the key starts the line, and the `=` follows it directly;
- `;` starts a comment;
- numbers are decimal or `0x` hex;
- values with spaces go in quotes;
- the file may be at most 8 KB.

| Key | Default | Meaning |
|---|---|---|
| `SoundParamDetect` | (Table) | Where the board comes from: absent = Linux table, `Nhlt`, or `Custom`. See [Board detection](#board-detection). |
| `SpeakerCodec`, `SpeakerSsp`, `SpeakerTplg`, `SpeakerBits` | — | Custom mode: speaker amp ACPI ID, SSP, topology file, format bits (empty = topology's first variant). |
| `HeadsetCodec`, `HeadsetSsp`, `HeadsetTplg`, `HeadsetBits` | — | Custom mode: the same for the headset codec. |
| `DmicEnable`, `DmicBits`, `DmicChannels` | NHLT | Custom mode: built-in microphones and their format. |
| `DspVolumePercent` | 100 | Fixed DSP gain, % of the topology's "DSP Volume" range, 0..200. Only topologies with that control have it (max98927, max98373, ssm4567). The Windows slider works in software on top of it. |
| `MicVolumePercent` | 100 | Fixed DMIC gain, % of the "DMIC Volume" range. |
| `JackDetect` | 1 with DA7219, NAU8825, RT5663; else 0 | Read the jack state from the headset codec driver's HID collection (0 = headphones always shown). |
| `JackHidMatch` | from the codec | Override: `\|`-separated parts the HID interface name must contain (e.g. `DLGS7219\|VID_2DCF&PID_7219`). |
| `JackHidCollection` | `COL02` | Override: top-level collection in the interface name. |
| `HostStreamFrags` | 2 | BDL entries per cyclic DMA buffer. |
| `DebugStreams` | 0 | Dump host-stream registers on every start. |
| `IpcDumpPayloads` | 0 | Hex-dump every IPC message (noisy). |

### Board detection

| Mode | Where the values come from |
|---|---|
| Table (default) | Linux' i2s machine table for the controller (SKL-LP `9D70`, KBL-LP `9D71`, APL `5A98`), matched against the codec ACPI IDs Windows has enumerated. DMIC when NHLT lists a PDM endpoint, as in Linux. |
| `Nhlt` | SSP roles from NHLT: an SSP with render + 2-channel capture is the headset codec, a render SSP (with or without feedback) the amplifier. Codec names from ACPI. DMIC format from NHLT. |
| `Custom` | The `Speaker*`, `Headset*`, `Dmic*` keys. avs-settings writes them in a block marked "Custom Parameters". |

Endpoints follow from the SSPs: speakers `ssp<n>p_fe`, headphones `ssp<n>p_fe`, headset mic `ssp<n>c_fe`, built-in mics `DMIC FE`. What the driver picked is logged (`AVS: board (...)`) and written to the device's `Device Parameters`, where avs-settings shows it.

Known codecs: MAX98927, MAX98373, SSM4567, MAX98357A (amplifiers); DA7219, NAU8825, RT5663, ES8336, RT286/RT298 (headset codecs).

## Settings utility (`avs-settings.exe`)

A single window for the everyday keys of `avswin.cfg`. It needs administrator rights and asks for them itself.

- **Speakers** (collapsible): DSP gain, plus the MAX98927 gain, volume and current limit.
  - DSP gain is greyed out when the speaker topology has no DSP volume module (max98357a).
  - The amplifier settings work only with [opengmaxcodec-mod](https://github.com/0xBlackMonkey/opengmaxcodec-mod); without it they are greyed out.
- **Microphones**: built-in mic gain.
- **Headphones**: jack detection.
- **Debug**: board detection mode (Table / NHLT / Custom), the detected codecs, SSPs, topologies and formats, **Edit** for setting them by hand, and the dump switches.

The buttons:

- **Apply** rewrites only the lines of these keys in `avswin.cfg`, keeping comments and all other keys. It copies the `Amp*` keys (`AmpSpeakerGain`, `AmpDigitalVolume`, `AmpBoostCurrentLimit`) into each MAX98927's `Device Parameters`, then restarts what changed: the amplifiers first, then the AVS device, which detects the board again.
- **Defaults** fills the form from `avswin.cfg.default` when that file sits next to `avswin.cfg`, otherwise from built-in values. Apply saves it.
- **Edit file...** opens `avswin.cfg` in Notepad for everything else.

The interface language is English or Russian. It follows the Windows UI language and can be switched live. A choice that differs from the Windows language is remembered as `Lang=EN|RU` in `avswin.cfg`; the driver ignores that key.

## Diagnostics

- **Kernel log**: run [DebugView](https://learn.microsoft.com/sysinternals/downloads/debugview) as Administrator and enable *Capture Kernel* and *Enable Verbose Kernel Output*. Lines start with `AVS:` (driver; jack lines are `AVS: jack -- ...`, board detection `AVS: board ...`) or `AVS-core:` (ported Linux core).
- **Unknown FE name or format**: when an FE is not found, the log lists every path template the loaded topologies offer; when a format is not available, it lists the template's variants.
- **`tools\avs_diag.ps1`** (run as Administrator) writes `avs_diag.txt`, listing which KS interfaces and MMDevice endpoints Windows created.

## Porting to another AVS board

On SKL, KBL and APL Chromebooks with known codecs, the default (Table) mode should already be right. Otherwise:

1. **Board**: try `Nhlt` in avs-settings → Debug. If that is wrong too, use **Edit** and set codec, SSP and topology by hand. What Linux uses is in `dmesg | grep -i avs` and `sound/soc/intel/avs/board_selection.c`.
2. **Topologies**: put the `*-tplg.bin` files Linux loads for your machine into the `avs` folder.
3. **Codec drivers**: whatever drives your codecs on Windows (CoolStar has several).
   - Amplifier drivers should react to CSAudio start/stop (endpoint type Speaker).
   - Jack detection is read from a HID collection: input report ID 2 = `{0x02, 0x01, jack bits}`, as in CoolStar's da7219.sys, nau8825.sys and rt5663.sys. Another driver doing the same: add it to `AvsJackCodecs` in `avs_jack.c`, or set `JackHidMatch/JackHidCollection`.
4. **A codec the table doesn't know**: add it to `AvsCodecs` (and the platform table) in `avs_board.c`, or use Custom.

## Known limitations

- Each endpoint has one format, chosen when the device starts: the first variant of its FE template, or the one set with `*Bits` / `DmicChannels`.
- No hardware volume or mute nodes: Windows applies endpoint volume in software, and the DSP gain is fixed by `avswin.cfg`. Topologies without a DSP volume module (max98357a, da7219) have no DSP gain at all.
- Volume keys are handled by the keyboard/input driver, not by this driver.
- Test-signed only. A release-signed build needs Microsoft attestation signing (Partner Center account + EV certificate).

## Licensing

| Part | License |
|---|---|
| This driver (all code unless stated otherwise) | GPL-2.0-only, see `LICENSE` |
| `avswin/port/`: derived from Linux `sound/soc/intel/avs` | GPL-2.0-only |
| `avswin/adsp.h`: interface header from CoolStar's sklhdaudbus | BSD-3-Clause (text in the file) |
| CSAudio / codec-driver HID jack protocol constants | facts taken from CoolStar's Apache-2.0 sources; no code copied |
| `third_party/opengmaxcodec-gain.patch` | a patch to CoolStar's Apache-2.0 opengmaxcodec ([opengmaxcodec-mod](https://github.com/0xBlackMonkey/opengmaxcodec-mod)); Apache-2.0 like the code it changes |
| firmware, topologies | not included; see linux-firmware `WHENCE` |

## Credits

- The Linux AVS driver authors (Intel), whose `sound/soc/intel/avs` this driver ports.
- CoolStar, for sklhdaudbus and the Chromebook codec drivers this driver sits on.
