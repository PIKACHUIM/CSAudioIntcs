// SPDX-License-Identifier: GPL-2.0-only
// Copyright (c) 2026 AVS OpenAudio Driver Project contributors
//
// avs_board.c -- which codec sits on which SSP, and which topology drives
// it (what sound/soc/intel/avs/board_selection.c decides in Linux).
//
// SoundParamDetect in avswin.cfg picks the source, once per device start:
//
//   (absent) / Table  Linux' i2s machine table for the controller
//                     (SKL-LP 9D70, KBL-LP 9D71, APL 5A98), matched against
//                     the codec ACPI IDs present. DMIC when NHLT lists a PDM
//                     endpoint -- the same check Linux makes.
//   Nhlt              SSP roles from NHLT (render + 2ch capture = headset
//                     codec, render [+ feedback] = amplifier), codec names
//                     from ACPI. For boards wired differently from the
//                     reference designs the Linux table assumes.
//   Custom            SpeakerCodec/Ssp/Tplg/Bits, HeadsetCodec/Ssp/Tplg/Bits,
//                     DmicEnable/Bits/Channels from avswin.cfg (written by
//                     avs-settings).
//
// Formats: a topology may offer several variants of a path (dmic-tplg.bin:
// 16/32 bit, 2/4 ch); *Bits / DmicChannels pick one, 0 = the first. Only
// DMIC formats can be read from NHLT; the I2S codec FE formats are the
// topology's business.
//
// The result is logged and written to the device's Device Parameters key
// (DetectMode, DetectSource, Speaker*, Headset*, Dmic*; after the
// endpoints exist also the formats in use, the formats the topologies
// offer -- SpeakerFormats/HeadsetFormats/DmicFormats, "bits/ch,...", first =
// default -- and SpeakerDspVolume / MicDspVolume), which is where
// avs-settings shows it from.

#include "driver.h"
#include <ntstrsafe.h>

#define AVS_ROLE_AMP        1   // plain I2S amplifier, playback only
#define AVS_ROLE_SMARTAMP   2   // amplifier with I/V feedback
#define AVS_ROLE_HEADSET    3   // headphones + headset mic

typedef struct _AVS_CODEC_DESC
{
    PCSTR   Hid;
    ULONG   Role;
    PCSTR   Tplg;       // NULL: depends on the platform (taken from its table)
} AVS_CODEC_DESC;

// Every codec the topologies in linux-firmware intel/avs/ cover, with the
// topology board_selection.c pairs it with. Not here: 10EC5514 (RT5514
// hotword DSP, TDM slot setup not ported) and INT34C3 (TDF8532, automotive).
static const AVS_CODEC_DESC AvsCodecs[] =
{
    { "MX98927",  AVS_ROLE_SMARTAMP, "max98927-tplg.bin" },
    { "MX98373",  AVS_ROLE_SMARTAMP, "max98373-tplg.bin" },
    { "INT343B",  AVS_ROLE_SMARTAMP, "ssm4567-tplg.bin" },
    { "MX98357A", AVS_ROLE_AMP,      "max98357a-tplg.bin" },
    { "DLGS7219", AVS_ROLE_HEADSET,  "da7219-tplg.bin" },
    { "10508825", AVS_ROLE_HEADSET,  "nau8825-tplg.bin" },
    { "10EC5663", AVS_ROLE_HEADSET,  "rt5663-tplg.bin" },
    { "ESSX8336", AVS_ROLE_HEADSET,  "es8336-tplg.bin" },
    { "INT343A",  AVS_ROLE_HEADSET,  NULL },              // RT286 / RT298
};
#define AVS_NUM_CODECS  ARRAYSIZE(AvsCodecs)

typedef struct _AVS_MACH
{
    PCSTR   Hid;
    ULONG   Ssp;
    PCSTR   Tplg;
} AVS_MACH;

// board_selection.c: avs_skl_i2s_machines / avs_kbl_i2s_machines /
// avs_apl_i2s_machines (.id, .i2s_link_mask, .tplg_filename).
// KBL INT343A is left out: Linux tells RT286 from RT298 there by DMI
// (Intel reference boards only).
static const AVS_MACH AvsMachSkl[] =
{
    { "INT343A",  0, "rt286-tplg.bin" },
    { "10508825", 1, "nau8825-tplg.bin" },
    { "INT343B",  0, "ssm4567-tplg.bin" },
    { "MX98357A", 0, "max98357a-tplg.bin" },
    { NULL, 0, NULL }
};

