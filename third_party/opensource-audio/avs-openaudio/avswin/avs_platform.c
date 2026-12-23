// SPDX-License-Identifier: GPL-2.0-only
// Copyright (c) 2026 AVS OpenAudio Driver Project contributors
//
// avs_platform.c -- per-platform DSP description.
//
// The values are the ones upstream keeps in skl_desc / apl_desc
// (sound/soc/intel/avs/core.c) with their skl/apl_sram_spec:
//
//               SRAM base  window   core_init_mask  code loading
//   skl (SKL,   0x8000     0x2000   0x1             CLDMA
//        KBL)
//   apl         0x80000    0x20000  0x3             ROM_CONTROL + HDA stream
//
// Upstream also binds Gemini Lake (8086:3198) to apl_desc, but Gemini Lake
// Chromebooks only accept community-key signed (SOF) firmware: the CSE
// rejects every Intel production AVS image with lec 0x2c (tested on an
// Acer C933). So it is reported as unsupported here.

#include "driver.h"

static const AVS_PLATFORM AvsPlatSkl = {
    "skl", L"skl\\", SKL_ADSP_SRAM_BASE_OFFSET, SKL_ADSP_SRAM_WINDOW_SIZE, 0x1, TRUE,
};

static const AVS_PLATFORM AvsPlatApl = {
    "apl", L"apl\\", APL_ADSP_SRAM_BASE_OFFSET, APL_ADSP_SRAM_WINDOW_SIZE, 0x3, FALSE,
};

const AVS_PLATFORM*
AvsPlatformForDevice(
    _In_ USHORT PciDeviceId
    )
{
    switch (PciDeviceId)
    {
    case 0x9D70:    // Skylake-LP (Sunrise Point-LP)
    case 0x9D71:    // Kaby Lake-LP
    case 0xA170:    // Skylake (Sunrise Point-H)
    case 0xA171:    // Kaby Lake (Sunrise Point-H)
    case 0xA2F0:    // Kaby Lake-H (Union Point)
        return &AvsPlatSkl;
    case 0x5A98:    // Apollo Lake (Broxton-P)
        return &AvsPlatApl;
    default:
        return NULL;
    }
}
