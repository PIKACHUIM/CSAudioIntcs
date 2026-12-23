/*
 * DSP boot for Intel cAVS 1.8 (Comet Lake) with Sound Open Firmware.
 *
 * Port of the cold-boot path of Linux sound/soc/sof/intel/hda-loader.c
 * (hda_dsp_cl_boot_firmware + cl_dsp_init + hda_cl_copy_fw) and the core
 * power helpers in hda-dsp.c. Those files are dual licensed
 * (GPL-2.0-only OR BSD-3-Clause), Copyright(c) 2018 Intel Corporation;
 * this port uses them under BSD-3-Clause.
 *
 * Milestone 1 deliberately polls registers instead of using interrupts
 * (PPCTL.PIE stays off), so a bug here cannot cause an interrupt storm.
 */
#include "driver.h"

/* ------------------------------------------------------------------ */
/* register helpers                                                     */
/* ------------------------------------------------------------------ */

static __forceinline UINT32 dsp_read(PJSOF_CONTEXT ctx, UINT32 off)
{
    return READ_REGISTER_ULONG((volatile ULONG*)(ctx->DspBar.Base.baseptr + off));
}

static __forceinline void dsp_write(PJSOF_CONTEXT ctx, UINT32 off, UINT32 val)
{
    WRITE_REGISTER_ULONG((volatile ULONG*)(ctx->DspBar.Base.baseptr + off), val);
}

/* snd_sof_dsp_update_bits(_unlocked): write only if the value changes */
static void dsp_update_bits(PJSOF_CONTEXT ctx, UINT32 off, UINT32 mask, UINT32 value)
{
    UINT32 old = dsp_read(ctx, off);
    UINT32 nv = (old & ~mask) | (value & mask);
    if (old != nv) {
        dsp_write(ctx, off, nv);
    }
}

/* snd_sof_dsp_update_bits_forced: always write (needed for W1C bits) */
static void dsp_update_bits_forced(PJSOF_CONTEXT ctx, UINT32 off, UINT32 mask, UINT32 value)
{
    UINT32 old = dsp_read(ctx, off);
    dsp_write(ctx, off, (old & ~mask) | (value & mask));
}

static void pp_update_bits(PJSOF_CONTEXT ctx, UINT32 off, UINT32 mask, UINT32 value)
{
    volatile ULONG* reg = (volatile ULONG*)(ctx->PpCap + off);
    UINT32 old = READ_REGISTER_ULONG(reg);
    UINT32 nv = (old & ~mask) | (value & mask);
    if (old != nv) {
        WRITE_REGISTER_ULONG(reg, nv);
    }
}

static void sleep_us(UINT32 us)
{
    LARGE_INTEGER t;
    t.QuadPart = -10LL * (LONGLONG)us;
    KeDelayExecutionThread(KernelMode, FALSE, &t);
}

/* Poll until (reg & mask) == expected, or timeout. Returns last read value in *out. */
static NTSTATUS dsp_poll(PJSOF_CONTEXT ctx, UINT32 off, UINT32 mask, UINT32 expected,
    UINT32 interval_us, UINT32 timeout_us, UINT32* out)
{
    ULONGLONG deadline = KeQueryInterruptTime() + (ULONGLONG)timeout_us * 10ULL;
    UINT32 v;
    for (;;) {
        v = dsp_read(ctx, off);
        if ((v & mask) == expected) {
            if (out) *out = v;
            return STATUS_SUCCESS;
        }
        if (KeQueryInterruptTime() > deadline) {
            break;
        }
        sleep_us(interval_us);
    }
    /* one last read after the deadline, like readx_poll_timeout */
    v = dsp_read(ctx, off);
    if (out) *out = v;
    return ((v & mask) == expected) ? STATUS_SUCCESS : STATUS_IO_TIMEOUT;
}

/* ------------------------------------------------------------------ */
/* core power (hda-dsp.c)                                               */
/* ------------------------------------------------------------------ */

static NTSTATUS core_reset_enter(PJSOF_CONTEXT ctx, UINT32 mask)
{
    UINT32 reset = HDA_DSP_ADSPCS_CRST_MASK(mask);
    dsp_update_bits(ctx, HDA_DSP_REG_ADSPCS, reset, reset);
    return dsp_poll(ctx, HDA_DSP_REG_ADSPCS, reset, reset,
        HDA_DSP_REG_POLL_INTERVAL_US, HDA_DSP_RESET_TIMEOUT_US, NULL);
}