static const AVS_MACH AvsMachKbl[] =
{
    { "MX98927",  0, "max98927-tplg.bin" },
    { "10EC5663", 1, "rt5663-tplg.bin" },
    { "MX98373",  0, "max98373-tplg.bin" },
    { "MX98357A", 0, "max98357a-tplg.bin" },
    { "DLGS7219", 1, "da7219-tplg.bin" },
    { "ESSX8336", 0, "es8336-tplg.bin" },
    { NULL, 0, NULL }
};

static const AVS_MACH AvsMachApl[] =
{
    { "INT343A",  5, "rt298-tplg.bin" },
    { "MX98357A", 5, "max98357a-tplg.bin" },
    { "DLGS7219", 1, "da7219-tplg.bin" },
    { NULL, 0, NULL }
};

static const AVS_MACH*
AvsBoardMachTable(
    _In_ USHORT CtlrDevId,
    _Out_ PCSTR* Name
    )
{
    switch (CtlrDevId)
    {
        case 0x9D70: *Name = "skl"; return AvsMachSkl;
        case 0x9D71: *Name = "kbl"; return AvsMachKbl;
        case 0x5A98: *Name = "apl"; return AvsMachApl;
        default:     *Name = "none"; return NULL;
    }
}

static const AVS_CODEC_DESC*
AvsBoardFindCodec(
    _In_ PCSTR Hid
    )
{
    for (ULONG i = 0; i < AVS_NUM_CODECS; i++)
    {
        if (_stricmp(AvsCodecs[i].Hid, Hid) == 0)
        {
            return &AvsCodecs[i];
        }
    }
    return NULL;
}

static const AVS_MACH*
AvsBoardFindMach(
    _In_opt_ const AVS_MACH* Table,
    _In_ PCSTR Hid
    )
{
    for (; Table != NULL && Table->Hid != NULL; Table++)
    {
        if (_stricmp(Table->Hid, Hid) == 0)
        {
            return Table;
        }
    }
    return NULL;
}

// ------------------------------------------------------------ ACPI presence
//
// Every ACPI device Windows has enumerated has Enum\ACPI\<HID>\<instance>.
// Those keys stay after the device is gone (a disk moved to another
// laptop), so a device counts as present only if one of its instances has
// the volatile Control subkey PnP creates for devnodes of the running
// system. A role with no such codec falls back to the Enum keys (logged).

static BOOLEAN
AvsAcpiProbe(
    _In_ PCSTR Hid,
    _Out_ PBOOLEAN Seen
    )
{
    WCHAR pathBuf[96];
    UNICODE_STRING path;
    OBJECT_ATTRIBUTES attrs;
    HANDLE hidKey = NULL;
    BOOLEAN present = FALSE;
    union
    {
        KEY_BASIC_INFORMATION Info;
        UCHAR Raw[sizeof(KEY_BASIC_INFORMATION) + 128 * sizeof(WCHAR)];
    } kbi;

    *Seen = FALSE;
    if (!NT_SUCCESS(RtlStringCbPrintfW(pathBuf, sizeof(pathBuf),
            L"\\Registry\\Machine\\System\\CurrentControlSet\\Enum\\ACPI\\%S", Hid)))
    {
        return FALSE;
    }
    RtlInitUnicodeString(&path, pathBuf);
    InitializeObjectAttributes(&attrs, &path, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, NULL, NULL);
    if (!NT_SUCCESS(ZwOpenKey(&hidKey, KEY_READ, &attrs)))
    {
        return FALSE;
    }
    *Seen = TRUE;

    for (ULONG i = 0; !present && i < 16; i++)
    {
        ULONG len = 0;
        WCHAR sub[160];
        HANDLE ctlKey = NULL;

        if (!NT_SUCCESS(ZwEnumerateKey(hidKey, i, KeyBasicInformation, &kbi, sizeof(kbi) - sizeof(WCHAR), &len)))
        {
            break;
        }
        ULONG nameChars = kbi.Info.NameLength / sizeof(WCHAR);
        if (nameChars == 0 || nameChars > 120)
        {
            continue;
        }
        if (!NT_SUCCESS(RtlStringCbPrintfW(sub, sizeof(sub), L"%.*ws\\Control",
                (int)nameChars, kbi.Info.Name)))
        {
            continue;
        }
        RtlInitUnicodeString(&path, sub);
        InitializeObjectAttributes(&attrs, &path, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, hidKey, NULL);
        if (NT_SUCCESS(ZwOpenKey(&ctlKey, KEY_READ, &attrs)))
        {
            ZwClose(ctlKey);
            present = TRUE;
        }
    }

    ZwClose(hidKey);
    return present;
}

