// SPDX-License-Identifier: GPL-2.0-only
// Copyright (c) 2026 AVS OpenAudio Driver Project contributors
//
// avs_hdaload.c -- Apollo Lake base firmware load: ROM_CONTROL "set boot
// config" + the image streamed in over an ordinary HDA host (playback)
// stream. Apollo Lake has no code loader DMA (CLDMA) like SKL/KBL.
//
// Order and values follow upstream sound/soc/intel/avs/loader.c --
// avs_load_firmware() / avs_hda_load_basefw() / avs_hda_init_rom() -- and
// were checked against an intel_avs trace of Linux AVS booting the DSP of
// an Asus C523N (8086:5A98):
//
//   power cores 0x3, core 0 out of reset (stalled)
//   ROM_CONTROL 0x81004000 (set boot config, purge, dma_id = tag - 1)
//   core 0 unstalled -> HIPCIE_DONE from the ROM
//   FW_STATUS & 0xF == ROM_INIT_DONE, core 1 powered down again
//   host stream RUN, FW_STATUS & 0xFF == FW_ENTERED (0x5), stream stopped
//   FW_READY notification (waited for by the caller, AvsDspBoot)
//
// Power gating, clock gating and L1SEN stay off for the whole load, as
// upstream avs_load_firmware() does.
//
// The host stream comes from sklhdaudbus through the same helpers the PCM
// streams use (avs_hdastream.c); the image sits in a non-cached contiguous
// buffer (the controller does not snoop, see avs_hdastream.c).

#include "driver.h"

#define AVS_HDALOAD_TIMEOUT_MS      300     // upstream AVS_IPC_TIMEOUT_MS (ROM ack)

// NB: timeouts here are STATUS_IO_TIMEOUT. STATUS_TIMEOUT (0x102) is a
// success code to NT_SUCCESS() -- with it a failed ROM init "succeeded".

// Sleep for the long waits (PASSIVE_LEVEL, CoreLock held), busy-wait for
// the short ones.
static VOID
AvsWaitUs(
    _In_ ULONG Us
    )
{
    if (Us >= 1000)
    {
        LARGE_INTEGER t;
        t.QuadPart = -((LONGLONG)Us * 10);
        KeDelayExecutionThread(KernelMode, FALSE, &t);
    }
    else
    {
        KeStallExecutionProcessor(Us);
    }
}

// ---- power gating / clock gating / L1SEN (upstream core.c helpers) --------

typedef struct _AVS_GATING_STATE
{
    BOOLEAN Saved;
    UCHAR   Pgctl;
    UCHAR   Cgctl;
    ULONG   Em2;
} AVS_GATING_STATE;

static VOID
AvsHdaGatingOff(
    _In_ PAVS_DEVICE_CONTEXT ctx,
    _Out_ AVS_GATING_STATE* St
    )
{
    RtlZeroMemory(St, sizeof(*St));
    if (ctx->PciConfig.GetBusData == NULL || ctx->PciConfig.SetBusData == NULL)
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: PciConfig interface not available -- gating left as is\n"));
        return;
    }

    ctx->PciConfig.GetBusData(ctx->PciConfig.Context, PCI_WHICHSPACE_CONFIG,
        &St->Pgctl, AZX_PCIREG_PGCTL, sizeof(St->Pgctl));
    ctx->PciConfig.GetBusData(ctx->PciConfig.Context, PCI_WHICHSPACE_CONFIG,
        &St->Cgctl, AZX_PCIREG_CGCTL, sizeof(St->Cgctl));

    // avs_hda_power_gating_enable(false): PGCTL.LSRMD set
    {
        UCHAR v = (UCHAR)(St->Pgctl | AZX_PGCTL_LSRMD_MASK);
        ctx->PciConfig.SetBusData(ctx->PciConfig.Context, PCI_WHICHSPACE_CONFIG,
            &v, AZX_PCIREG_PGCTL, sizeof(v));
    }
    // avs_hda_clock_gating_enable(false): CGCTL.MISCBDCGE clear
    {
        UCHAR v = (UCHAR)(St->Cgctl & ~AZX_CGCTL_MISCBDCGE_MASK);
        ctx->PciConfig.SetBusData(ctx->PciConfig.Context, PCI_WHICHSPACE_CONFIG,
            &v, AZX_PCIREG_CGCTL, sizeof(v));
    }
    // avs_hda_l1sen_enable(false): VS_EM2.L1SEN clear
    if (ctx->HdaBar.Base.Base != NULL)
    {
        PULONG em2 = (PULONG)(ctx->HdaBar.Base.baseptr + AZX_REG_VS_EM2);
        St->Em2 = READ_REGISTER_ULONG(em2);
        WRITE_REGISTER_ULONG(em2, St->Em2 & ~AZX_VS_EM2_L1SEN);
    }
    St->Saved = TRUE;

    AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
        "AVS: gating off for code load (PGCTL 0x%02X, CGCTL 0x%02X, EM2 0x%08X before)\n",
        St->Pgctl, St->Cgctl, St->Em2));
}

