/*
 * SOF IPC3 transport for cAVS 1.8 (polled).
 * Port of Linux sound/soc/sof/intel/cnl.c (cnl_ipc_send_msg, cnl_ipc_irq_thread,
 * cnl_ipc_host_done/dsp_done) and sound/soc/sof/ipc3.c (fw ready ext data, windows,
 * reply handling); (GPL-2.0-only OR BSD-3-Clause), used under BSD-3-Clause.
 *
 * Interrupts are still not used: we poll HIPCIDA (reply) and HIPCTDR (DSP message).
 */
#include "driver.h"

#define JSOF_IPC_TIMEOUT_US   500000   /* Linux sdev->ipc_timeout default is 500 ms */

static void mbox_read(PJSOF_CONTEXT ctx, UINT32 off, VOID* dst, UINT32 size)
{
    PUINT8 d = (PUINT8)dst;
    volatile UINT8* s = ctx->DspBar.Base.baseptr + off;
    UINT32 i = 0;
    for (; i + 4 <= size; i += 4) {
        UINT32 v = READ_REGISTER_ULONG((volatile ULONG*)(s + i));
        RtlCopyMemory(d + i, &v, 4);
    }
    for (; i < size; i++) {
        d[i] = READ_REGISTER_UCHAR((volatile UCHAR*)(s + i));
    }
}

static void mbox_write(PJSOF_CONTEXT ctx, UINT32 off, const VOID* src, UINT32 size)
{
    const UINT8* s = (const UINT8*)src;
    volatile UINT8* d = ctx->DspBar.Base.baseptr + off;
    UINT32 i = 0;
    for (; i + 4 <= size; i += 4) {
        UINT32 v;
        RtlCopyMemory(&v, s + i, 4);
        WRITE_REGISTER_ULONG((volatile ULONG*)(d + i), v);
    }
    for (; i < size; i++) {
        WRITE_REGISTER_UCHAR((volatile UCHAR*)(d + i), s[i]);
    }
}

static BOOLEAN in_bar(PJSOF_CONTEXT ctx, UINT32 off, UINT32 size)
{
    return size != 0 && off < ctx->DspBar.Len && size <= ctx->DspBar.Len - off;
}

typedef struct _JSOF_WINS {
    UINT32 inOff, inSize, outOff, outSize, stOff, stSize, seen;
} JSOF_WINS;

/* sof_ipc3_get_ext_windows + ipc3_get_windows: map window elements to BAR4 offsets */
static void apply_windows(PJSOF_CONTEXT ctx, const struct j_window* w, JSOF_WINS* r)
{
    UINT32 n = min(w->num_windows, (UINT32)SOF_IPC_MAX_ELEMS);
    for (UINT32 i = 0; i < n; i++) {
        const struct j_window_elem* e = &w->window[i];
        UINT32 base = SRAM_WINDOW_OFFSET(e->id) + e->offset;    /* hda_dsp_ipc_get_window_offset */
        JSOF_LOG("window type %u id %u offset 0x%x size 0x%x", e->type, e->id, base, e->size);
        if (r->seen < 8) {
            WCHAR nm[16];
            if (NT_SUCCESS(RtlStringCchPrintfW(nm, 16, L"Win%uType", r->seen)))
                JsofRegSetULong(ctx, nm, (e->type & 0xff) | ((e->id & 0xff) << 8));
            if (NT_SUCCESS(RtlStringCchPrintfW(nm, 16, L"Win%uOff", r->seen)))
                JsofRegSetULong(ctx, nm, base);
            if (NT_SUCCESS(RtlStringCchPrintfW(nm, 16, L"Win%uSize", r->seen)))
                JsofRegSetULong(ctx, nm, e->size);
        }
        r->seen++;
        switch (e->type) {
        case SOF_IPC_REGION_UPBOX:   r->inOff = base; r->inSize = e->size; break;
        case SOF_IPC_REGION_DOWNBOX: r->outOff = base; r->outSize = e->size; break;
        case SOF_IPC_REGION_STREAM:  r->stOff = base; r->stSize = e->size; break;
        default: break;
        }
    }
}