// Fills Present[] in AvsCodecs order. Per role (amplifier / headset): if
// no codec of that role has a live devnode, the ones with Enum keys count.
static VOID
AvsBoardScanAcpi(
    _Out_writes_(AVS_NUM_CODECS) BOOLEAN* Present
    )
{
    BOOLEAN seen[AVS_NUM_CODECS];
    BOOLEAN livePresent[2] = { FALSE, FALSE };  // [0] amplifiers, [1] headset codecs

    for (ULONG i = 0; i < AVS_NUM_CODECS; i++)
    {
        Present[i] = AvsAcpiProbe(AvsCodecs[i].Hid, &seen[i]);
        if (Present[i])
        {
            livePresent[AvsCodecs[i].Role == AVS_ROLE_HEADSET] = TRUE;
        }
    }
    for (ULONG i = 0; i < AVS_NUM_CODECS; i++)
    {
        if (!Present[i] && seen[i] && !livePresent[AvsCodecs[i].Role == AVS_ROLE_HEADSET])
        {
            AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_WARNING_LEVEL,
                "AVS: board -- %s has Enum\\ACPI entries but no live devnode, counted as present\n",
                AvsCodecs[i].Hid));
            Present[i] = TRUE;
        }
        if (Present[i])
        {
            AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
                "AVS: board -- ACPI codec %s present\n", AvsCodecs[i].Hid));
        }
    }
}

// ------------------------------------------------------------------ helpers

static VOID
AvsBoardSetLink(
    _Out_ AVS_BOARD_LINK* Link,
    _In_ PCSTR Codec,
    _In_ ULONG Ssp,
    _In_opt_ PCSTR Tplg
    )
{
    RtlStringCbCopyA(Link->Codec, sizeof(Link->Codec), Codec);
    Link->Ssp = Ssp;
    RtlStringCbCopyA(Link->Tplg, sizeof(Link->Tplg), Tplg != NULL ? Tplg : "");
    Link->Bits = 0;
}

static VOID
AvsBoardClearLink(
    _Out_ AVS_BOARD_LINK* Link
    )
{
    RtlZeroMemory(Link, sizeof(*Link));
    Link->Ssp = AVS_SSP_NONE;
}

static BOOLEAN
AvsBoardIsAmp(
    _In_ ULONG Role
    )
{
    return Role == AVS_ROLE_AMP || Role == AVS_ROLE_SMARTAMP;
}

// Topology for a codec: the codec list, else the platform table (INT343A).
static PCSTR
AvsBoardTplgFor(
    _In_ const AVS_CODEC_DESC* Codec,
    _In_opt_ const AVS_MACH* Table
    )
{
    if (Codec->Tplg != NULL)
    {
        return Codec->Tplg;
    }
    const AVS_MACH* m = AvsBoardFindMach(Table, Codec->Hid);
    return m != NULL ? m->Tplg : NULL;
}

// --------------------------------------------------------------- the modes

