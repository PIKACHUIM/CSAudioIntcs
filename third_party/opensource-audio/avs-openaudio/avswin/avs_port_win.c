// SPDX-License-Identifier: GPL-2.0-only
// Copyright (c) 2026 AVS OpenAudio Driver Project contributors
//
// avs_port_win.c -- Windows half of the bridge to the ported Linux AVS
// core (port/, see port/avs_port_bridge.h), and the C side of the WaveRT
// streams.
//
//  - avs_bridge_ipc_send(): the core's IPC requests go through our proven
//    HIPC transport (avs_ipc.c), reply payload captured in the ISR.
//  - AvsPortInit()/AvsPortShutdown(): everything after FW_READY. Which
//    codecs exist, which SSP they sit on and which topology drives them is
//    ctx->Board (avs_board.c: Linux table, NHLT or avswin.cfg Custom); the
//    rest comes from the topology files themselves. Endpoint FEs follow
//    from the SSPs (ssp%dp_fe / ssp%dc_fe, "DMIC FE").
//      DspVolumePercent=100         (0..200 % of the topology control's max)
//      MicVolumePercent=100
//
//  - AvsRtStream*(): one WaveRT render stream = one HDA host stream + one
//    FE/BE path pair in the DSP, driven by KS state changes.

#include "driver.h"
#include <ntstrsafe.h>

#define AVS_PORT_MAX_TPLG_FILES  3
#define AVS_PORT_TPLG_MAX_SIZE   (256 * 1024)

// ---------------------------------------------------------------- bridge IPC

int
avs_bridge_ipc_send(
    void* host,
    unsigned int primary,
    unsigned int ext,
    const void* payload,
    unsigned int payload_size,
    unsigned int rx_expect,
    void* rx_buf,
    unsigned int* rx_size,
    unsigned int* reply_primary,
    unsigned int* reply_ext,
    unsigned int timeout_ms
    )
{
    PAVS_DEVICE_CONTEXT ctx = (PAVS_DEVICE_CONTEXT)host;
    ULONG rp = 0, re = 0, rxs = 0;

    if (ctx == NULL || payload_size > AVS_MAILBOX_SIZE)
    {
        return -22; // -EINVAL
    }

    // Upstream waits 300 ms; our DPC-based completion adds a little
    // latency, so never go below 1 s here.
    if (timeout_ms < 1000)
    {
        timeout_ms = 1000;
    }

    NTSTATUS status = AvsIpcSendRaw(ctx, primary, ext,
        (const UCHAR*)payload, payload_size, rx_expect,
        (PUCHAR)rx_buf, &rxs, timeout_ms, &rp, &re);

    if (rx_size != NULL)
    {
        *rx_size = rxs;
    }
    *reply_primary = rp;
    *reply_ext = re;

    if (status == STATUS_TIMEOUT)
    {
        return -110; // -ETIMEDOUT
    }
    return NT_SUCCESS(status) ? 0 : -5; // -EIO
}

// ------------------------------------------------------------------- helpers