/*
 * SOF 2.x on cAVS publishes the window layout in the firmware file's extended
 * manifest (element SOF_EXT_MAN_ELEM_WINDOW, see sof_ipc3_fw_parse_ext_man), not in
 * the FW_READY mailbox. Older firmware appends it to FW_READY (ipc3_fw_parse_ext_data);
 * both are handled.
 */
NTSTATUS JsofIpcParseWindows(_In_ PJSOF_CONTEXT ctx)
{
    JSOF_WINS r;
    RtlZeroMemory(&r, sizeof(r));
    ULONG source = 0;

    /* 1. extended manifest in the .ri file */
    if (ctx->FwData && ctx->FwPayloadOffset >= sizeof(struct sof_ext_man_header)) {
        const struct sof_ext_man_header* head = (const struct sof_ext_man_header*)ctx->FwData;
        SIZE_T pos = head->header_size;
        SIZE_T end = head->full_size;
        if (pos >= sizeof(*head) && end <= ctx->FwPayloadOffset) {
            while (pos + 8 <= end) {
                UINT32 type, size;
                RtlCopyMemory(&type, ctx->FwData + pos, 4);
                RtlCopyMemory(&size, ctx->FwData + pos + 4, 4);
                if (size < 8 || size > end - pos) {
                    JSOF_LOG("bad ext manifest element type %u size %u", type, size);
                    break;
                }
                if (type == 1 /* SOF_EXT_MAN_ELEM_WINDOW */ && size >= 8 + sizeof(struct j_ext_data_hdr) + 4) {
                    struct j_window w;
                    RtlZeroMemory(&w, sizeof(w));
                    RtlCopyMemory(&w, ctx->FwData + pos + 8, min((SIZE_T)size - 8, sizeof(w)));
                    if (w.ext_hdr.type == SOF_IPC_EXT_WINDOW) {
                        apply_windows(ctx, &w, &r);
                        source = 1;
                    }
                }
                pos += size;
            }
        }
    }

    /* 2. legacy: extended data appended to FW_READY in the uplink mailbox */
    if (!source) {
        UINT32 off = HDA_DSP_MBOX_UPLINK_OFFSET + (UINT32)sizeof(struct sof_ipc_fw_ready);
        for (int guard = 0; guard < 16; guard++) {
            struct j_ext_data_hdr eh;
            mbox_read(ctx, off, &eh, sizeof(eh));
            if (eh.hdr.cmd != SOF_IPC_FW_READY || eh.hdr.size < sizeof(eh) || eh.hdr.size > 0x1000) {
                break;
            }
            if (eh.type == SOF_IPC_EXT_WINDOW) {
                struct j_window w;
                RtlZeroMemory(&w, sizeof(w));
                mbox_read(ctx, off, &w, min(eh.hdr.size, (UINT32)sizeof(w)));
                apply_windows(ctx, &w, &r);
                source = 2;
            }
            off += eh.hdr.size;
        }
    }

    JsofRegSetULong(ctx, L"WinSource", source);
    JsofRegSetULong(ctx, L"WinCount", r.seen);
    if (!r.outSize || !r.inSize || !in_bar(ctx, r.outOff, r.outSize) || !in_bar(ctx, r.inOff, r.inSize)) {
        JSOF_LOG("illegal mailbox window: out 0x%x/0x%x in 0x%x/0x%x", r.outOff, r.outSize, r.inOff, r.inSize);
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }
    ctx->DspBoxOffset = r.inOff;   ctx->DspBoxSize = r.inSize;
    ctx->HostBoxOffset = r.outOff; ctx->HostBoxSize = r.outSize;
    ctx->StreamBoxOffset = r.stOff; ctx->StreamBoxSize = r.stSize;
    JsofRegSetULong(ctx, L"HostBox", r.outOff);
    JsofRegSetULong(ctx, L"HostBoxSize", r.outSize);
    JsofRegSetULong(ctx, L"DspBox", r.inOff);
    JsofRegSetULong(ctx, L"DspBoxSize", r.inSize);
    return STATUS_SUCCESS;
}

