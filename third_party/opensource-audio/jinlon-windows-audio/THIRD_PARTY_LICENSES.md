# Third-Party Licenses & Notices

This repository combines original code with permissive open-source components.
No proprietary or paid third-party binaries are included.

## 1. `src/jinlonaudio/` — Microsoft Public License (MS-PL)
- Derived from Microsoft's `SimpleAudioSample` Windows Driver Sample.
- Copyright (c) Microsoft Corporation.
- Full license text: `src/jinlonaudio/LICENSE-MS-PL.txt`.

## 2. `src/sklhdaudbus/` — BSD-3-Clause License
- Derived from `coolstar/sklhdaudbus` (Copyright 2024 CoolStar).
- Modifications: disabled legacy HDA codec child enumeration (`g_JinlonEnumerateHdaCodecs = FALSE`)
  so the Intel SST DSP child PDO is handled cleanly on Jinlon.
- Full license text: `src/sklhdaudbus/LICENSE.txt`.

## 3. `src/max98357a/` — Apache License 2.0
- Derived from `coolstar/max98357a` (Copyright 2022 CoolStar).
- Built from source for the MAX98357A speaker amplifier.
- Full license text: `src/max98357a/LICENSE.txt`.

## 4. `src/rt5682/` — Apache License 2.0
- Derived from `coolstar/rt5682` (Copyright 2021 CoolStar).
- Modifications (v1.0.5):
  - Comet Lake analog mic boost `RT5682_CBJ_BST_CTRL` lowered from `0x0300` (+30 dB) to `0x0000`
    (0 dB) to eliminate preamp hiss (paired with clean +18 dB digital gain in SOF DSP).
  - Fixed HID Consumer Control inline button bitmask (`0x01`/`0x02`/`0x04`/`0x08` instead of
    `1`/`2`/`3`/`4`) and added button release report (`ControlCode = 0`) after each press.
- Full license text: `src/rt5682/LICENSE.txt`.

## 5. `src/jinlonsof/firmware/` — BSD-3-Clause License (SOF Project)
- `sof-cml.ri` (community-signed SOF 2.2.0 firmware for Comet Lake) and
  `sof-cml-rt5682-max98357a.tplg` (topology from `linux-firmware` / `thesofproject/sof-bin`).
- Copyright (c) Intel Corporation and SOF Project contributors.
- Licensed under the BSD-3-Clause License.