// Topologies of the board picked at start (avs_board.c): speaker amp and
// headset codec on their SSP (BIT(n) fills the topology's %d), DMIC on no SSP.
static NTSTATUS
AvsPortLoadTopologies(
    _In_ PAVS_DEVICE_CONTEXT ctx,
    _Out_ PULONG LinkMaskAll
    )
{
    const AVS_BOARD* b = &ctx->Board;
    PCSTR names[AVS_PORT_MAX_TPLG_FILES];
    ULONG masks[AVS_PORT_MAX_TPLG_FILES];
    ULONG loaded = 0;

    *LinkMaskAll = 0;

    names[0] = (b->Speaker.Ssp < AVS_NHLT_MAX_SSP && b->Speaker.Tplg[0]) ? b->Speaker.Tplg : NULL;
    masks[0] = names[0] != NULL ? (1u << b->Speaker.Ssp) : 0;
    names[1] = (b->Headset.Ssp < AVS_NHLT_MAX_SSP && b->Headset.Tplg[0]) ? b->Headset.Tplg : NULL;
    masks[1] = names[1] != NULL ? (1u << b->Headset.Ssp) : 0;
    names[2] = b->Dmic ? "dmic-tplg.bin" : NULL;
    masks[2] = 0;

    for (ULONG i = 0; i < AVS_PORT_MAX_TPLG_FILES; i++)
    {
        PCSTR name = names[i];
        ULONG mask = masks[i];
        WCHAR path[160];
        PVOID buf = NULL;
        ULONG size = 0;

        if (name == NULL)
        {
            continue;
        }

        RtlStringCbPrintfW(path, sizeof(path), AVS_DATA_DIR L"%S", name);
        NTSTATUS status = AvsReadFileToBuffer(path, AVS_PORT_TPLG_MAX_SIZE, &buf, &size);
        if (!NT_SUCCESS(status))
        {
            AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
                "AVS: port -- cannot read %ws: 0x%X\n", path, status));
            continue;
        }

        int ret = avs_core_load_tplg(ctx->PortCore, buf, size, mask);
        if (ret != 0)
        {
            AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
                "AVS: port -- topology %s (ssp mask 0x%lx) failed to load: %d\n", name, mask, ret));
            AvsFreeFileBuffer(buf);
            continue;
        }

        // Kept while the core lives: cheap, and nothing in the core then
        // depends on whether a parser keeps a pointer into the file image.
        ctx->PortTplgBuf[i] = buf;
        *LinkMaskAll |= mask;
        loaded++;

        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
            "AVS: port -- topology %s loaded (%lu bytes, ssp mask 0x%lx)\n", name, size, mask));
    }

    return loaded ? STATUS_SUCCESS : STATUS_NOT_FOUND;
}

static VOID
AvsPortFreeTopologyBuffers(
    _In_ PAVS_DEVICE_CONTEXT ctx
    )
{
    for (ULONG i = 0; i < AVS_PORT_MAX_TPLG_FILES; i++)
    {
        AvsFreeFileBuffer(ctx->PortTplgBuf[i]);
        ctx->PortTplgBuf[i] = NULL;
    }
}

// "bits/ch,bits/ch,..." of @Fe's variants; with @Fe2 only bit depths both
// templates have (the headset's playback and capture take one Bits).
static VOID
AvsPortFormatList(
    _In_ PAVS_DEVICE_CONTEXT ctx,
    _In_ PCSTR Fe,
    _In_opt_ PCSTR Fe2,
    _Out_writes_(Size) PCHAR Out,
    _In_ SIZE_T Size
    )
{
    struct avs_core_fmt v[16], v2[16];
    int n = avs_core_fe_variants(ctx->PortCore, Fe, v, 16);
    int n2 = Fe2 != NULL ? avs_core_fe_variants(ctx->PortCore, Fe2, v2, 16) : 0;

    Out[0] = '\0';
    for (int i = 0; i < n; i++)
    {
        CHAR item[16];
        BOOLEAN ok = (Fe2 == NULL);

        for (int j = 0; j < n2 && !ok; j++)
        {
            ok = (v2[j].valid_bits == v[i].valid_bits);
        }
        if (!ok)
        {
            continue;
        }
        RtlStringCbPrintfA(item, sizeof(item), "%s%u/%u", Out[0] ? "," : "",
            v[i].valid_bits, v[i].channels);
        RtlStringCbCatA(Out, Size, item);
    }
}