// Back to the running state upstream leaves them in after the load:
// power gating on (LSRMD clear), clock gating on (MISCBDCGE set), L1SEN on.
static VOID
AvsHdaGatingOn(
    _In_ PAVS_DEVICE_CONTEXT ctx,
    _In_ const AVS_GATING_STATE* St
    )
{
    if (!St->Saved)
    {
        return;
    }
    if (ctx->HdaBar.Base.Base != NULL)
    {
        PULONG em2 = (PULONG)(ctx->HdaBar.Base.baseptr + AZX_REG_VS_EM2);
        WRITE_REGISTER_ULONG(em2, READ_REGISTER_ULONG(em2) | AZX_VS_EM2_L1SEN);
    }
    {
        UCHAR v = (UCHAR)(St->Cgctl | AZX_CGCTL_MISCBDCGE_MASK);
        ctx->PciConfig.SetBusData(ctx->PciConfig.Context, PCI_WHICHSPACE_CONFIG,
            &v, AZX_PCIREG_CGCTL, sizeof(v));
    }
    {
        UCHAR v = (UCHAR)(St->Pgctl & ~AZX_PGCTL_LSRMD_MASK);
        ctx->PciConfig.SetBusData(ctx->PciConfig.Context, PCI_WHICHSPACE_CONFIG,
            &v, AZX_PCIREG_PGCTL, sizeof(v));
    }
}

// ---- upstream avs_hda_init_rom() --------------------------------------------