static NTSTATUS core_reset_leave(PJSOF_CONTEXT ctx, UINT32 mask)
{
    UINT32 crst = HDA_DSP_ADSPCS_CRST_MASK(mask);
    dsp_update_bits(ctx, HDA_DSP_REG_ADSPCS, crst, 0);
    return dsp_poll(ctx, HDA_DSP_REG_ADSPCS, crst, 0,
        HDA_DSP_REG_POLL_INTERVAL_US, HDA_DSP_RESET_TIMEOUT_US, NULL);
}

static NTSTATUS core_stall_reset(PJSOF_CONTEXT ctx, UINT32 mask)
{
    dsp_update_bits(ctx, HDA_DSP_REG_ADSPCS,
        HDA_DSP_ADSPCS_CSTALL_MASK(mask), HDA_DSP_ADSPCS_CSTALL_MASK(mask));
    return core_reset_enter(ctx, mask);
}

static BOOLEAN core_is_enabled(PJSOF_CONTEXT ctx, UINT32 mask)
{
    UINT32 v = dsp_read(ctx, HDA_DSP_REG_ADSPCS);
    return ((v & HDA_DSP_ADSPCS_CPA_MASK(mask)) == HDA_DSP_ADSPCS_CPA_MASK(mask)) &&
        ((v & HDA_DSP_ADSPCS_SPA_MASK(mask)) == HDA_DSP_ADSPCS_SPA_MASK(mask)) &&
        !(v & HDA_DSP_ADSPCS_CRST_MASK(mask)) &&
        !(v & HDA_DSP_ADSPCS_CSTALL_MASK(mask));
}

static NTSTATUS core_run(PJSOF_CONTEXT ctx, UINT32 mask)
{
    NTSTATUS status = core_reset_leave(ctx, mask);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    dsp_update_bits(ctx, HDA_DSP_REG_ADSPCS, HDA_DSP_ADSPCS_CSTALL_MASK(mask), 0);
    if (!core_is_enabled(ctx, mask)) {
        (void)core_stall_reset(ctx, mask);
        JSOF_LOG("core run failed, mask 0x%x adspcs 0x%08x", mask, dsp_read(ctx, HDA_DSP_REG_ADSPCS));
        return STATUS_IO_DEVICE_ERROR;
    }
    return STATUS_SUCCESS;
}

static NTSTATUS core_power_up(PJSOF_CONTEXT ctx, UINT32 mask)
{
    mask &= CNL_HOST_MANAGED_CORES_MASK;
    if (!mask) {
        return STATUS_SUCCESS;
    }
    dsp_update_bits(ctx, HDA_DSP_REG_ADSPCS, HDA_DSP_ADSPCS_SPA_MASK(mask), HDA_DSP_ADSPCS_SPA_MASK(mask));
    UINT32 cpa = HDA_DSP_ADSPCS_CPA_MASK(mask);
    NTSTATUS status = dsp_poll(ctx, HDA_DSP_REG_ADSPCS, cpa, cpa,
        HDA_DSP_REG_POLL_INTERVAL_US, HDA_DSP_RESET_TIMEOUT_US, NULL);
    if (!NT_SUCCESS(status)) {
        JSOF_LOG("core power up timeout, mask 0x%x adspcs 0x%08x", mask, dsp_read(ctx, HDA_DSP_REG_ADSPCS));
    }
    return status;
}

static NTSTATUS core_power_down(PJSOF_CONTEXT ctx, UINT32 mask)
{
    dsp_update_bits(ctx, HDA_DSP_REG_ADSPCS, HDA_DSP_ADSPCS_SPA_MASK(mask), 0);
    return dsp_poll(ctx, HDA_DSP_REG_ADSPCS, HDA_DSP_ADSPCS_CPA_MASK(mask), 0,
        HDA_DSP_REG_POLL_INTERVAL_US, HDA_DSP_PD_TIMEOUT_US, NULL);
}

static NTSTATUS core_reset_power_down(PJSOF_CONTEXT ctx, UINT32 mask)
{
    mask &= CNL_HOST_MANAGED_CORES_MASK;
    if (!mask) {
        return STATUS_SUCCESS;
    }
    NTSTATUS status = core_stall_reset(ctx, mask);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    status = core_power_down(ctx, mask);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    return core_is_enabled(ctx, mask) ? STATUS_IO_DEVICE_ERROR : STATUS_SUCCESS;
}