// Board formats -> FE variants (avs_core_select_variant), after every
// topology load: the list order is what endpoint discovery and each stream
// open use. The variant lists are taken first, in the topology's order.
static VOID
AvsPortSelectFormats(
    _In_ PAVS_DEVICE_CONTEXT ctx
    )
{
    const AVS_BOARD* b = &ctx->Board;
    CHAR fe[32], fe2[32];

    ctx->PortSpkFormats[0] = ctx->PortHsFormats[0] = ctx->PortDmicFormats[0] = '\0';
    if (b->Speaker.Ssp < AVS_NHLT_MAX_SSP)
    {
        RtlStringCbPrintfA(fe, sizeof(fe), "ssp%lup_fe", b->Speaker.Ssp);
        AvsPortFormatList(ctx, fe, NULL, ctx->PortSpkFormats, sizeof(ctx->PortSpkFormats));
    }
    if (b->Headset.Ssp < AVS_NHLT_MAX_SSP)
    {
        RtlStringCbPrintfA(fe, sizeof(fe), "ssp%lup_fe", b->Headset.Ssp);
        RtlStringCbPrintfA(fe2, sizeof(fe2), "ssp%luc_fe", b->Headset.Ssp);
        AvsPortFormatList(ctx, fe, fe2, ctx->PortHsFormats, sizeof(ctx->PortHsFormats));
    }
    if (b->Dmic)
    {
        AvsPortFormatList(ctx, "DMIC FE", NULL, ctx->PortDmicFormats, sizeof(ctx->PortDmicFormats));
    }

    if (b->Speaker.Ssp < AVS_NHLT_MAX_SSP && b->Speaker.Bits)
    {
        RtlStringCbPrintfA(fe, sizeof(fe), "ssp%lup_fe", b->Speaker.Ssp);
        avs_core_select_variant(ctx->PortCore, fe, b->Speaker.Bits, 0);
    }
    if (b->Headset.Ssp < AVS_NHLT_MAX_SSP && b->Headset.Bits)
    {
        RtlStringCbPrintfA(fe, sizeof(fe), "ssp%lup_fe", b->Headset.Ssp);
        avs_core_select_variant(ctx->PortCore, fe, b->Headset.Bits, 0);
        RtlStringCbPrintfA(fe, sizeof(fe), "ssp%luc_fe", b->Headset.Ssp);
        avs_core_select_variant(ctx->PortCore, fe, b->Headset.Bits, 0);
    }
    if (b->Dmic && (b->DmicBits || b->DmicChannels))
    {
        avs_core_select_variant(ctx->PortCore, "DMIC FE", b->DmicBits, b->DmicChannels);
    }
}

// ----------------------------------------------------------- core lifecycle

// CoreLock held. DSP must have reported FW_READY.
NTSTATUS
AvsPortInit(
    _In_ PAVS_DEVICE_CONTEXT ctx
    )
{
    NTSTATUS status;
    ULONG linkMask = 0;
    int ret;

    if (ctx->PortCore != NULL)
    {
        return STATUS_SUCCESS;
    }

    avs_core_set_nhlt(ctx->Nhlt.nhlt, ctx->Nhlt.nhltSz);

    ret = avs_core_create(ctx, &ctx->PortCore);
    if (ret != 0)
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: port -- core create (FW/HW config, MODULES_INFO) failed: %d\n", ret));
        ctx->PortCore = NULL;
        return STATUS_UNSUCCESSFUL;
    }

    status = AvsPortLoadTopologies(ctx, &linkMask);
    if (!NT_SUCCESS(status))
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: port -- no topology loaded (board: %s)\n", ctx->Board.Source));
        AvsPortShutdown(ctx);
        return status;
    }
    ctx->PortLinkMask = linkMask;

    // HDA multi-link power-up for every SSP the topologies use (links the
    // controller doesn't have are skipped, e.g. APL SSP5).
    for (ULONG ssp = 0; ssp < 8; ssp++)
    {
        if (linkMask & (1u << ssp))
        {
            AvsHdaLinkPowerUp(ctx, ssp);
        }
    }

    AvsPortSelectFormats(ctx);

    // DSP-side gain, fixed. The Windows volume slider is applied in
    // software by the audio engine on top of it. Not every topology has
    // such a control (max98357a, da7219: none), avs-settings is told.
    ctx->PortDspVolumeCtls = (ULONG)avs_core_set_control_percent(ctx->PortCore, "DSP Volume",
        AvsConfigReadUlong("DspVolumePercent", 100));
    // DMIC gain: the topology's range ends at 0x7FFFFFFF (presumably 1.0).
    ctx->PortMicVolumeCtls = (ULONG)avs_core_set_control_percent(ctx->PortCore, "DMIC Volume",
        AvsConfigReadUlong("MicVolumePercent", 100));
    return STATUS_SUCCESS;
}