static VOID
AvsBoardFromTable(
    _Inout_ AVS_BOARD* Board,
    _In_opt_ const AVS_MACH* Table,
    _In_ PCSTR TableName,
    _In_reads_(AVS_NUM_CODECS) const BOOLEAN* Present
    )
{
    Board->Mode = AVS_DETECT_TABLE;
    RtlStringCbPrintfA(Board->Source, sizeof(Board->Source), "Linux table (%s)", TableName);

    // Linux registers a card for every match; one amplifier and one
    // headset codec is what a laptop has, first match wins.
    for (const AVS_MACH* m = Table; m != NULL && m->Hid != NULL; m++)
    {
        const AVS_CODEC_DESC* c = AvsBoardFindCodec(m->Hid);
        if (c == NULL || !Present[c - AvsCodecs])
        {
            continue;
        }
        if (AvsBoardIsAmp(c->Role) && Board->Speaker.Ssp == AVS_SSP_NONE)
        {
            AvsBoardSetLink(&Board->Speaker, c->Hid, m->Ssp, m->Tplg);
        }
        else if (c->Role == AVS_ROLE_HEADSET && Board->Headset.Ssp == AVS_SSP_NONE)
        {
            AvsBoardSetLink(&Board->Headset, c->Hid, m->Ssp, m->Tplg);
        }
    }

    // A known codec the table has no entry for on this platform
    // (e.g. MAX98927 on Skylake): the table can't place it.
    for (ULONG i = 0; i < AVS_NUM_CODECS; i++)
    {
        if (Present[i] && AvsBoardFindMach(Table, AvsCodecs[i].Hid) == NULL)
        {
            AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_WARNING_LEVEL,
                "AVS: board -- %s is present but not in the Linux %s table; "
                "SoundParamDetect=Nhlt or Custom can place it\n",
                AvsCodecs[i].Hid, TableName));
        }
    }
}

// Picks one SSP from @Mask: the one the Linux table uses for @Hid if it is
// among them, else the lowest. Logs when there was a choice to make.
static ULONG
AvsBoardPickSsp(
    _In_ ULONG Mask,
    _In_opt_ const AVS_MACH* Table,
    _In_opt_ PCSTR Hid,
    _In_ PCSTR What
    )
{
    ULONG pick = AVS_SSP_NONE;

    if (Mask == 0)
    {
        return AVS_SSP_NONE;
    }
    if (Hid != NULL)
    {
        const AVS_MACH* m = AvsBoardFindMach(Table, Hid);
        if (m != NULL && m->Ssp < AVS_NHLT_MAX_SSP && (Mask & (1u << m->Ssp)))
        {
            pick = m->Ssp;
        }
    }
    if (pick == AVS_SSP_NONE)
    {
        for (ULONG i = 0; i < AVS_NHLT_MAX_SSP; i++)
        {
            if (Mask & (1u << i))
            {
                pick = i;
                break;
            }
        }
    }
    if ((Mask & (Mask - 1)) != 0)
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_WARNING_LEVEL,
            "AVS: board -- NHLT has several %s candidates (SSP mask 0x%lx), took SSP%lu\n",
            What, Mask, pick));
    }
    return pick;
}