static void ipc_int_enable(PJSOF_CONTEXT ctx)
{
    dsp_update_bits(ctx, CNL_DSP_REG_HIPCCTL,
        HDA_DSP_REG_HIPCCTL_DONE | HDA_DSP_REG_HIPCCTL_BUSY,
        HDA_DSP_REG_HIPCCTL_DONE | HDA_DSP_REG_HIPCCTL_BUSY);
    dsp_update_bits(ctx, HDA_DSP_REG_ADSPIC, HDA_DSP_ADSPIC_IPC, HDA_DSP_ADSPIC_IPC);
}

static void ipc_int_disable(PJSOF_CONTEXT ctx)
{
    dsp_update_bits(ctx, HDA_DSP_REG_ADSPIC, HDA_DSP_ADSPIC_IPC, 0);
    dsp_update_bits(ctx, CNL_DSP_REG_HIPCCTL,
        HDA_DSP_REG_HIPCCTL_BUSY | HDA_DSP_REG_HIPCCTL_DONE, 0);
}

/* ------------------------------------------------------------------ */
/* firmware file                                                        */
/* ------------------------------------------------------------------ */

NTSTATUS JsofLoadFirmwareFile(_In_ PJSOF_CONTEXT ctx)
{
    UNICODE_STRING path;
    RtlInitUnicodeString(&path, JSOF_FW_PATH);

    OBJECT_ATTRIBUTES oa;
    InitializeObjectAttributes(&oa, &path, OBJ_KERNEL_HANDLE | OBJ_CASE_INSENSITIVE, NULL, NULL);

    HANDLE file = NULL;
    IO_STATUS_BLOCK iosb;
    NTSTATUS status = ZwCreateFile(&file, GENERIC_READ | SYNCHRONIZE, &oa, &iosb, NULL,
        FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ, FILE_OPEN,
        FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE, NULL, 0);
    if (!NT_SUCCESS(status)) {
        JSOF_LOG("cannot open %wZ: 0x%x", &path, status);
        return status;
    }

    FILE_STANDARD_INFORMATION info;
    status = ZwQueryInformationFile(file, &iosb, &info, sizeof(info), FileStandardInformation);
    if (!NT_SUCCESS(status)) {
        goto out;
    }
    if (info.EndOfFile.QuadPart < 0x1000 || info.EndOfFile.QuadPart > 4 * 1024 * 1024) {
        JSOF_LOG("firmware has implausible size %lld", info.EndOfFile.QuadPart);
        status = STATUS_INVALID_IMAGE_FORMAT;
        goto out;
    }

    ctx->FwSize = (SIZE_T)info.EndOfFile.QuadPart;
    ctx->FwData = (PUINT8)ExAllocatePool2(POOL_FLAG_NON_PAGED, ctx->FwSize, JSOF_POOL_TAG);
    if (!ctx->FwData) {
        status = STATUS_INSUFFICIENT_RESOURCES;
        goto out;
    }

    LARGE_INTEGER offset = { 0 };
    status = ZwReadFile(file, NULL, NULL, NULL, &iosb, ctx->FwData, (ULONG)ctx->FwSize, &offset, NULL);
    if (NT_SUCCESS(status) && iosb.Information != ctx->FwSize) {
        status = STATUS_END_OF_FILE;
    }
    if (!NT_SUCCESS(status)) {
        goto out;
    }

    /* Strip the SOF extended manifest, like snd_sof_ext_man_size() does. */
    ctx->FwPayloadOffset = 0;
    const struct sof_ext_man_header* xm = (const struct sof_ext_man_header*)ctx->FwData;
    if (xm->magic == SOF_EXT_MAN_MAGIC_NUMBER) {
        if (xm->full_size == 0 || xm->full_size >= ctx->FwSize || (xm->full_size & 3)) {
            JSOF_LOG("bad extended manifest size %u", xm->full_size);
            status = STATUS_INVALID_IMAGE_FORMAT;
            goto out;
        }
        ctx->FwPayloadOffset = xm->full_size;
    }
    JSOF_LOG("firmware %Iu bytes, payload offset 0x%Ix", ctx->FwSize, ctx->FwPayloadOffset);

out:
    ZwClose(file);
    if (!NT_SUCCESS(status) && ctx->FwData) {
        ExFreePoolWithTag(ctx->FwData, JSOF_POOL_TAG);
        ctx->FwData = NULL;
    }
    return status;
}