/* Handle (log + ack) a message the DSP initiated, if any. */
static void service_dsp_msg(PJSOF_CONTEXT ctx)
{
    UINT32 hipctdr = JsofDspRead(ctx, CNL_DSP_REG_HIPCTDR);
    if (!(hipctdr & CNL_DSP_REG_HIPCTDR_BUSY)) {
        return;
    }
    UINT32 msg = hipctdr & CNL_DSP_REG_HIPCTDR_MSG_MASK;
    ctx->IpcRxCount++;
    ctx->IpcLastRx = msg;
    if ((hipctdr & 0x0FFFF000) == 0x0DEAD000) {   /* SOF_IPC_PANIC_MAGIC / _MASK */
        JSOF_LOG("DSP PANIC 0x%08x", hipctdr);
    } else if (ctx->IpcRxCount <= 16) {
        struct j_cmd_hdr h = { 0 };
        if (ctx->DspBoxSize) {
            mbox_read(ctx, ctx->DspBoxOffset, &h, sizeof(h));
        }
        JSOF_LOG("ipc rx 0x%08x (mbox cmd 0x%08x size %u)", msg, h.cmd, h.size);
    }
    /* cnl_ipc_host_done */
    JsofDspUpdateBitsForced(ctx, CNL_DSP_REG_HIPCTDR, CNL_DSP_REG_HIPCTDR_BUSY, CNL_DSP_REG_HIPCTDR_BUSY);
    JsofDspUpdateBitsForced(ctx, CNL_DSP_REG_HIPCTDA, CNL_DSP_REG_HIPCTDA_DONE, CNL_DSP_REG_HIPCTDA_DONE);
    if (JsofIpcIrqActive()) {
        JsofDspUpdateBitsForced(ctx, CNL_DSP_REG_HIPCCTL, HDA_DSP_REG_HIPCCTL_BUSY, HDA_DSP_REG_HIPCCTL_BUSY);
    }
}