static NTSTATUS
AvsHdaInitRom(
    _In_ PAVS_DEVICE_CONTEXT ctx,
    _In_ ULONG DmaId,
    _In_ BOOLEAN Purge
    )
{
    PUCHAR dspBar = ctx->DspBar.Base.baseptr;
    ULONG coreInit = ctx->Plat->CoreInitMask;
    ULONG corexMask = coreInit & ~AVS_MAIN_CORE_MASK;
    ULONG elapsed;
    ULONG reg = 0;
    NTSTATUS status;

    // power all boot cores, main core out of reset (still stalled)
    status = AvsDspCoreResetStall(ctx, coreInit, AVS_MAIN_CORE_MASK);
    if (status == STATUS_TIMEOUT)
    {
        status = STATUS_IO_TIMEOUT;
    }
    if (!NT_SUCCESS(status))
    {
        goto err;
    }

    AvsDspIntControl(ctx, TRUE);

    // set boot config -- ROM messages go out before the main core runs
    InterlockedExchange(&ctx->IpcDoneAck, 0);
    WRITE_REGISTER_ULONG((PULONG)(dspBar + SKL_ADSP_REG_HIPCIE), 0);
    WRITE_REGISTER_ULONG((PULONG)(dspBar + SKL_ADSP_REG_HIPCI),
        AVS_ROM_BOOT_CFG(DmaId, Purge) | SKL_ADSP_HIPCI_BUSY);
    AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
        "AVS: ROM_CONTROL set boot config 0x%08X (dma_id %lu, purge %d)\n",
        AVS_ROM_BOOT_CFG(DmaId, Purge) | SKL_ADSP_HIPCI_BUSY, DmaId, Purge));

    status = AvsDspUnstallCore(ctx, AVS_MAIN_CORE_MASK);
    if (status == STATUS_TIMEOUT)
    {
        status = STATUS_IO_TIMEOUT;
    }
    if (!NT_SUCCESS(status))
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: main core failed to leave stall\n"));
        goto err;
    }

    AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
        "AVS: main core unstalled, ADSPCS=0x%08X\n",
        READ_REGISTER_ULONG((PULONG)(dspBar + AVS_ADSP_REG_ADSPCS))));

    // ROM acknowledges with HIPCIE_DONE (the ISR sets IpcDoneAck; reading
    // the bit directly covers an interrupt that has not been routed yet)
    for (elapsed = 0; ; elapsed += 100)
    {
        if (ctx->IpcDoneAck ||
            (READ_REGISTER_ULONG((PULONG)(dspBar + SKL_ADSP_REG_HIPCIE)) & SKL_ADSP_HIPCIE_DONE))
        {
            break;
        }
        if (elapsed >= AVS_HDALOAD_TIMEOUT_MS * 1000)
        {
            AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
                "AVS: set boot config not acknowledged, HIPCI=0x%08X HIPCIE=0x%08X ADSPIS=0x%08X "
                "FW_STATUS=0x%08X FW_ERROR=0x%08X ADSPCS=0x%08X\n",
                READ_REGISTER_ULONG((PULONG)(dspBar + SKL_ADSP_REG_HIPCI)),
                READ_REGISTER_ULONG((PULONG)(dspBar + SKL_ADSP_REG_HIPCIE)),
                READ_REGISTER_ULONG((PULONG)(dspBar + AVS_ADSP_REG_ADSPIS)),
                READ_REGISTER_ULONG((PULONG)(dspBar + AVS_FW_REG_STATUS(ctx))),
                READ_REGISTER_ULONG((PULONG)(dspBar + AVS_FW_REG_ERROR(ctx))),
                READ_REGISTER_ULONG((PULONG)(dspBar + AVS_ADSP_REG_ADSPCS))));
            status = STATUS_IO_TIMEOUT;
            goto err;
        }
        AvsWaitUs(100);
    }
    WRITE_REGISTER_ULONG((PULONG)(dspBar + SKL_ADSP_REG_HIPCI), 0);

    // await ROM init
    for (elapsed = 0; ; elapsed += 50)
    {
        reg = READ_REGISTER_ULONG((PULONG)(dspBar + AVS_FW_REG_STATUS(ctx)));
        if (reg != 0xFFFFFFFFu &&
            ((reg & 0xF) == AVS_ROM_INIT_DONE || (reg & 0xF) == APL_ROM_FW_ENTERED))
        {
            break;
        }
        if (elapsed >= APL_ROM_INIT_TIMEOUT_US)
        {
            AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
                "AVS: rom init failed, status 0x%08X, lec 0x%08X\n",
                reg, READ_REGISTER_ULONG((PULONG)(dspBar + AVS_FW_REG_ERROR(ctx)))));
            status = STATUS_IO_TIMEOUT;
            goto err;
        }
        AvsWaitUs(50);
    }
    AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
        "AVS: ROM init done, FW_STATUS=0x%08X\n", reg));

    // power down non-main cores
    if (corexMask != 0)
    {
        status = AvsDspPowerDownCores(ctx, corexMask);
        if (status == STATUS_TIMEOUT)
        {
            status = STATUS_IO_TIMEOUT;
        }
        if (!NT_SUCCESS(status))
        {
            goto err;
        }
    }
    return STATUS_SUCCESS;

err:
    AvsDspShutdown(ctx, coreInit);
    return status;
}

// ---- upstream avs_hda_load_basefw() -----------------------------------------