static BOOLEAN
AvsBoardFromNhlt(
    _Inout_ AVS_BOARD* Board,
    _In_ const AVS_NHLT_SUMMARY* Sum,
    _In_opt_ const AVS_MACH* Table,
    _In_reads_(AVS_NUM_CODECS) const BOOLEAN* Present
    )
{
    const AVS_CODEC_DESC* headset = NULL;
    const AVS_CODEC_DESC* smartAmp = NULL;
    const AVS_CODEC_DESC* amp = NULL;
    ULONG hsMask = 0, ampMask = 0, fbMask = 0;

    if (!Sum->Valid)
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: board -- SoundParamDetect=Nhlt but there is no usable NHLT\n"));
        return FALSE;
    }

    Board->Mode = AVS_DETECT_NHLT;
    RtlStringCbCopyA(Board->Source, sizeof(Board->Source), "NHLT + ACPI");

    for (ULONG i = 0; i < AVS_NUM_CODECS; i++)
    {
        if (!Present[i])
        {
            continue;
        }
        if (AvsCodecs[i].Role == AVS_ROLE_HEADSET && headset == NULL)
        {
            headset = &AvsCodecs[i];
        }
        else if (AvsCodecs[i].Role == AVS_ROLE_SMARTAMP && smartAmp == NULL)
        {
            smartAmp = &AvsCodecs[i];
        }
        else if (AvsCodecs[i].Role == AVS_ROLE_AMP && amp == NULL)
        {
            amp = &AvsCodecs[i];
        }
    }

    for (ULONG i = 0; i < AVS_NHLT_MAX_SSP; i++)
    {
        const AVS_NHLT_SSP_INFO* s = &Sum->Ssp[i];

        if (!s->Render && !s->Capture && !s->Feedback)
        {
            continue;
        }
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
            "AVS: board -- NHLT SSP%lu: render %u (%u ch), capture %u, feedback %u (%u ch)\n",
            i, s->Render, s->MaxRenderCh, s->Capture, s->Feedback, s->MaxCaptureCh));
        if (s->Render && s->Capture)
        {
            hsMask |= 1u << i;
        }
        else if (s->Render)
        {
            ampMask |= 1u << i;
            if (s->Feedback)
            {
                fbMask |= 1u << i;
            }
        }
    }

    // headset codec: an SSP that plays and records stereo
    if (headset != NULL)
    {
        ULONG ssp = AvsBoardPickSsp(hsMask, Table, headset->Hid, "headset");
        if (ssp != AVS_SSP_NONE)
        {
            AvsBoardSetLink(&Board->Headset, headset->Hid, ssp, AvsBoardTplgFor(headset, Table));
            hsMask &= ~(1u << ssp);
        }
        else
        {
            AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_WARNING_LEVEL,
                "AVS: board -- %s present, but NHLT has no SSP with render + capture\n", headset->Hid));
        }
    }
    // A second render+capture SSP left over is an amplifier with a
    // stereo feedback stream.
    ampMask |= hsMask;
    fbMask |= hsMask;

    // amplifier: render-only SSP; one with feedback goes to a smart amp
    const AVS_CODEC_DESC* spk = smartAmp != NULL ? smartAmp : amp;
    if (spk != NULL)
    {
        ULONG mask = ampMask;
        if (spk == smartAmp && (fbMask & ampMask) != 0)
        {
            mask = fbMask & ampMask;
        }
        else if (spk != smartAmp && (ampMask & ~fbMask) != 0)
        {
            mask = ampMask & ~fbMask;
        }
        ULONG ssp = AvsBoardPickSsp(mask, Table, spk->Hid, "amplifier");
        if (ssp != AVS_SSP_NONE)
        {
            AvsBoardSetLink(&Board->Speaker, spk->Hid, ssp, AvsBoardTplgFor(spk, Table));
        }
        else
        {
            AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_WARNING_LEVEL,
                "AVS: board -- %s present, but NHLT has no SSP left for an amplifier\n", spk->Hid));
        }
    }

    if (headset == NULL && hsMask != 0)
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_WARNING_LEVEL,
            "AVS: board -- NHLT has a headset-type SSP but no known headset codec is in ACPI\n"));
    }
    if (spk == NULL && ampMask != 0)
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_WARNING_LEVEL,
            "AVS: board -- NHLT has an amplifier-type SSP but no known amplifier is in ACPI\n"));
    }
    return TRUE;
}

static VOID
AvsBoardReadCustomLink(
    _Out_ AVS_BOARD_LINK* Link,
    _In_ PCSTR Prefix,
    _In_opt_ const AVS_MACH* Table
    )
{
    CHAR key[24];
    CHAR codec[sizeof(Link->Codec)];
    CHAR tplg[sizeof(Link->Tplg)];

    AvsBoardClearLink(Link);

    RtlStringCbPrintfA(key, sizeof(key), "%sSsp", Prefix);
    ULONG ssp = AvsConfigReadUlong(key, AVS_SSP_NONE);
    if (ssp >= AVS_NHLT_MAX_SSP)
    {
        return;     // role not configured (or off)
    }

    RtlStringCbPrintfA(key, sizeof(key), "%sCodec", Prefix);
    if (!AvsConfigReadString(key, codec, sizeof(codec)))
    {
        codec[0] = '\0';
    }
    RtlStringCbPrintfA(key, sizeof(key), "%sTplg", Prefix);
    if (!AvsConfigReadString(key, tplg, sizeof(tplg)))
    {
        const AVS_CODEC_DESC* c = codec[0] ? AvsBoardFindCodec(codec) : NULL;
        PCSTR t = c != NULL ? AvsBoardTplgFor(c, Table) : NULL;
        RtlStringCbCopyA(tplg, sizeof(tplg), t != NULL ? t : "");
    }
    if (tplg[0] == '\0')
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: board -- %sSsp=%lu set, but no %sTplg and codec \"%s\" is unknown\n",
            Prefix, ssp, Prefix, codec));
        return;
    }
    AvsBoardSetLink(Link, codec[0] ? codec : "?", ssp, tplg);
    RtlStringCbPrintfA(key, sizeof(key), "%sBits", Prefix);
    Link->Bits = AvsConfigReadUlong(key, 0);
}