/* ------------------------------------------------------------------ */
/* boot                                                                 */
/* ------------------------------------------------------------------ */

/* cl_dsp_init(sdev, stream_tag, imr_boot = false) */
static NTSTATUS cl_dsp_init(PJSOF_CONTEXT ctx, UINT8 streamTag)
{
    UINT32 status_reg = 0;
    NTSTATUS status;

    /* step 1: power up host managed cores */
    status = core_power_up(ctx, CNL_HOST_MANAGED_CORES_MASK);
    if (!NT_SUCCESS(status)) {
        goto err;
    }

    /* hda_ssp_set_cbp_cfp: all SSPs clock consumer while DSP boots */
    for (UINT32 i = 0; i < CNL_SSP_COUNT; i++) {
        dsp_update_bits(ctx, CNL_SSP_BASE_OFFSET + i * SSP_DEV_MEM_SIZE + SSP_SSC1_OFFSET,
            SSP_SET_CBP_CFP, SSP_SET_CBP_CFP);
    }

    /* step 2: ROM_CONTROL with purge, pointing the ROM at our code loader stream */
    dsp_write(ctx, CNL_DSP_REG_HIPCIDR,
        CNL_DSP_REG_HIPCIDR_BUSY | HDA_DSP_ROM_IPC_CONTROL |
        HDA_DSP_ROM_IPC_PURGE_FW | (((UINT32)streamTag - 1) << 9));

    /* step 3: run core 0 */
    status = core_run(ctx, CNL_INIT_CORE_MASK);
    if (!NT_SUCCESS(status)) {
        goto err;
    }

    /* step 4: wait for IPC DONE from ROM */
    status = dsp_poll(ctx, CNL_DSP_REG_HIPCIDA, CNL_DSP_REG_HIPCIDA_DONE, CNL_DSP_REG_HIPCIDA_DONE,
        HDA_DSP_REG_POLL_INTERVAL_US, HDA_DSP_INIT_TIMEOUT_US, NULL);
    if (!NT_SUCCESS(status)) {
        JSOF_LOG("timeout waiting for ROM IPC done");
        goto err;
    }
    dsp_update_bits_forced(ctx, CNL_DSP_REG_HIPCIDA, CNL_DSP_REG_HIPCIDA_DONE, CNL_DSP_REG_HIPCIDA_DONE);

    /* step 5: power down cores we do not need */
    status = core_reset_power_down(ctx, CNL_HOST_MANAGED_CORES_MASK & ~CNL_INIT_CORE_MASK);
    if (!NT_SUCCESS(status)) {
        goto err;
    }

    /* step 6: enable IPC interrupt sources (not routed to the CPU: PPCTL.PIE is off) */
    ipc_int_enable(ctx);

    /* step 7: wait for ROM INIT_DONE */
    status = dsp_poll(ctx, HDA_DSP_SRAM_REG_ROM_STATUS, FSR_STATE_MASK, FSR_STATE_INIT_DONE,
        HDA_DSP_REG_POLL_INTERVAL_US, HDA_DSP_ROM_INIT_TIMEOUT_US, &status_reg);
    ctx->LastRomStatus = status_reg;
    if (NT_SUCCESS(status)) {
        return STATUS_SUCCESS;
    }
    JSOF_LOG("timeout waiting for ROM INIT_DONE, status 0x%08x", status_reg);

err:
    ctx->LastRomStatus = dsp_read(ctx, HDA_DSP_SRAM_REG_ROM_STATUS);
    ctx->LastRomError = dsp_read(ctx, HDA_DSP_SRAM_REG_ROM_ERROR);
    JSOF_LOG("cl_dsp_init failed: adspcs 0x%08x rom 0x%08x err 0x%08x",
        dsp_read(ctx, HDA_DSP_REG_ADSPCS), ctx->LastRomStatus, ctx->LastRomError);
    (void)core_reset_power_down(ctx, CNL_HOST_MANAGED_CORES_MASK);
    return NT_SUCCESS(status) ? STATUS_IO_DEVICE_ERROR : status;
}