// CoreLock held. Streams must already be closed (AvsPortSuspendStreams).
VOID
AvsPortShutdown(
    _In_ PAVS_DEVICE_CONTEXT ctx
    )
{
    if (ctx->PortCore != NULL)
    {
        avs_core_destroy(ctx->PortCore);
        ctx->PortCore = NULL;
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL, "AVS: port -- core destroyed\n"));
    }
    AvsPortFreeTopologyBuffers(ctx);
}

// ---------------------------------------------------------------- endpoints

static VOID
AvsPortAddEndpoint(
    _In_ PAVS_DEVICE_CONTEXT ctx,
    _In_ ULONG Index,
    _In_ PCSTR FeReq,
    _In_ ULONG Type
    )
{
    AVS_ENDPOINT* ep = &ctx->Endpoints[Index];
    struct avs_core_fmt fmt;
    int ret;

    ret = avs_core_find_playback(ctx->PortCore, FeReq, ep->Info.FeName,
        sizeof(ep->Info.FeName), &fmt);
    if (ret != 0)
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: endpoint %lu -- FE \"%s\" not in any loaded topology\n", Index, FeReq));
        return;
    }

    ep->Info.Type = Type;
    ep->Info.Capture = AVS_EP_IS_CAPTURE(Type) ? TRUE : FALSE;
    ep->Info.Rate = fmt.rate;
    ep->Info.Channels = fmt.channels;
    ep->Info.ContainerBits = fmt.bits;
    ep->Info.ValidBits = fmt.valid_bits;

    // CSAudio endpointType for start/stop broadcasts. The amp drivers
    // (opengmaxcodec, max98357a) react to Speaker; da7219.sys doesn't
    // listen to CSAudio (its jack reports go out over HID). Microphones:
    // none (the DMIC sits in the PCH).
    ep->CsAudioType = (Type == AVS_EP_TYPE_HEADPHONE) ? AVS_CSAUDIO_TYPE_HEADPHONE :
                      (Type == AVS_EP_TYPE_SPEAKER) ? AVS_CSAUDIO_TYPE_SPEAKER :
                      AVS_CSAUDIO_NONE;
    ep->Valid = TRUE;

    AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
        "AVS: endpoint %lu = %s, FE \"%s\": %lu Hz %lu/%lu bit %lu ch, CSAudio type %ld\n",
        Index,
        Type == AVS_EP_TYPE_HEADPHONE ? "headphones" :
        Type == AVS_EP_TYPE_MIC ? "microphones (built-in)" :
        Type == AVS_EP_TYPE_HEADSET_MIC ? "headset microphone" : "speakers",
        ep->Info.FeName,
        ep->Info.Rate, ep->Info.ContainerBits, ep->Info.ValidBits, ep->Info.Channels,
        ep->CsAudioType));
}

// CoreLock held, core up. Fixed slots, FE names from the board's SSPs
// (the topologies' ssp%dp_fe / ssp%dc_fe after substitution):
//   0 speakers ssp<amp>p_fe, 1 headphones ssp<hs>p_fe,
//   2 built-in mics "DMIC FE", 3 headset mic ssp<hs>c_fe.
VOID
AvsPortDiscoverEndpoints(
    _In_ PAVS_DEVICE_CONTEXT ctx
    )
{
    const AVS_BOARD* b = &ctx->Board;
    CHAR fe[32];

    RtlZeroMemory(ctx->Endpoints, sizeof(ctx->Endpoints));
    if (ctx->PortCore == NULL)
    {
        return;
    }

    if (b->Speaker.Ssp < AVS_NHLT_MAX_SSP)
    {
        RtlStringCbPrintfA(fe, sizeof(fe), "ssp%lup_fe", b->Speaker.Ssp);
        AvsPortAddEndpoint(ctx, 0, fe, AVS_EP_TYPE_SPEAKER);
    }
    if (b->Headset.Ssp < AVS_NHLT_MAX_SSP)
    {
        RtlStringCbPrintfA(fe, sizeof(fe), "ssp%lup_fe", b->Headset.Ssp);
        AvsPortAddEndpoint(ctx, 1, fe, AVS_EP_TYPE_HEADPHONE);
    }
    if (b->Dmic)
    {
        AvsPortAddEndpoint(ctx, 2, "DMIC FE", AVS_EP_TYPE_MIC);
    }
    if (b->Headset.Ssp < AVS_NHLT_MAX_SSP)
    {
        RtlStringCbPrintfA(fe, sizeof(fe), "ssp%luc_fe", b->Headset.Ssp);
        AvsPortAddEndpoint(ctx, 3, fe, AVS_EP_TYPE_HEADSET_MIC);
    }
}