// --------------------------------------------------------- Device Parameters

static VOID
AvsRegSetSz(
    _In_ HANDLE Key,
    _In_ PCWSTR Name,
    _In_ PCSTR Value
    )
{
    WCHAR buf[128];
    UNICODE_STRING name;

    if (!NT_SUCCESS(RtlStringCbPrintfW(buf, sizeof(buf), L"%S", Value)))
    {
        buf[0] = L'\0';
    }
    RtlInitUnicodeString(&name, Name);
    ZwSetValueKey(Key, &name, 0, REG_SZ, buf, (ULONG)((wcslen(buf) + 1) * sizeof(WCHAR)));
}

static VOID
AvsRegSetDword(
    _In_ HANDLE Key,
    _In_ PCWSTR Name,
    _In_ ULONG Value
    )
{
    UNICODE_STRING name;

    RtlInitUnicodeString(&name, Name);
    ZwSetValueKey(Key, &name, 0, REG_DWORD, &Value, sizeof(Value));
}

static HANDLE
AvsBoardOpenParams(
    _In_ PAVS_DEVICE_CONTEXT ctx
    )
{
    HANDLE key = NULL;
    NTSTATUS status = IoOpenDeviceRegistryKey(ctx->Pdo, PLUGPLAY_REGKEY_DEVICE, KEY_SET_VALUE, &key);

    if (!NT_SUCCESS(status))
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: board -- cannot open Device Parameters: 0x%X\n", status));
        return NULL;
    }
    return key;
}

static VOID
AvsBoardPublish(
    _In_ PAVS_DEVICE_CONTEXT ctx
    )
{
    static const PCSTR modeNames[] = { "Table", "Nhlt", "Custom" };
    const AVS_BOARD* b = &ctx->Board;
    HANDLE key = AvsBoardOpenParams(ctx);

    if (key == NULL)
    {
        return;
    }
    AvsRegSetSz(key, L"DetectMode", modeNames[b->Mode <= AVS_DETECT_CUSTOM ? b->Mode : 0]);
    AvsRegSetSz(key, L"DetectSource", b->Source);
    AvsRegSetSz(key, L"SpeakerCodec", b->Speaker.Codec);
    AvsRegSetDword(key, L"SpeakerSsp", b->Speaker.Ssp);
    AvsRegSetSz(key, L"SpeakerTplg", b->Speaker.Tplg);
    AvsRegSetSz(key, L"HeadsetCodec", b->Headset.Codec);
    AvsRegSetDword(key, L"HeadsetSsp", b->Headset.Ssp);
    AvsRegSetSz(key, L"HeadsetTplg", b->Headset.Tplg);
    AvsRegSetDword(key, L"DmicEnable", b->Dmic ? 1 : 0);
    // formats in use come with AvsBoardPublishRuntime; none yet
    AvsRegSetDword(key, L"SpeakerBits", 0);
    AvsRegSetDword(key, L"HeadsetBits", 0);
    AvsRegSetDword(key, L"DmicBits", 0);
    AvsRegSetDword(key, L"DmicChannels", 0);
    ZwClose(key);
}

// Endpoint slots: 0 speakers, 1 headphones, 2 DMIC, 3 headset mic.
VOID
AvsBoardPublishRuntime(
    _In_ PAVS_DEVICE_CONTEXT ctx
    )
{
    const AVS_ENDPOINT* ep = ctx->Endpoints;
    HANDLE key = AvsBoardOpenParams(ctx);

    if (key == NULL)
    {
        return;
    }
    AvsRegSetDword(key, L"SpeakerBits", ep[0].Valid ? ep[0].Info.ValidBits : 0);
    AvsRegSetDword(key, L"HeadsetBits", ep[1].Valid ? ep[1].Info.ValidBits : 0);
    AvsRegSetDword(key, L"DmicBits", ep[2].Valid ? ep[2].Info.ValidBits : 0);
    AvsRegSetDword(key, L"DmicChannels", ep[2].Valid ? ep[2].Info.Channels : 0);
    AvsRegSetSz(key, L"SpeakerFormats", ctx->PortSpkFormats);
    AvsRegSetSz(key, L"HeadsetFormats", ctx->PortHsFormats);
    AvsRegSetSz(key, L"DmicFormats", ctx->PortDmicFormats);
    AvsRegSetDword(key, L"SpeakerDspVolume", ctx->PortDspVolumeCtls != 0);
    AvsRegSetDword(key, L"MicDspVolume", ctx->PortMicVolumeCtls != 0);
    ZwClose(key);
}