/* Poll for the FW_READY message from the DSP (cnl_ipc_irq_thread, polled). */
static NTSTATUS wait_fw_ready(PJSOF_CONTEXT ctx)
{
    UINT32 hipctdr = 0;
    NTSTATUS status = dsp_poll(ctx, CNL_DSP_REG_HIPCTDR, CNL_DSP_REG_HIPCTDR_BUSY, CNL_DSP_REG_HIPCTDR_BUSY,
        1000, JSOF_FW_READY_TIMEOUT_US, &hipctdr);
    if (!NT_SUCCESS(status)) {
        JSOF_LOG("no message from firmware (HIPCTDR 0x%08x, rom 0x%08x)",
            hipctdr, dsp_read(ctx, HDA_DSP_SRAM_REG_ROM_STATUS));
        return status;
    }

    UINT32 msg = hipctdr & CNL_DSP_REG_HIPCTDR_MSG_MASK;
    UINT32 ext = dsp_read(ctx, CNL_DSP_REG_HIPCTDD) & CNL_DSP_REG_HIPCTDD_MSG_MASK;
    JSOF_LOG("ipc rx: 0x%08x ext 0x%08x", msg, ext);

    if ((msg & SOF_GLB_TYPE_MASK) != SOF_IPC_FW_READY) {
        JSOF_LOG("first message is not FW_READY");
        status = STATUS_UNEXPECTED_IO_ERROR;
    } else {
        /* On cAVS the FW_READY payload is in the uplink mailbox (hda_dsp_ipc_get_mailbox_offset). */
        volatile UINT8* src = ctx->DspBar.Base.baseptr + HDA_DSP_MBOX_UPLINK_OFFSET;
        UINT8* dst = (UINT8*)&ctx->FwReady;
        for (SIZE_T i = 0; i < sizeof(ctx->FwReady); i++) {
            dst[i] = READ_REGISTER_UCHAR((volatile UCHAR*)(src + i));
        }
        JSOF_LOG("FW_READY: SOF %u.%u.%u build %u, abi 0x%08x, dspbox 0x%x/0x%x hostbox 0x%x/0x%x",
            ctx->FwReady.version.major, ctx->FwReady.version.minor, ctx->FwReady.version.micro,
            ctx->FwReady.version.build, ctx->FwReady.version.abi_version,
            ctx->FwReady.dspbox_offset, ctx->FwReady.dspbox_size,
            ctx->FwReady.hostbox_offset, ctx->FwReady.hostbox_size);

        /* Like Linux (ipc3_fw_ready inside cnl_ipc_irq_thread): parse the extended data
         * BEFORE acknowledging the message, while the uplink mailbox still holds it. */
        ctx->MailboxStatus = JsofIpcParseWindows(ctx);
        JsofRegDumpBar(ctx, L"DumpUplink", HDA_DSP_MBOX_UPLINK_OFFSET, 1024);
        JsofRegDumpBar(ctx, L"DumpWin0", HDA_DSP_MBOX_OFFSET, 256);
    }

    /* cnl_ipc_host_done: clear BUSY (W1C), then set DONE */
    dsp_update_bits_forced(ctx, CNL_DSP_REG_HIPCTDR, CNL_DSP_REG_HIPCTDR_BUSY, CNL_DSP_REG_HIPCTDR_BUSY);
    dsp_update_bits_forced(ctx, CNL_DSP_REG_HIPCTDA, CNL_DSP_REG_HIPCTDA_DONE, CNL_DSP_REG_HIPCTDA_DONE);
    return status;
}