// ------------------------------------------------- stream hardware steps
// All with CoreLock held. Order follows upstream pcm.c + soc-pcm.c (see
// port/avs_port_bridge.h): host DMA start before the paths run; on stop
// BE then FE pause, host DMA stop, FE reset.

static NTSTATUS
AvsRtHwOpen(
    _In_ AVS_RT_STREAM* s
    )
{
    PAVS_DEVICE_CONTEXT ctx = s->Ctx;
    AVS_ENDPOINT* ep = &ctx->Endpoints[s->Endpoint];
    NTSTATUS status;
    int ret;

    if (s->Core != NULL)
    {
        return STATUS_SUCCESS;
    }
    if (ctx->PortCore == NULL)
    {
        return STATUS_DEVICE_NOT_READY;
    }
    if (s->BufSize == 0)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    status = AvsHostStreamOpen(ctx, &s->Host, &ep->Info, s->BufPa, s->BufSize,
        (INT)ctx->CfgHostStreamFrags);
    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // pcm.c: FE path dma_id = hdac_stream(host_stream)->stream_tag - 1
    ret = avs_core_stream_open(ctx->PortCore, ep->Info.FeName,
        (unsigned int)s->Host.Tag - 1, &s->Core);
    if (ret != 0)
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: stream %lu -- DSP paths open failed: %d\n", s->Endpoint, ret));
        s->Core = NULL;
        AvsHostStreamClose(ctx, &s->Host);
        return STATUS_UNSUCCESSFUL;
    }
    return STATUS_SUCCESS;
}

static VOID
AvsRtHwClose(
    _In_ AVS_RT_STREAM* s
    )
{
    PAVS_DEVICE_CONTEXT ctx = s->Ctx;

    if (s->Core != NULL && ctx->PortCore != NULL)
    {
        avs_core_stream_close(ctx->PortCore, s->Core);
    }
    s->Core = NULL;
    AvsHostStreamClose(ctx, &s->Host);
}

static NTSTATUS
AvsRtHwStart(
    _In_ AVS_RT_STREAM* s
    )
{
    PAVS_DEVICE_CONTEXT ctx = s->Ctx;
    BOOLEAN debug = ctx->CfgDebugStreams;
    int ret;

    if (s->Core == NULL || ctx->PortCore == NULL)
    {
        return STATUS_DEVICE_NOT_READY;
    }

    if (debug)
    {
        AvsHostStreamDumpRegs(ctx, &s->Host, "before DMA start");
    }

    AvsHostStreamTrigger(ctx, &s->Host, TRUE);
    ret = avs_core_stream_run(ctx->PortCore, s->Core);
    if (ret != 0)
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: stream %lu -- DSP paths run failed: %d\n", s->Endpoint, ret));
        avs_core_stream_stop(ctx->PortCore, s->Core);
        AvsHostStreamTrigger(ctx, &s->Host, FALSE);
        avs_core_stream_reset(ctx->PortCore, s->Core);
        return STATUS_UNSUCCESSFUL;
    }

    if (ctx->Endpoints[s->Endpoint].CsAudioType != AVS_CSAUDIO_NONE)
    {
        AvsCsAudioEndpointStartStop(ctx, ctx->Endpoints[s->Endpoint].CsAudioType, TRUE);
    }

    if (debug)
    {
        AvsHostStreamDumpRegs(ctx, &s->Host, "after start");
    }
    return STATUS_SUCCESS;
}