NTSTATUS
AvsHdaLoadBasefw(
    _In_ PAVS_DEVICE_CONTEXT ctx
    )
{
    PUCHAR dspBar = ctx->DspBar.Base.baseptr;
    PVOID raw = NULL;
    ULONG rawSize = 0;
    PVOID payload = NULL;
    ULONG payloadSize = 0;
    PVOID dmaBuf = NULL;
    ULONG dmaSize;
    AVS_HOST_STREAM hs;
    AVS_EP_INFO fmt;
    AVS_GATING_STATE gating;
    BOOLEAN spib = FALSE;
    ULONG reg = 0;
    ULONG elapsed;
    ULONG i;
    NTSTATUS status;

    RtlZeroMemory(&hs, sizeof(hs));
    RtlZeroMemory(&gating, sizeof(gating));

    status = AvsReadFirmwareFile(ctx, &raw, &rawSize);
    if (!NT_SUCCESS(status))
    {
        return status;
    }
    status = AvsStripExtManifest(raw, rawSize, &payload, &payloadSize);
    if (!NT_SUCCESS(status))
    {
        MmFreeContiguousMemory(raw);
        return status;
    }

    // Non-cached copy for the DMA. Two equal BDL entries (an HDA BDL needs
    // at least two), so the size is padded to 256; SPIB stops the stream at
    // the real image size.
    {
        PHYSICAL_ADDRESS lowest, highest, boundary;

        dmaSize = (payloadSize + 255) & ~255u;
        lowest.QuadPart = 0;
        highest.QuadPart = MAXLONGLONG;
        boundary.QuadPart = 0;
        dmaBuf = MmAllocateContiguousMemorySpecifyCache(dmaSize, lowest, highest, boundary, MmNonCached);
        if (dmaBuf == NULL)
        {
            MmFreeContiguousMemory(raw);
            return STATUS_INSUFFICIENT_RESOURCES;
        }
        RtlZeroMemory(dmaBuf, dmaSize);
        RtlCopyMemory(dmaBuf, payload, payloadSize);
    }
    MmFreeContiguousMemory(raw);
    raw = NULL;

    // code loading performed with default format (1 ch, 32 bit, 48 kHz)
    RtlZeroMemory(&fmt, sizeof(fmt));
    fmt.Capture = FALSE;
    fmt.Rate = 48000;
    fmt.Channels = 1;
    fmt.ContainerBits = 32;
    fmt.ValidBits = 32;
    status = AvsHostStreamOpen(ctx, &hs, &fmt, MmGetPhysicalAddress(dmaBuf), dmaSize, 2);
    if (!NT_SUCCESS(status))
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: no host stream for code loading: 0x%X\n", status));
        goto out;
    }

    // enable SPIB for the stream: the DMA stops at the image end
    if (ctx->AdspInterface.DSPEnableSPIB != NULL)
    {
        ctx->AdspInterface.DSPEnableSPIB(ctx->AdspInterface.Context, hs.Handle, payloadSize);
        spib = TRUE;
    }

    AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
        "AVS: APL code load: image %lu bytes, host stream tag %u (dma_id %u), SPIB %s\n",
        payloadSize, hs.Tag, (ULONG)hs.Tag - 1, spib ? "on" : "not available"));

    AvsHdaGatingOff(ctx, &gating);

    for (i = 0; i < APL_ROM_INIT_RETRIES; i++)
    {
        status = AvsHdaInitRom(ctx, (ULONG)hs.Tag - 1, TRUE);
        if (NT_SUCCESS(status))
        {
            break;
        }
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: #%lu rom init failed: 0x%X\n", i + 1, status));
    }
    if (!NT_SUCCESS(status))
    {
        goto out;
    }

    // transfer firmware
    AvsHostStreamTrigger(ctx, &hs, TRUE);
    for (elapsed = 0; ; elapsed += AVS_FW_INIT_POLLING_US)
    {
        reg = READ_REGISTER_ULONG((PULONG)(dspBar + AVS_FW_REG_STATUS(ctx)));
        if (reg != 0xFFFFFFFFu && (reg & AVS_ROM_STS_MASK) == APL_ROM_FW_ENTERED)
        {
            break;
        }
        if (elapsed >= AVS_FW_INIT_TIMEOUT_US)
        {
            status = STATUS_IO_TIMEOUT;
            break;
        }
        AvsWaitUs(AVS_FW_INIT_POLLING_US);
    }
    AvsHostStreamTrigger(ctx, &hs, FALSE);

    if (!NT_SUCCESS(status))
    {
        // The lec 0x2c (CSE validation failed) case of Gemini Lake would
        // show up here as well.
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
            "AVS: transfer fw failed, status 0x%08X, lec 0x%08X\n",
            reg, READ_REGISTER_ULONG((PULONG)(dspBar + AVS_FW_REG_ERROR(ctx)))));
        AvsDspShutdown(ctx, AVS_MAIN_CORE_MASK);
    }
    else
    {
        AVS_KDPRINT((DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
            "AVS: base firmware entered after %lu us, FW_STATUS=0x%08X\n", elapsed, reg));
    }

out:
    if (spib && ctx->AdspInterface.DSPDisableSPIB != NULL && hs.Handle != NULL)
    {
        ctx->AdspInterface.DSPDisableSPIB(ctx->AdspInterface.Context, hs.Handle);
    }
    AvsHostStreamClose(ctx, &hs);
    AvsHdaGatingOn(ctx, &gating);
    if (dmaBuf != NULL)
    {
        MmFreeContiguousMemory(dmaBuf);
    }
    return status;
}