NTSTATUS JsofBootDsp(_In_ PJSOF_CONTEXT ctx)
{
    NTSTATUS status;
    HANDLE stream = NULL;
    UINT8 tag = 0;
    BOOLEAN streamPrepared = FALSE;

    if (!ctx->FwData || ctx->FwSize <= ctx->FwPayloadOffset) {
        return STATUS_INVALID_IMAGE_FORMAT;
    }
    SIZE_T fwLen = ctx->FwSize - ctx->FwPayloadOffset;

    /* hda_dsp_ctrl_ppcap_enable(true): DSP processing pipe on (interrupts stay off) */
    pp_update_bits(ctx, SOF_HDA_REG_PP_PPCTL, SOF_HDA_PPCTL_GPROCEN, SOF_HDA_PPCTL_GPROCEN);

    /* Make sure no core is left running from firmware/bootloader. */
    if (dsp_read(ctx, HDA_DSP_REG_ADSPCS) & HDA_DSP_ADSPCS_SPA_MASK(CNL_HOST_MANAGED_CORES_MASK)) {
        JSOF_LOG("DSP cores were on (adspcs 0x%08x), resetting", dsp_read(ctx, HDA_DSP_REG_ADSPCS));
        (void)core_reset_power_down(ctx, CNL_HOST_MANAGED_CORES_MASK);
    }

    /* Code loader DMA buffer: physically contiguous, below 4 GB, page aligned. */
    if (!ctx->ClBuffer) {
        PHYSICAL_ADDRESS low = { 0 }, high, skip = { 0 };
        high.QuadPart = MAXULONG32;
        ctx->ClBufferSize = ROUND_TO_PAGES(fwLen);
        ctx->ClBuffer = MmAllocateContiguousNodeMemory(ctx->ClBufferSize, low, high, skip,
            PAGE_READWRITE | PAGE_NOCACHE, MM_ANY_NODE_OK);
        if (!ctx->ClBuffer) {
            status = STATUS_INSUFFICIENT_RESOURCES;
            goto out;
        }
    }
    RtlZeroMemory(ctx->ClBuffer, ctx->ClBufferSize);
    RtlCopyMemory(ctx->ClBuffer, ctx->FwData + ctx->FwPayloadOffset, fwLen);
    KeMemoryBarrier();

    /* HDA_CL_STREAM_FORMAT 0x40 == 48 kHz, 1 channel, 32 bit */
    HDAUDIO_STREAM_FORMAT fmt = { 0 };
    fmt.SampleRate = 48000;
    fmt.ValidBitsPerSample = 32;
    fmt.ContainerSize = 32;
    fmt.NumberOfChannels = 1;

    status = ctx->Bus.GetRenderStream(ctx->Bus.Context, fmt, &stream, &tag);
    if (!NT_SUCCESS(status)) {
        JSOF_LOG("no free playback stream for code loader: 0x%x", status);
        goto out;
    }

    /* Two BDL entries (HDA needs LVI >= 1), split at a 128-byte boundary. */
    UINT32 total = (UINT32)fwLen;
    UINT32 first = (total / 2) & ~0x7FU;
    JSOF_BDLE* bdl = NULL;
    status = ctx->Bus.PrepareDSP(ctx->Bus.Context, stream, total, 2, (PVOID*)&bdl);
    if (!NT_SUCCESS(status) || !bdl) {
        JSOF_LOG("PrepareDSP failed 0x%x", status);
        if (NT_SUCCESS(status)) status = STATUS_UNSUCCESSFUL;
        goto out;
    }
    streamPrepared = TRUE;

    PHYSICAL_ADDRESS pa = MmGetPhysicalAddress(ctx->ClBuffer);
    bdl[0].addr_l = pa.LowPart;
    bdl[0].addr_h = (UINT32)pa.HighPart;
    bdl[0].size = first;
    bdl[0].ioc = 0;
    PHYSICAL_ADDRESS pa2 = MmGetPhysicalAddress((PUINT8)ctx->ClBuffer + first);
    bdl[1].addr_l = pa2.LowPart;
    bdl[1].addr_h = (UINT32)pa2.HighPart;
    bdl[1].size = total - first;
    bdl[1].ioc = 1;
    KeMemoryBarrier();

    /* hda_dsp_stream_spib_config(ENABLE, size) for the code loader */
    ctx->Bus.DSPEnableSPIB(ctx->Bus.Context, stream, total);
    JsofReportStage(ctx, JsofStageDmaPrepared, STATUS_SUCCESS);
    JSOF_LOG("code loader stream tag %u, %u bytes at 0x%llx", tag, total, pa.QuadPart);

    for (int i = 0; i < HDA_FW_BOOT_ATTEMPTS; i++) {
        status = cl_dsp_init(ctx, tag);
        if (NT_SUCCESS(status)) {
            break;
        }
        JSOF_LOG("ROM init attempt %d failed 0x%x", i + 1, status);
    }
    if (!NT_SUCCESS(status)) {
        goto out;
    }
    JsofReportStage(ctx, JsofStageRomInit, STATUS_SUCCESS);

    /* hda_cl_copy_fw: start DMA, wait for FW_ENTERED, stop DMA */
    ctx->Bus.TriggerDSP(ctx->Bus.Context, stream, TRUE);
    UINT32 rom = 0;
    status = dsp_poll(ctx, HDA_DSP_SRAM_REG_ROM_STATUS, FSR_STATE_MASK, FSR_STATE_FW_ENTERED,
        HDA_DSP_REG_POLL_INTERVAL_US, HDA_DSP_BASEFW_TIMEOUT_US, &rom);
    ctx->Bus.TriggerDSP(ctx->Bus.Context, stream, FALSE);
    ctx->LastRomStatus = rom;
    if (!NT_SUCCESS(status)) {
        ctx->LastRomError = dsp_read(ctx, HDA_DSP_SRAM_REG_ROM_ERROR);
        JSOF_LOG("firmware download failed: rom 0x%08x err 0x%08x", rom, ctx->LastRomError);
        (void)core_reset_power_down(ctx, CNL_HOST_MANAGED_CORES_MASK);
        goto out;
    }
    JsofReportStage(ctx, JsofStageFwEntered, STATUS_SUCCESS);

    status = wait_fw_ready(ctx);
    if (NT_SUCCESS(status)) {
        ctx->DspBooted = TRUE;
        JsofReportStage(ctx, JsofStageFwReady, STATUS_SUCCESS);
        JsofRegSetULong(ctx, L"MailboxStatus", (ULONG)ctx->MailboxStatus);
        if (NT_SUCCESS(ctx->MailboxStatus)) {
            JsofReportStage(ctx, JsofStageMailbox, STATUS_SUCCESS);
        }
    }

out:
    if (stream) {
        if (streamPrepared) {
            ctx->Bus.DSPDisableSPIB(ctx->Bus.Context, stream);
            (void)ctx->Bus.CleanupDSP(ctx->Bus.Context, stream);
        }
        (void)ctx->Bus.FreeStream(ctx->Bus.Context, stream);
    }
    if (!NT_SUCCESS(status)) {
        ipc_int_disable(ctx);
        pp_update_bits(ctx, SOF_HDA_REG_PP_PPCTL, SOF_HDA_PPCTL_GPROCEN, 0);
        JsofReportStage(ctx, JsofStageNone, status);
    }
    return status;
}