static VOID
AvsRtHwStop(
    _In_ AVS_RT_STREAM* s
    )
{
    PAVS_DEVICE_CONTEXT ctx = s->Ctx;

    if (s->Core == NULL || ctx->PortCore == NULL)
    {
        return;
    }
    if (ctx->Endpoints[s->Endpoint].CsAudioType != AVS_CSAUDIO_NONE)
    {
        AvsCsAudioEndpointStartStop(ctx, ctx->Endpoints[s->Endpoint].CsAudioType, FALSE);
    }
    avs_core_stream_stop(ctx->PortCore, s->Core);
    AvsHostStreamTrigger(ctx, &s->Host, FALSE);
    avs_core_stream_reset(ctx->PortCore, s->Core);
}

// ------------------------------------------------------------ stream API

NTSTATUS
AvsRtStreamCreate(
    _In_ PAVS_DEVICE Dev,
    _In_ ULONG Endpoint,
    _Out_ PAVS_RT_STREAM* Out
    )
{
    PAVS_DEVICE_CONTEXT ctx = Dev;
    AVS_RT_STREAM* s;
    NTSTATUS status = STATUS_SUCCESS;

    *Out = NULL;
    if (Endpoint >= AVS_MAX_ENDPOINTS)
    {
        return STATUS_INVALID_PARAMETER;
    }

    s = (AVS_RT_STREAM*)ExAllocatePool2(POOL_FLAG_NON_PAGED, sizeof(*s), 'tRvA');
    if (s == NULL)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    s->Ctx = ctx;
    s->Endpoint = Endpoint;
    s->State = AVS_RT_STATE_STOP;

    KeWaitForSingleObject(&ctx->CoreLock, Executive, KernelMode, FALSE, NULL);
    if (!ctx->Endpoints[Endpoint].Valid)
    {
        status = STATUS_INVALID_DEVICE_REQUEST;
    }
    else if (ctx->Endpoints[Endpoint].InUse)
    {
        status = STATUS_INSUFFICIENT_RESOURCES;   // one stream per endpoint
    }
    else
    {
        ctx->Endpoints[Endpoint].InUse = TRUE;
        InsertTailList(&ctx->StreamList, &s->Link);
    }
    KeReleaseMutex(&ctx->CoreLock, FALSE);

    if (!NT_SUCCESS(status))
    {
        ExFreePoolWithTag(s, 'tRvA');
        return status;
    }
    *Out = s;
    return STATUS_SUCCESS;
}

VOID
AvsRtStreamDestroy(
    _In_ PAVS_RT_STREAM Stream
    )
{
    AVS_RT_STREAM* s = Stream;
    PAVS_DEVICE_CONTEXT ctx = s->Ctx;

    KeWaitForSingleObject(&ctx->CoreLock, Executive, KernelMode, FALSE, NULL);
    if (s->State == AVS_RT_STATE_RUN)
    {
        AvsRtHwStop(s);
    }
    AvsRtHwClose(s);
    RemoveEntryList(&s->Link);
    ctx->Endpoints[s->Endpoint].InUse = FALSE;
    KeReleaseMutex(&ctx->CoreLock, FALSE);

    ExFreePoolWithTag(s, 'tRvA');
}

VOID
AvsRtStreamSetBuffer(
    _In_ PAVS_RT_STREAM Stream,
    _In_ PHYSICAL_ADDRESS Pa,
    _In_ ULONG Size
    )
{
    AVS_RT_STREAM* s = Stream;
    PAVS_DEVICE_CONTEXT ctx = s->Ctx;

    KeWaitForSingleObject(&ctx->CoreLock, Executive, KernelMode, FALSE, NULL);
    if (Size == 0)
    {
        // Buffer going away: the DMA must not point at it any more.
        if (s->State == AVS_RT_STATE_RUN)
        {
            AvsRtHwStop(s);
        }
        AvsRtHwClose(s);
    }
    s->BufPa = Pa;
    s->BufSize = Size;
    KeReleaseMutex(&ctx->CoreLock, FALSE);
}