NTSTATUS JsofIpcTx(_In_ PJSOF_CONTEXT ctx, _In_reads_bytes_(size) const VOID* msg, _In_ UINT32 size,
    _Out_writes_bytes_opt_(replySize) VOID* reply, _In_ UINT32 replySize)
{
    const struct j_cmd_hdr* hdr = (const struct j_cmd_hdr*)msg;
    if (!ctx->HostBoxSize || size < sizeof(*hdr) || size > ctx->HostBoxSize || hdr->size != size) {
        return STATUS_INVALID_PARAMETER;
    }
    ctx->IpcLastCmd = hdr->cmd;

    /* previous host message must be consumed */
    ULONGLONG deadline = KeQueryInterruptTime() + 10ULL * JSOF_IPC_TIMEOUT_US;
    while (JsofDspRead(ctx, CNL_DSP_REG_HIPCIDR) & CNL_DSP_REG_HIPCIDR_BUSY) {
        service_dsp_msg(ctx);
        if (KeQueryInterruptTime() > deadline) {
            JSOF_LOG("ipc tx 0x%08x: HIPCIDR still busy", hdr->cmd);
            return STATUS_DEVICE_BUSY;
        }
        JsofSleepUs(200);
    }

    BOOLEAN useIrq = JsofIpcIrqActive();
    if (useIrq) {
        KeResetEvent(JsofIpcIrqEvent());
        JsofDspUpdateBitsForced(ctx, CNL_DSP_REG_HIPCCTL, HDA_DSP_REG_HIPCCTL_DONE, HDA_DSP_REG_HIPCCTL_DONE);
    }

    /* cnl_ipc_send_msg: message via mailbox, then doorbell */
    mbox_write(ctx, ctx->HostBoxOffset, msg, size);
    KeMemoryBarrier();
    JsofDspWrite(ctx, CNL_DSP_REG_HIPCIDR, CNL_DSP_REG_HIPCIDR_BUSY);

    /*
     * Wait for reply (HIPCIDA.DONE). When IPC interrupts (PPCTL.PIE) are active, block on
     * g_ipcevent instead of spinning; otherwise poll briefly then sleep.
     */
    ULONGLONG start = KeQueryInterruptTime();
    deadline = start + 10ULL * JSOF_IPC_TIMEOUT_US;
    for (;;) {
        if (JsofDspRead(ctx, CNL_DSP_REG_HIPCIDA) & CNL_DSP_REG_HIPCIDA_DONE) {
            break;
        }
        service_dsp_msg(ctx);
        ULONGLONG now = KeQueryInterruptTime();
        if (now > deadline) {
            JSOF_LOG("ipc tx 0x%08x timed out (HIPCIDR 0x%08x HIPCIDA 0x%08x)", hdr->cmd,
                JsofDspRead(ctx, CNL_DSP_REG_HIPCIDR), JsofDspRead(ctx, CNL_DSP_REG_HIPCIDA));
            return STATUS_IO_TIMEOUT;
        }
        if (useIrq && JsofIpcIrqActive()) {
            LARGE_INTEGER wait;
            wait.QuadPart = -(LONGLONG)(deadline - now);
            (void)KeWaitForSingleObject(JsofIpcIrqEvent(), Executive, KernelMode, FALSE, &wait);
            KeResetEvent(JsofIpcIrqEvent());
        } else if (now - start < 30000ULL) {   /* 3 ms in 100 ns units */
            KeStallExecutionProcessor(10);
        } else {
            JsofSleepUs(100);
        }
    }

    /* sof_ipc3_get_reply: reply is in the host box */
    struct j_reply r = { 0 };
    mbox_read(ctx, ctx->HostBoxOffset, &r, sizeof(r));
    NTSTATUS status = STATUS_SUCCESS;
    if (r.error < 0) {
        ctx->IpcLastError = r.error;
        JSOF_LOG("ipc tx 0x%08x: DSP replied error %d", hdr->cmd, r.error);
        status = STATUS_UNSUCCESSFUL;
    } else if (r.hdr.size == 0) {
        JSOF_LOG("ipc tx 0x%08x: empty reply", hdr->cmd);
        status = STATUS_UNSUCCESSFUL;
    } else if (reply && replySize) {
        RtlZeroMemory(reply, replySize);
        if (r.hdr.size > replySize) {
            JSOF_LOG("ipc tx 0x%08x: reply %u > buffer %u", hdr->cmd, r.hdr.size, replySize);
            status = STATUS_BUFFER_OVERFLOW;
        } else {
            mbox_read(ctx, ctx->HostBoxOffset, reply, r.hdr.size);
        }
    }

    /* cnl_ipc_dsp_done: ack the reply and re-enable DONE interrupt */
    JsofDspUpdateBitsForced(ctx, CNL_DSP_REG_HIPCIDA, CNL_DSP_REG_HIPCIDA_DONE, CNL_DSP_REG_HIPCIDA_DONE);
    if (useIrq && JsofIpcIrqActive()) {
        JsofDspUpdateBitsForced(ctx, CNL_DSP_REG_HIPCCTL, HDA_DSP_REG_HIPCCTL_DONE, HDA_DSP_REG_HIPCCTL_DONE);
    }
    return status;
}

/* Send a generated message list (u32 length + bytes, terminated by length 0). */
NTSTATUS JsofIpcSendList(_In_ PJSOF_CONTEXT ctx, _In_ const UINT8* list, _Out_ UINT32* sent)
{
    *sent = 0;
    for (;;) {
        UINT32 len;
        RtlCopyMemory(&len, list, 4);
        list += 4;
        if (len == 0) {
            return STATUS_SUCCESS;
        }
        NTSTATUS status = JsofIpcTx(ctx, list, len, NULL, 0);
        if (!NT_SUCCESS(status)) {
            return status;
        }
        list += len;
        (*sent)++;
    }
}