VOID JsofShutdownDsp(_In_ PJSOF_CONTEXT ctx)
{
    if (!ctx->DspBar.Base.Base || !ctx->PpCap) {
        return;
    }
    if (ctx->DspBooted) {
        ipc_int_disable(ctx);
        (void)core_reset_power_down(ctx, CNL_HOST_MANAGED_CORES_MASK);
        pp_update_bits(ctx, SOF_HDA_REG_PP_PPCTL, SOF_HDA_PPCTL_GPROCEN, 0);
        ctx->DspBooted = FALSE;
        JSOF_LOG("DSP shut down");
    }
}

/* ------------------------------------------------------------------ */
/* diagnostics in the registry: Device Parameters\{Stage,LastStatus,...} */
/* ------------------------------------------------------------------ */

static NTSTATUS open_dev_key(PJSOF_CONTEXT ctx, HANDLE* h)
{
    if (!ctx->Pdo || KeGetCurrentIrql() != PASSIVE_LEVEL) {
        return STATUS_INVALID_DEVICE_STATE;
    }
    return IoOpenDeviceRegistryKey(ctx->Pdo, PLUGPLAY_REGKEY_DEVICE, KEY_WRITE | KEY_READ, h);
}

static void reg_set(HANDLE h, PCWSTR name, ULONG type, const VOID* data, ULONG size)
{
    UNICODE_STRING n;
    RtlInitUnicodeString(&n, name);
    (void)ZwSetValueKey(h, &n, 0, type, (PVOID)data, size);
}

static void reg_set_ulong(HANDLE h, PCWSTR name, ULONG value)
{
    reg_set(h, name, REG_DWORD, &value, sizeof(value));
}