// ------------------------------------------------------------------- entry

VOID
AvsBoardSelect(
    _In_ PAVS_DEVICE_CONTEXT ctx
    )
{
    AVS_BOARD* b = &ctx->Board;
    BOOLEAN present[AVS_NUM_CODECS];
    AVS_NHLT_SUMMARY sum;
    PCSTR tableName;
    CHAR mode[16];

    RtlZeroMemory(b, sizeof(*b));
    AvsBoardClearLink(&b->Speaker);
    AvsBoardClearLink(&b->Headset);

    const AVS_MACH* table = AvsBoardMachTable(ctx->AdspInterface.CtlrDevId, &tableName);
    AvsNhltSummarize(ctx->Nhlt.nhlt, (SIZE_T)ctx->Nhlt.nhltSz, &sum);

    if (!AvsConfigReadString("SoundParamDetect", mode, sizeof(mode)))
    {
        mode[0] = '\0';
    }

    if (_stricmp(mode, "Custom") == 0)
    {
        b->Mode = AVS_DETECT_CUSTOM;
        RtlStringCbCopyA(b->Source, sizeof(b->Source), "avswin.cfg (Custom)");
        AvsBoardReadCustomLink(&b->Speaker, "Speaker", table);
        AvsBoardReadCustomLink(&b->Headset, "Headset", table);
        b->Dmic = AvsConfigReadUlong("DmicEnable", sum.Dmic ? 1 : 0) != 0;
        b->DmicBits = AvsConfigReadUlong("DmicBits", 0);
        b->DmicChannels = AvsConfigReadUlong("DmicChannels", 0);
    }
    else
    {
        if (mode[0] != '\0' && _stricmp(mode, "Nhlt") != 0 && _stricmp(mode, "Table") != 0)
        {
            AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
                "AVS: board -- SoundParamDetect=%s unknown, using Table\n", mode));
        }
        AvsBoardScanAcpi(present);
        if (_stricmp(mode, "Nhlt") != 0 || !AvsBoardFromNhlt(b, &sum, table, present))
        {
            AvsBoardFromTable(b, table, tableName, present);
        }
        // DMIC sits in the PCH; Linux registers it when NHLT has a PDM endpoint.
        b->Dmic = sum.Dmic;
        if (b->Mode == AVS_DETECT_NHLT)
        {
            // a variant NHLT has a blob for: 16 bit / 2 ch preferred
            b->DmicBits = (sum.DmicBitsMask & (1u << 2)) ? 16 :
                          (sum.DmicBitsMask & (1u << 4)) ? 32 : 0;
            b->DmicChannels = (sum.DmicChMask & (1u << 2)) ? 2 :
                              (sum.DmicChMask & (1u << 4)) ? 4 : 0;
        }
    }

    CHAR spkSsp[8], hsSsp[8];
    RtlStringCbPrintfA(spkSsp, sizeof(spkSsp), b->Speaker.Ssp < AVS_NHLT_MAX_SSP ? "SSP%lu" : "-", b->Speaker.Ssp);
    RtlStringCbPrintfA(hsSsp, sizeof(hsSsp), b->Headset.Ssp < AVS_NHLT_MAX_SSP ? "SSP%lu" : "-", b->Headset.Ssp);
    AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
        "AVS: board (%s): speaker %s %s %s bits %lu | headset %s %s %s bits %lu | "
        "DMIC %s bits %lu ch %lu (0 = topology default)\n",
        b->Source,
        b->Speaker.Codec[0] ? b->Speaker.Codec : "-", spkSsp, b->Speaker.Tplg, b->Speaker.Bits,
        b->Headset.Codec[0] ? b->Headset.Codec : "-", hsSsp, b->Headset.Tplg, b->Headset.Bits,
        b->Dmic ? "on" : "off", b->DmicBits, b->DmicChannels));

    AvsBoardPublish(ctx);
}