NTSTATUS
AvsRtStreamSetState(
    _In_ PAVS_RT_STREAM Stream,
    _In_ ULONG NewState
    )
{
    AVS_RT_STREAM* s = Stream;
    PAVS_DEVICE_CONTEXT ctx = s->Ctx;
    NTSTATUS status = STATUS_SUCCESS;

    if (NewState > AVS_RT_STATE_RUN)
    {
        return STATUS_INVALID_PARAMETER;
    }

    KeWaitForSingleObject(&ctx->CoreLock, Executive, KernelMode, FALSE, NULL);

    AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
        "AVS: stream %lu -- state %lu -> %lu\n", s->Endpoint, s->State, NewState));

    // KS moves one step at a time; walk the steps anyway.
    while (NT_SUCCESS(status) && s->State != NewState)
    {
        ULONG next = (NewState > s->State) ? s->State + 1 : s->State - 1;

        switch (next * 4 + s->State)
        {
        case AVS_RT_STATE_ACQUIRE * 4 + AVS_RT_STATE_STOP:      // hw_params + prepare
            // No buffer yet: open on PAUSE->RUN instead.
            if (s->BufSize != 0)
            {
                status = AvsRtHwOpen(s);
            }
            break;
        case AVS_RT_STATE_RUN * 4 + AVS_RT_STATE_PAUSE:         // trigger START
            status = AvsRtHwOpen(s);    // no-op unless lost across a power cycle
            if (NT_SUCCESS(status))
            {
                status = AvsRtHwStart(s);
            }
            break;
        case AVS_RT_STATE_PAUSE * 4 + AVS_RT_STATE_RUN:         // trigger STOP
            AvsRtHwStop(s);
            break;
        case AVS_RT_STATE_STOP * 4 + AVS_RT_STATE_ACQUIRE:      // hw_free
            AvsRtHwClose(s);
            break;
        default:                                                // ACQUIRE <-> PAUSE
            break;
        }
        if (NT_SUCCESS(status))
        {
            s->State = next;
        }
    }

    if (!NT_SUCCESS(status))
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: stream %lu -- state change to %lu failed: 0x%X (stays %lu)\n",
            s->Endpoint, NewState, status, s->State));
    }

    KeReleaseMutex(&ctx->CoreLock, FALSE);
    return status;
}

ULONG
AvsRtStreamGetPosition(
    _In_ PAVS_RT_STREAM Stream
    )
{
    return AvsHostStreamPosition(Stream->Ctx, &Stream->Host);
}

// ------------------------------------------------------ power transitions

// CoreLock held. DSP state is about to be lost: close every stream's
// hardware side, remember its KS state.
VOID
AvsPortSuspendStreams(
    _In_ PAVS_DEVICE_CONTEXT ctx
    )
{
    for (PLIST_ENTRY e = ctx->StreamList.Flink; e != &ctx->StreamList; e = e->Flink)
    {
        AVS_RT_STREAM* s = CONTAINING_RECORD(e, AVS_RT_STREAM, Link);

        if (s->State == AVS_RT_STATE_RUN)
        {
            AvsRtHwStop(s);
        }
        AvsRtHwClose(s);
    }
}

// CoreLock held, core back up: bring every stream back to its KS state.
VOID
AvsPortResumeStreams(
    _In_ PAVS_DEVICE_CONTEXT ctx
    )
{
    for (PLIST_ENTRY e = ctx->StreamList.Flink; e != &ctx->StreamList; e = e->Flink)
    {
        AVS_RT_STREAM* s = CONTAINING_RECORD(e, AVS_RT_STREAM, Link);
        NTSTATUS status = STATUS_SUCCESS;

        if (s->State >= AVS_RT_STATE_ACQUIRE)
        {
            status = AvsRtHwOpen(s);
        }
        if (NT_SUCCESS(status) && s->State == AVS_RT_STATE_RUN)
        {
            status = AvsRtHwStart(s);
        }
        if (!NT_SUCCESS(status))
        {
            AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
                "AVS: stream %lu -- resume to state %lu failed: 0x%X\n",
                s->Endpoint, s->State, status));
        }
    }
}