VOID JsofReportStage(_In_ PJSOF_CONTEXT ctx, _In_ JSOF_STAGE stage, _In_ NTSTATUS status)
{
    HANDLE key;
    if (!NT_SUCCESS(open_dev_key(ctx, &key))) {
        return;
    }
    if (stage != JsofStageNone || !NT_SUCCESS(status)) {
        if (stage != JsofStageNone) {
            reg_set_ulong(key, L"Stage", (ULONG)stage);
        }
        reg_set_ulong(key, L"LastStatus", (ULONG)status);
    }
    reg_set_ulong(key, L"RomStatus", ctx->LastRomStatus);
    reg_set_ulong(key, L"RomError", ctx->LastRomError);
    if (stage == JsofStageFwReady) {
        reg_set_ulong(key, L"FwVersion",
            ((ULONG)ctx->FwReady.version.major << 16) | ((ULONG)ctx->FwReady.version.minor << 8) |
            ctx->FwReady.version.micro);
        reg_set_ulong(key, L"FwBuild", ctx->FwReady.version.build);
        reg_set_ulong(key, L"FwAbi", ctx->FwReady.version.abi_version);
    }
    ZwClose(key);
}

VOID JsofRegSetULong(_In_ PJSOF_CONTEXT ctx, _In_ PCWSTR name, _In_ ULONG value)
{
    HANDLE key;
    if (NT_SUCCESS(open_dev_key(ctx, &key))) {
        reg_set_ulong(key, name, value);
        ZwClose(key);
    }
}

/* Read a DWORD from the device key (0 if missing). */
ULONG JsofRegGetULong(_In_ PJSOF_CONTEXT ctx, _In_ PCWSTR name)
{
    HANDLE key;
    ULONG result = 0;
    if (NT_SUCCESS(open_dev_key(ctx, &key))) {
        UNICODE_STRING n;
        RtlInitUnicodeString(&n, name);
        UCHAR buf[sizeof(KEY_VALUE_PARTIAL_INFORMATION) + sizeof(ULONG)];
        ULONG len = 0;
        PKEY_VALUE_PARTIAL_INFORMATION v = (PKEY_VALUE_PARTIAL_INFORMATION)buf;
        if (NT_SUCCESS(ZwQueryValueKey(key, &n, KeyValuePartialInformation, v, sizeof(buf), &len)) &&
            v->Type == REG_DWORD && v->DataLength == sizeof(ULONG)) {
            RtlCopyMemory(&result, v->Data, sizeof(ULONG));
        }
        ZwClose(key);
    }
    return result;
}

/* Write a DWORD and force it to disk (boot guard). */
NTSTATUS JsofRegSetULongFlush(_In_ PJSOF_CONTEXT ctx, _In_ PCWSTR name, _In_ ULONG value)
{
    HANDLE key;
    NTSTATUS status = open_dev_key(ctx, &key);
    if (NT_SUCCESS(status)) {
        UNICODE_STRING n;
        RtlInitUnicodeString(&n, name);
        status = ZwSetValueKey(key, &n, 0, REG_DWORD, &value, sizeof(value));
        if (NT_SUCCESS(status)) {
            status = ZwFlushKey(key);
        }
        ZwClose(key);
    }
    return status;
}

/* Copy a BAR4 region into a REG_BINARY value (diagnostics). */
VOID JsofRegDumpBar(_In_ PJSOF_CONTEXT ctx, _In_ PCWSTR name, _In_ UINT32 off, _In_ UINT32 size)
{
    if (size > 4096 || off >= ctx->DspBar.Len || size > ctx->DspBar.Len - off) {
        return;
    }
    PUINT32 buf = (PUINT32)ExAllocatePool2(POOL_FLAG_NON_PAGED, size, JSOF_POOL_TAG);
    if (!buf) {
        return;
    }
    for (UINT32 i = 0; i < size / 4; i++) {
        buf[i] = dsp_read(ctx, off + i * 4);
    }
    HANDLE key;
    if (NT_SUCCESS(open_dev_key(ctx, &key))) {
        reg_set(key, name, REG_BINARY, buf, size);
        ZwClose(key);
    }
    ExFreePoolWithTag(buf, JSOF_POOL_TAG);
}

/* exported register helpers for ipc.c */
UINT32 JsofDspRead(_In_ PJSOF_CONTEXT ctx, _In_ UINT32 off) { return dsp_read(ctx, off); }
VOID JsofDspWrite(_In_ PJSOF_CONTEXT ctx, _In_ UINT32 off, _In_ UINT32 val) { dsp_write(ctx, off, val); }
VOID JsofDspUpdateBitsForced(_In_ PJSOF_CONTEXT ctx, _In_ UINT32 off, _In_ UINT32 mask, _In_ UINT32 value)
{
    dsp_update_bits_forced(ctx, off, mask, value);
}
VOID JsofSleepUs(_In_ UINT32 us) { sleep_us(us); }
