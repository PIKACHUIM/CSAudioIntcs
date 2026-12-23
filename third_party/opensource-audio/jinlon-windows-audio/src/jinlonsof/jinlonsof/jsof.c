/*
 * jsof.c - DSP service used by the PortCls driver (jinlonaudio).
 *
 * Start: bus interface -> firmware -> DSP boot -> mailboxes -> pipelines
 *        (7: speakers via SSP1/MAX98357A, optional ChromeOS EQ; 1: headphones via SSP0/RT5682).
 * Per endpoint stream: Prepare (host DMA stream, BDL, SOF page table, DAI_CONFIG HW_PARAMS,
 * PCM_PARAMS) -> Start (host DMA, TRIG_START, codec/amp on) -> Stop (TRIG_STOP, host DMA
 * off, codec/amp off) -> Release (PCM_FREE, DAI_CONFIG HW_FREE, free stream).
 * Same order as Linux SOF.
 */
#include "driver.h"
#include "tplg_spk.h"

#define JSOF_MAX_BDL 256            /* sklhdaudbus BDL is one 4 KB page = 256 entries */

typedef struct _JSOF_EP_CFG {
    UINT32 HostCompId;
    const UINT8* DaiHwFree;         /* DAI_CONFIG blob (216 bytes) with flags = HW_FREE */
    CSAudioEndpointType CsType;
    PCWSTR Name;                    /* registry value prefix */
    BOOLEAN Capture;
    UINT8 DaiGroup;                 /* endpoints sharing one DAI (SSP0: headphones + headset mic) */
} JSOF_EP_CFG;

static const JSOF_EP_CFG g_epcfg[JSOF_EP_COUNT] = {
    { JSOF_PIPE7_HOST_COMP_ID, JSOF_PIPE7_DAI_CONFIG_HW_FREE, CSAudioEndpointTypeSpeaker,   L"Spk",   FALSE, 1 },
    { JSOF_PIPE1_HOST_COMP_ID, JSOF_PIPE1_DAI_CONFIG_HW_FREE, CSAudioEndpointTypeHeadphone, L"Hp",    FALSE, 0 },
    { JSOF_PIPE2_HOST_COMP_ID, JSOF_PIPE2_DAI_CONFIG_HW_FREE, CSAudioEndpointTypeMicJack,   L"HsMic", TRUE,  0 },
    { JSOF_PIPE3_HOST_COMP_ID, JSOF_PIPE3_DAI_CONFIG_HW_FREE, CSAudioEndpointTypeMicArray,  L"Dmic",  TRUE,  2 },
};
C_ASSERT(sizeof(JSOF_PIPE7_DAI_CONFIG_HW_FREE) == sizeof(struct j_dai_config));
C_ASSERT(sizeof(JSOF_PIPE1_DAI_CONFIG_HW_FREE) == sizeof(struct j_dai_config));
C_ASSERT(sizeof(JSOF_PIPE2_DAI_CONFIG_HW_FREE) == sizeof(struct j_dai_config));
C_ASSERT(sizeof(JSOF_PIPE3_DAI_CONFIG_HW_FREE) == sizeof(struct j_dai_config));
C_ASSERT(JSOF_PIPE3_HOST_DIRECTION == 1);
C_ASSERT(JSOF_PIPE2_HOST_DIRECTION == 1);
C_ASSERT(FIELD_OFFSET(struct j_dai_config, flags) == 19);

typedef struct _JSOF_EP {
    BOOLEAN Available;              /* pipeline set up in the DSP */
    BOOLEAN Prepared, DmaRunning, IpcRunning, CodecOn;
    HANDLE Stream;
    UINT8 Tag;
    LONG HwIdx;                     /* HDA stream index (for the DPIB register), -1 = unknown */
    PVOID PageTable;                /* 4 KB contiguous, SOF compressed PFN table */
    ULONG Bytes;
    /* saved stream setup, for restoring after D3 -> D0 or a DSP reset */
    PMDL Mdl;
    ULONG SavedBytes, Rate, Channels, CBits, VBits;
    BOOLEAN NeedRestore;
    ULONG PeriodBytes;              /* IOC interrupt every PeriodBytes (0 = no interrupts) */
    BOOLEAN IocArmed;               /* BDL has IOC bits and the bus ISR hook is registered */
} JSOF_EP;

static PJSOF_CONTEXT g_ctx;
/* KMUTEX (not a guarded/fast mutex): those block special kernel APCs, which synchronous
 * IRPs and synchronous file reads need to complete -> deadlock in 0.3.0/0.3.1. */
static KMUTEX g_lock;              /* serializes IPC users (start/stop/stream) */
static JSOF_EP g_ep[JSOF_EP_COUNT];
static volatile LONG g_ready;

/*
 * Stream interrupts (0.10.0). sklhdaudbus calls our hook first in its ISR, for every
 * interrupt; it enables the stream interrupt (INTCTL.SIE, SD_CTL IOCE) on DMA start and
 * clears SD_STS after our hook returns. We only look at BCIS of our running streams and
 * queue a per-endpoint DPC that calls the PortCls stream (notification events).
 * Registry IrqOff = 1 disables all of it (BDL without IOC, 1 ms timer as before).
 */
#define JSOF_SD_BASE        0x80
#define JSOF_SD_INTERVAL    0x20
#define JSOF_SD_STS         0x03
#define JSOF_SD_BCIS        0x04
#define JSOF_BDL_ALIGN      128
static KDPC g_epdpc[JSOF_EP_COUNT];
static KSPIN_LOCK g_cblock;
static PJSOF_EP_IRQ_CALLBACK g_epcb[JSOF_EP_COUNT];
static PVOID g_epcbctx[JSOF_EP_COUNT];
static volatile LONG g_irqidx[JSOF_EP_COUNT];      /* HDA stream index with IOC armed, -1 = none */
static volatile LONG g_irqcount[JSOF_EP_COUNT];
static PUCHAR volatile g_irqbar;                    /* HDA BAR0 while the hook is registered */
static PUCHAR volatile g_dspbar;                    /* DSP BAR4 while IPC IRQ is enabled */
static KDPC g_ipcdpc;
static KEVENT g_ipcevent;
static volatile LONG g_ipcirqon;
static volatile LONG g_ipcirqcount;
static BOOLEAN g_irqreg;
static BOOLEAN g_timerResActive;
static VOID reg_ep(PJSOF_CONTEXT ctx, ULONG ep, PCWSTR name, ULONG value);

/* Keep 1 ms timer resolution while any stream is active (prevents deep C-state underrun
 * crackles on battery), and release immediately when all streams stop so idle power stays low. */
static VOID update_timer_res_locked(VOID)
{
    BOOLEAN any = FALSE;
    for (ULONG i = 0; i < JSOF_EP_COUNT; i++) {
        if (g_ep[i].DmaRunning) {
            any = TRUE;
            break;
        }
    }
    if (any && !g_timerResActive) {
        (void)ExSetTimerResolution(10000, TRUE);
        g_timerResActive = TRUE;
    } else if (!any && g_timerResActive) {
        (void)ExSetTimerResolution(0, FALSE);
        g_timerResActive = FALSE;
    }
}

BOOLEAN JsofIpcIrqActive(VOID)
{
    return g_ipcirqon != 0;
}

PKEVENT JsofIpcIrqEvent(VOID)
{
    return &g_ipcevent;
}

static KDEFERRED_ROUTINE jsof_ipc_dpc;
static VOID jsof_ipc_dpc(PKDPC Dpc, PVOID Context, PVOID Arg1, PVOID Arg2)
{
    UNREFERENCED_PARAMETER(Dpc);
    UNREFERENCED_PARAMETER(Context);
    UNREFERENCED_PARAMETER(Arg1);
    UNREFERENCED_PARAMETER(Arg2);
    InterlockedIncrement(&g_ipcirqcount);
    KeSetEvent(&g_ipcevent, IO_NO_INCREMENT, FALSE);
}

static VOID ipc_irq_set(PJSOF_CONTEXT ctx, BOOLEAN enable)
{
    if (!ctx || !ctx->PpCap || !ctx->DspBar.Base.Base) {
        return;
    }
    if (enable && g_irqreg && JsofRegGetULong(ctx, L"IpcIrqOff") == 0) {
        g_dspbar = ctx->DspBar.Base.baseptr;
        InterlockedExchange(&g_ipcirqon, 1);
        /* route DSP IPC interrupts to host (PPCTL.PIE = 1) */
        volatile ULONG* ppctl = (volatile ULONG*)(ctx->PpCap + SOF_HDA_REG_PP_PPCTL);
        WRITE_REGISTER_ULONG(ppctl, READ_REGISTER_ULONG(ppctl) | SOF_HDA_PPCTL_PIE);
        JsofRegSetULong(ctx, L"IpcIrqActive", 1);
    } else {
        InterlockedExchange(&g_ipcirqon, 0);
        volatile ULONG* ppctl = (volatile ULONG*)(ctx->PpCap + SOF_HDA_REG_PP_PPCTL);
        WRITE_REGISTER_ULONG(ppctl, READ_REGISTER_ULONG(ppctl) & ~SOF_HDA_PPCTL_PIE);
        g_dspbar = NULL;
        KeSetEvent(&g_ipcevent, IO_NO_INCREMENT, FALSE);
        JsofRegSetULong(ctx, L"IpcIrqActive", 0);
        JsofRegSetULong(ctx, L"IpcIrqCount", (ULONG)g_ipcirqcount);
    }
}

static JSOF_BOOL jsof_isr(PVOID context)
{
    UNREFERENCED_PARAMETER(context);
    JSOF_BOOL ipcHandled = FALSE;

    /* 1. DSP IPC interrupts (mask in HIPCCTL immediately to prevent any level-IRQ storm) */
    PUCHAR dsp = g_dspbar;
    if (g_ipcirqon && dsp) {
        UINT32 adspis = READ_REGISTER_ULONG((volatile ULONG*)(dsp + HDA_DSP_REG_ADSPIS));
        if (adspis != 0xFFFFFFFF && (adspis & HDA_DSP_ADSPIS_IPC)) {
            UINT32 hipcida = READ_REGISTER_ULONG((volatile ULONG*)(dsp + CNL_DSP_REG_HIPCIDA));
            UINT32 hipctdr = READ_REGISTER_ULONG((volatile ULONG*)(dsp + CNL_DSP_REG_HIPCTDR));
            UINT32 mask = 0;
            if (hipcida & CNL_DSP_REG_HIPCIDA_DONE) mask |= HDA_DSP_REG_HIPCCTL_DONE;
            if (hipctdr & CNL_DSP_REG_HIPCTDR_BUSY) mask |= HDA_DSP_REG_HIPCCTL_BUSY;
            if (mask) {
                UINT32 ctl = READ_REGISTER_ULONG((volatile ULONG*)(dsp + CNL_DSP_REG_HIPCCTL));
                WRITE_REGISTER_ULONG((volatile ULONG*)(dsp + CNL_DSP_REG_HIPCCTL), ctl & ~mask);
                (void)KeInsertQueueDpc(&g_ipcdpc, NULL, NULL);
                ipcHandled = TRUE;
            }
        }
    }

    /* 2. HDA stream IOC interrupts */
    PUCHAR bar = g_irqbar;
    if (!bar) {
        return ipcHandled;
    }
    for (ULONG ep = 0; ep < JSOF_EP_COUNT; ep++) {
        LONG idx = g_irqidx[ep];
        if (idx < 0) {
            continue;
        }
        UCHAR sts = READ_REGISTER_UCHAR(bar + JSOF_SD_BASE + JSOF_SD_INTERVAL * (ULONG)idx + JSOF_SD_STS);
        if (sts != 0xFF && (sts & JSOF_SD_BCIS)) {
            (void)KeInsertQueueDpc(&g_epdpc[ep], NULL, NULL);
        }
    }
    return ipcHandled;  /* stream interrupts are cleared and claimed by sklhdaudbus */
}

static KDEFERRED_ROUTINE jsof_ep_dpc;
static VOID jsof_ep_dpc(PKDPC Dpc, PVOID Context, PVOID Arg1, PVOID Arg2)
{
    UNREFERENCED_PARAMETER(Dpc);
    UNREFERENCED_PARAMETER(Arg1);
    UNREFERENCED_PARAMETER(Arg2);
    ULONG ep = (ULONG)(ULONG_PTR)Context;
    InterlockedIncrement(&g_irqcount[ep]);
    KeAcquireSpinLockAtDpcLevel(&g_cblock);
    if (g_epcb[ep]) {
        g_epcb[ep](g_epcbctx[ep]);
    }
    KeReleaseSpinLockFromDpcLevel(&g_cblock);
}

static VOID irq_disarm(ULONG ep)
{
    InterlockedExchange(&g_irqidx[ep], -1);
}

/* Fill (bdl != NULL) or count BDL entries: split at page and period boundaries, IOC at period ends. */
static ULONG bdl_fill(JSOF_BDLE* bdl, PPFN_NUMBER pfns, ULONG bytes, ULONG period)
{
    ULONG n = 0, off = 0;
    while (off < bytes) {
        ULONG end = min((off / PAGE_SIZE + 1) * PAGE_SIZE, bytes);
        UINT32 ioc = 0;
        if (period) {
            ULONG pend = (off / period + 1) * period;
            if (pend <= end) {
                end = pend;
                ioc = 1;
            }
        }
        if (bdl) {
            ULONGLONG pa = ((ULONGLONG)pfns[off / PAGE_SIZE] << PAGE_SHIFT) + (off % PAGE_SIZE);
            bdl[n].addr_l = (UINT32)pa;
            bdl[n].addr_h = (UINT32)(pa >> 32);
            bdl[n].size = end - off;
            bdl[n].ioc = ioc;
        }
        n++;
        off = end;
    }
    return n;
}

NTSTATUS JsofEpSetIrq(_In_ ULONG ep, _In_opt_ PJSOF_EP_IRQ_CALLBACK Callback, _In_opt_ PVOID Context, _In_ ULONG PeriodBytes)
{
    PAGED_CODE();
    if (ep >= JSOF_EP_COUNT) {
        return STATUS_INVALID_PARAMETER;
    }
    KIRQL irql;
    KeAcquireSpinLock(&g_cblock, &irql);
    if (Callback) {
        g_epcb[ep] = Callback;
        g_epcbctx[ep] = Context;
        g_ep[ep].PeriodBytes = PeriodBytes;
    } else if (g_epcbctx[ep] == Context) {
        g_epcb[ep] = NULL;
        g_epcbctx[ep] = NULL;
        g_ep[ep].PeriodBytes = 0;
    }
    KeReleaseSpinLock(&g_cblock, irql);
    if (!Callback) {
        KeFlushQueuedDpcs();    /* no DPC may still be calling into the stream object */
    }
    return STATUS_SUCCESS;
}

BOOLEAN JsofEpIrqArmed(_In_ ULONG ep)
{
    return ep < JSOF_EP_COUNT && g_ep[ep].IocArmed;
}

VOID JsofEpIrqReport(_In_ ULONG ep, _In_ ULONG Mode, _In_ ULONG NoAdvance)
{
    PAGED_CODE();
    PJSOF_CONTEXT ctx = g_ctx;
    if (ep < JSOF_EP_COUNT && ctx) {
        reg_ep(ctx, ep, L"IrqMode", Mode);
        reg_ep(ctx, ep, L"IrqCount", (ULONG)g_irqcount[ep]);
        reg_ep(ctx, ep, L"IrqNoAdvance", NoAdvance);
    }
}

static BOOLEAN dsp_alive(PJSOF_CONTEXT ctx);
static NTSTATUS recover_locked(PJSOF_CONTEXT ctx, BOOLEAN restore);

/* Diagnostics value in the DSP device key (PASSIVE). Used by jack.c. */
VOID JsofDiag(_In_ PCWSTR name, _In_ ULONG value)
{
    PJSOF_CONTEXT ctx = g_ctx;
    if (ctx) {
        JsofRegSetULong(ctx, name, value);
    }
}

static VOID reg_ep(PJSOF_CONTEXT ctx, ULONG ep, PCWSTR name, ULONG value)
{
    WCHAR full[64];
    if (NT_SUCCESS(RtlStringCchPrintfW(full, 64, L"%s%s", g_epcfg[ep].Name, name))) {
        JsofRegSetULong(ctx, full, value);
    }
}

/*
 * Pipelines. Speakers (7) by default with the ChromeOS Jinlon speaker EQ; if the firmware
 * rejects it the DSP is rebooted and the plain pipeline is used (SpeakerEqOff = 1 skips
 * the EQ). Headphones (1) follow; a failure there only disables the headphone endpoint.
 * Called with a freshly booted DSP (mailboxes valid).
 */
static NTSTATUS send_pipelines(PJSOF_CONTEXT ctx, UINT32* sent)
{
    NTSTATUS status;
    *sent = 0;
    g_ep[JSOF_EP_SPK].Available = FALSE;
    g_ep[JSOF_EP_HP].Available = FALSE;
    g_ep[JSOF_EP_HSMIC].Available = FALSE;
    g_ep[JSOF_EP_DMIC].Available = FALSE;

    if (JsofRegGetULong(ctx, L"SpeakerEqOff") == 0) {
        status = JsofIpcSendList(ctx, JSOF_PIPE7_SETUP_EQ, sent);
        JsofRegSetULong(ctx, L"SpkEqSent", *sent);
        if (NT_SUCCESS(status)) {
            JsofRegSetULong(ctx, L"SpeakerEqActive", 1);
            goto headphones;
        }
        JsofRegSetULong(ctx, L"SpkEqCmd", ctx->IpcLastCmd);
        JsofRegSetULong(ctx, L"SpkEqError", (ULONG)ctx->IpcLastError);
        /* half-built pipeline in the DSP: start over without the EQ */
        ctx->DspBooted = TRUE;
        JsofShutdownDsp(ctx);
        status = JsofBootDsp(ctx);
        if (NT_SUCCESS(status) && !NT_SUCCESS(ctx->MailboxStatus)) {
            status = ctx->MailboxStatus;
        }
        if (!NT_SUCCESS(status)) {
            return status;
        }
    }
    JsofRegSetULong(ctx, L"SpeakerEqActive", 0);
    status = JsofIpcSendList(ctx, JSOF_PIPE7_SETUP, sent);
    if (!NT_SUCCESS(status)) {
        return status;
    }

headphones:
    g_ep[JSOF_EP_SPK].Available = TRUE;
    {
        UINT32 hpSent = 0;
        NTSTATUS hs = JsofIpcSendList(ctx, JSOF_PIPE1_SETUP, &hpSent);
        JsofRegSetULong(ctx, L"HpTplgSent", hpSent);
        JsofRegSetULong(ctx, L"HpTplgStatus", (ULONG)hs);
        if (NT_SUCCESS(hs)) {
            g_ep[JSOF_EP_HP].Available = TRUE;
        } else {
            JsofRegSetULong(ctx, L"HpTplgError", (ULONG)ctx->IpcLastError);
        }
    }
    {
        /* headset mic: pipeline 2, SSP0 capture, with 100 Hz HPF EQ (HsMicEqOff = 1 skips it). */
        UINT32 micSent = 0;
        NTSTATUS ms = STATUS_UNSUCCESSFUL;
        if (JsofRegGetULong(ctx, L"HsMicEqOff") == 0) {
            ms = JsofIpcSendList(ctx, JSOF_PIPE2_SETUP_EQ, &micSent);
            JsofRegSetULong(ctx, L"HsMicEqSent", micSent);
            if (NT_SUCCESS(ms)) {
                JsofRegSetULong(ctx, L"HsMicEqActive", 1);
                JsofRegSetULong(ctx, L"HsMicTplgSent", micSent);
                JsofRegSetULong(ctx, L"HsMicTplgStatus", (ULONG)ms);
                g_ep[JSOF_EP_HSMIC].Available = TRUE;
                goto hsmic_done;
            }
            JsofRegSetULong(ctx, L"HsMicEqError", (ULONG)ctx->IpcLastError);
        }
        JsofRegSetULong(ctx, L"HsMicEqActive", 0);
        ms = JsofIpcSendList(ctx, JSOF_PIPE2_SETUP, &micSent);
        JsofRegSetULong(ctx, L"HsMicTplgSent", micSent);
        JsofRegSetULong(ctx, L"HsMicTplgStatus", (ULONG)ms);
        if (NT_SUCCESS(ms)) {
            g_ep[JSOF_EP_HSMIC].Available = TRUE;
        } else {
            JsofRegSetULong(ctx, L"HsMicTplgError", (ULONG)ctx->IpcLastError);
        }
    hsmic_done:;
    }
    {
        /* built-in DMIC: pipeline 3, with 100 Hz HPF EQ (DmicEqOff = 1 skips it). */
        UINT32 dmSent = 0;
        NTSTATUS ds = STATUS_UNSUCCESSFUL;
        if (JsofRegGetULong(ctx, L"DmicEqOff") == 0) {
            ds = JsofIpcSendList(ctx, JSOF_PIPE3_SETUP_EQ, &dmSent);
            JsofRegSetULong(ctx, L"DmicEqSent", dmSent);
            if (NT_SUCCESS(ds)) {
                JsofRegSetULong(ctx, L"DmicEqActive", 1);
                JsofRegSetULong(ctx, L"DmicTplgSent", dmSent);
                JsofRegSetULong(ctx, L"DmicTplgStatus", (ULONG)ds);
                g_ep[JSOF_EP_DMIC].Available = TRUE;
                goto dmic_done;
            }
            JsofRegSetULong(ctx, L"DmicEqError", (ULONG)ctx->IpcLastError);
        }
        JsofRegSetULong(ctx, L"DmicEqActive", 0);
        ds = JsofIpcSendList(ctx, JSOF_PIPE3_SETUP, &dmSent);
        JsofRegSetULong(ctx, L"DmicTplgSent", dmSent);
        JsofRegSetULong(ctx, L"DmicTplgStatus", (ULONG)ds);
        if (NT_SUCCESS(ds)) {
            g_ep[JSOF_EP_DMIC].Available = TRUE;
        } else {
            JsofRegSetULong(ctx, L"DmicTplgError", (ULONG)ctx->IpcLastError);
        }
    dmic_done:;
    }
    return STATUS_SUCCESS;
}

/* ---------------- bus interface via IRP_MN_QUERY_INTERFACE ---------------- */

static IO_COMPLETION_ROUTINE qi_complete;
static NTSTATUS qi_complete(PDEVICE_OBJECT DeviceObject, PIRP Irp, PVOID Context)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    UNREFERENCED_PARAMETER(Irp);
    KeSetEvent((PKEVENT)Context, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;   /* we free the IRP ourselves */
}

static NTSTATUS query_bus_interface(PDEVICE_OBJECT pdo, PADSP_BUS_INTERFACE out)
{
    KEVENT ev;
    KeInitializeEvent(&ev, NotificationEvent, FALSE);
    RtlZeroMemory(out, sizeof(*out));

    /*
     * Send straight to the PDO (the sklhdaudbus child that implements the interface).
     * Sending to the top of the stack would re-enter PortCls, which is busy processing
     * the very START_DEVICE we are called from -> deadlock (seen in 0.3.0).
     * The IRP is allocated by us and completed through our own completion routine, so
     * no APC to this thread is needed (APC-dependent completion deadlocked 0.3.1).
     */
    PDEVICE_OBJECT top = pdo;
    ObReferenceObject(top);
    PIRP irp = IoAllocateIrp(top->StackSize, FALSE);
    if (!irp) {
        ObDereferenceObject(top);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    irp->IoStatus.Information = 0;
    PIO_STACK_LOCATION sl = IoGetNextIrpStackLocation(irp);
    sl->MajorFunction = IRP_MJ_PNP;
    sl->MinorFunction = IRP_MN_QUERY_INTERFACE;
    sl->Parameters.QueryInterface.InterfaceType = &GUID_ADSP_BUS_INTERFACE;
    sl->Parameters.QueryInterface.Size = sizeof(ADSP_BUS_INTERFACE);
    sl->Parameters.QueryInterface.Version = 1;
    sl->Parameters.QueryInterface.Interface = (PINTERFACE)out;
    sl->Parameters.QueryInterface.InterfaceSpecificData = NULL;

    IoSetCompletionRoutine(irp, qi_complete, &ev, TRUE, TRUE, TRUE);

    (void)IoCallDriver(top, irp);
    (void)KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, NULL);
    NTSTATUS status = irp->IoStatus.Status;
    IoFreeIrp(irp);
    ObDereferenceObject(top);
    return status;
}

/* ---------------- start / stop ---------------- */

static NTSTATUS start_locked(PJSOF_CONTEXT ctx)
{
    NTSTATUS status = query_bus_interface(ctx->Pdo, &ctx->Bus);
    if (!NT_SUCCESS(status) || ctx->Bus.Size < sizeof(ADSP_BUS_INTERFACE) || !ctx->Bus.GetResources) {
        JSOF_LOG("ADSP bus interface query failed 0x%x (size %u)", status, ctx->Bus.Size);
        return NT_SUCCESS(status) ? STATUS_REVISION_MISMATCH : status;
    }
    ctx->BusAcquired = TRUE;
    JsofReportStage(ctx, JsofStageInterface, STATUS_SUCCESS);

    NHLT_INFO nhlt = { 0 };
    BUS_INTERFACE_STANDARD pciConfig = { 0 };
    PVOID ppcap = NULL;
    status = ctx->Bus.GetResources(ctx->Bus.Context, &ctx->HdaBar, &ctx->DspBar, &ppcap, &nhlt, &pciConfig);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    ctx->PpCap = (PUINT8)ppcap;
    if (!ctx->DspBar.Base.Base || ctx->DspBar.Len < 0x100000 || !ctx->PpCap) {
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }
    JsofReportStage(ctx, JsofStageResources, STATUS_SUCCESS);

    status = JsofLoadFirmwareFile(ctx);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    JsofReportStage(ctx, JsofStageFirmwareFile, STATUS_SUCCESS);

    status = JsofCsAudioInit(&ctx->CsAudio);
    JsofRegSetULong(ctx, L"CsAudioStatus", (ULONG)status);

    /*
     * Boot guard: if the previous DSP bring-up never finished (crash/hang), skip the DSP
     * this time so Windows can boot; the flag is cleared by a successful bring-up or by
     * deleting the "BootGuard" value.
     */
    if (JsofRegGetULong(ctx, L"BootGuard") != 0) {
        JSOF_LOG("previous DSP bring-up did not complete; DSP disabled (clear BootGuard to retry)");
        JsofRegSetULong(ctx, L"BootGuardTripped", 1);
        return STATUS_RETRY;
    }
    status = JsofRegSetULongFlush(ctx, L"BootGuard", 1);
    if (!NT_SUCCESS(status)) {
        return status;
    }

    if (NT_SUCCESS(ctx->Bus.SetDSPPowerState(ctx->Bus.Context, PowerDeviceD0))) {
        ctx->PowerReferenced = TRUE;
    }
    status = JsofBootDsp(ctx);
    if (NT_SUCCESS(status) && !NT_SUCCESS(ctx->MailboxStatus)) {
        status = ctx->MailboxStatus;
    }
    if (NT_SUCCESS(status)) {
        UINT32 sent = 0;
        status = send_pipelines(ctx, &sent);
        JsofRegSetULong(ctx, L"SpkTplgSent", sent);
        if (!NT_SUCCESS(status)) {
            JSOF_LOG("pipeline setup failed at message %u (cmd 0x%08x, err %d)", sent, ctx->IpcLastCmd, ctx->IpcLastError);
            JsofRegSetULong(ctx, L"IpcLastCmd", ctx->IpcLastCmd);
            JsofRegSetULong(ctx, L"IpcLastError", (ULONG)ctx->IpcLastError);
        }
    }
    /* bring-up finished (successfully or with a clean error): disarm the guard */
    (void)JsofRegSetULongFlush(ctx, L"BootGuard", 0);
    return status;
}

static VOID free_ctx(PJSOF_CONTEXT ctx)
{
    if (g_timerResActive) {
        (void)ExSetTimerResolution(0, FALSE);
        g_timerResActive = FALSE;
    }
    ipc_irq_set(ctx, FALSE);
    if (g_irqreg) {
        g_irqbar = NULL;
        for (ULONG i = 0; i < JSOF_EP_COUNT; i++) irq_disarm(i);
        (void)ctx->Bus.UnregisterInterrupt(ctx->Bus.Context);
        g_irqreg = FALSE;
        KeFlushQueuedDpcs();
    }
    JsofShutdownDsp(ctx);
    JsofCsAudioDeinit(&ctx->CsAudio);
    if (ctx->PowerReferenced) {
        (void)ctx->Bus.SetDSPPowerState(ctx->Bus.Context, PowerDeviceD3);
        ctx->PowerReferenced = FALSE;
    }
    if (ctx->ClBuffer) {
        MmFreeContiguousMemory(ctx->ClBuffer);
    }
    if (ctx->FwData) {
        ExFreePoolWithTag(ctx->FwData, JSOF_POOL_TAG);
    }
    if (ctx->BusAcquired && ctx->Bus.InterfaceDereference) {
        ctx->Bus.InterfaceDereference(ctx->Bus.Context);
    }
    ExFreePoolWithTag(ctx, JSOF_POOL_TAG);
}

NTSTATUS JsofStart(_In_ PDEVICE_OBJECT Pdo)
{
    PAGED_CODE();
    static BOOLEAN lockInit = FALSE;
    if (!lockInit) {
        KeInitializeMutex(&g_lock, 0);
        KeInitializeSpinLock(&g_cblock);
        KeInitializeEvent(&g_ipcevent, NotificationEvent, FALSE);
        KeInitializeDpc(&g_ipcdpc, jsof_ipc_dpc, NULL);
        KeSetImportanceDpc(&g_ipcdpc, HighImportance);
        for (ULONG i = 0; i < JSOF_EP_COUNT; i++) {
            KeInitializeDpc(&g_epdpc[i], jsof_ep_dpc, (PVOID)(ULONG_PTR)i);
            KeSetImportanceDpc(&g_epdpc[i], HighImportance);
            g_irqidx[i] = -1;
        }
        lockInit = TRUE;
    }
    (void)KeWaitForSingleObject(&g_lock, Executive, KernelMode, FALSE, NULL);
    NTSTATUS status = STATUS_SUCCESS;
    if (g_ctx) {
        goto out;   /* already started */
    }
    PJSOF_CONTEXT ctx = (PJSOF_CONTEXT)ExAllocatePool2(POOL_FLAG_NON_PAGED, sizeof(JSOF_CONTEXT), JSOF_POOL_TAG);
    if (!ctx) {
        status = STATUS_INSUFFICIENT_RESOURCES;
        goto out;
    }
    ctx->Pdo = Pdo;
    {
        /* keep the stream callbacks/periods registered by PortCls streams across restarts */
        ULONG period[JSOF_EP_COUNT];
        for (ULONG i = 0; i < JSOF_EP_COUNT; i++) period[i] = g_ep[i].PeriodBytes;
        RtlZeroMemory(g_ep, sizeof(g_ep));
        for (ULONG i = 0; i < JSOF_EP_COUNT; i++) { g_ep[i].HwIdx = -1; g_ep[i].PeriodBytes = period[i]; }
    }
    status = start_locked(ctx);
    JsofRegSetULong(ctx, L"StartStatus", (ULONG)status);
    if (NT_SUCCESS(status)) {
        /* stream interrupts: optional, any failure just keeps the 1 ms timer */
        g_irqreg = FALSE;
        if (JsofRegGetULong(ctx, L"IrqOff") == 0 && ctx->Bus.RegisterInterrupt && ctx->Bus.UnregisterInterrupt &&
            ctx->HdaBar.Base.Base) {
            g_irqbar = ctx->HdaBar.Base.baseptr;
            NTSTATUS is = ctx->Bus.RegisterInterrupt(ctx->Bus.Context, jsof_isr, ctx);
            JsofRegSetULong(ctx, L"IrqRegStatus", (ULONG)is);
            g_irqreg = NT_SUCCESS(is);
            if (!g_irqreg) {
                g_irqbar = NULL;
            } else {
                ipc_irq_set(ctx, TRUE);
            }
        } else {
            JsofRegSetULong(ctx, L"IrqRegStatus", (ULONG)STATUS_NOT_SUPPORTED);
        }
        g_ctx = ctx;
        InterlockedExchange(&g_ready, 1);
        JSOF_LOG("DSP ready, pipelines set up");
    } else {
        JSOF_LOG("DSP start failed 0x%x", status);
        free_ctx(ctx);
    }
out:
    KeReleaseMutex(&g_lock, FALSE);
    return status;
}

VOID JsofStop(VOID)
{
    PAGED_CODE();
    if (!g_ctx) {
        return;
    }
    for (ULONG ep = 0; ep < JSOF_EP_COUNT; ep++) {
        (void)JsofEpStop(ep);
        JsofEpRelease(ep);
    }
    (void)KeWaitForSingleObject(&g_lock, Executive, KernelMode, FALSE, NULL);
    InterlockedExchange(&g_ready, 0);
    PJSOF_CONTEXT ctx = g_ctx;
    g_ctx = NULL;
    if (ctx) {
        free_ctx(ctx);
    }
    KeReleaseMutex(&g_lock, FALSE);
}

BOOLEAN JsofIsReady(VOID)
{
    return g_ready != 0;
}

BOOLEAN JsofEpAvailable(_In_ ULONG ep)
{
    return ep < JSOF_EP_COUNT && g_ctx && g_ep[ep].Available;
}

/* ---------------- endpoint streams ---------------- */

static NTSTATUS stream_cmd(PJSOF_CONTEXT ctx, ULONG ep, UINT32 cmd)
{
    struct j_stream s;
    RtlZeroMemory(&s, sizeof(s));
    s.hdr.size = sizeof(s);
    s.hdr.cmd = SOF_IPC_GLB_STREAM_MSG | cmd;
    s.comp_id = g_epcfg[ep].HostCompId;
    return JsofIpcTx(ctx, &s, sizeof(s), NULL, 0);
}

static NTSTATUS dai_config(PJSOF_CONTEXT ctx, ULONG ep, UINT8 flags)
{
    struct j_dai_config dc;
    RtlCopyMemory(&dc, g_epcfg[ep].DaiHwFree, sizeof(dc));
    dc.flags = flags;
    return JsofIpcTx(ctx, &dc, sizeof(dc), NULL, 0);
}

static VOID codec(PJSOF_CONTEXT ctx, ULONG ep, BOOLEAN on)
{
    JSOF_EP* e = &g_ep[ep];
    if (on != e->CodecOn) {
        JsofCsAudioNotify(&ctx->CsAudio, g_epcfg[ep].CsType, on ? CSAudioEndpointStart : CSAudioEndpointStop);
        e->CodecOn = on;
    }
}

static VOID free_host_stream(PJSOF_CONTEXT ctx, JSOF_EP* e)
{
    irq_disarm((ULONG)(e - g_ep));
    e->IocArmed = FALSE;
    if (e->Stream) {
        (void)ctx->Bus.CleanupDSP(ctx->Bus.Context, e->Stream);
        (void)ctx->Bus.FreeStream(ctx->Bus.Context, e->Stream);
        e->Stream = NULL;
    }
    if (e->PageTable) {
        MmFreeContiguousMemory(e->PageTable);
        e->PageTable = NULL;
    }
    e->Bytes = 0;
    e->HwIdx = -1;
}

/* Another prepared endpoint on the same DAI (e.g. headphones while the headset mic opens)? */
static BOOLEAN dai_shared_busy(ULONG ep)
{
    for (ULONG i = 0; i < JSOF_EP_COUNT; i++) {
        if (i != ep && g_epcfg[i].DaiGroup == g_epcfg[ep].DaiGroup && g_ep[i].Prepared) {
            return TRUE;
        }
    }
    return FALSE;
}

static VOID release_locked(PJSOF_CONTEXT ctx, ULONG ep)
{
    JSOF_EP* e = &g_ep[ep];
    if (e->Prepared) {
        (void)stream_cmd(ctx, ep, SOF_IPC_STREAM_PCM_FREE);
        e->Prepared = FALSE;
        /* the last user of the DAI frees it; HW_FREE would stop the other direction too */
        if (!dai_shared_busy(ep)) {
            (void)dai_config(ctx, ep, SOF_DAI_CONFIG_FLAGS_HW_FREE);
        }
    }
    free_host_stream(ctx, e);
}

/* Called with g_lock held and a booted DSP. */
static NTSTATUS prepare_locked(PJSOF_CONTEXT ctx, ULONG ep, PMDL Mdl, ULONG BufferBytes, ULONG Rate,
                               ULONG Channels, ULONG ContainerBits, ULONG ValidBits)
{
    JSOF_EP* e = &g_ep[ep];
    NTSTATUS status = STATUS_DEVICE_NOT_READY;
    release_locked(ctx, ep);
    if (!e->Available) {
        goto out;
    }

    ULONG pages = (BufferBytes + PAGE_SIZE - 1) / PAGE_SIZE;
    if (pages > JSOF_MAX_BDL || MmGetMdlByteOffset(Mdl) != 0 || MmGetMdlByteCount(Mdl) < BufferBytes) {
        status = STATUS_INVALID_BUFFER_SIZE;
        goto out;
    }

    /* SOF page table */
    {
        PHYSICAL_ADDRESS low = { 0 }, high, skip = { 0 };
        high.QuadPart = MAXULONG32;
        e->PageTable = MmAllocateContiguousNodeMemory(PAGE_SIZE, low, high, skip, PAGE_READWRITE | PAGE_NOCACHE, MM_ANY_NODE_OK);
        if (!e->PageTable) {
            status = STATUS_INSUFFICIENT_RESOURCES;
            goto out;
        }
        RtlZeroMemory(e->PageTable, PAGE_SIZE);
    }
    PPFN_NUMBER pfns = MmGetMdlPfnArray(Mdl);
    for (ULONG i = 0; i < pages; i++) {
        UINT32 pfn = (UINT32)pfns[i];
        PUINT8 pt = (PUINT8)e->PageTable + ((5 * i) >> 1);
        UINT32 v = (i & 1) ? ((pt[0] & 0xf) | (pfn << 4)) : pfn;
        RtlCopyMemory(pt, &v, 4);
    }

    /* HDA host DMA stream */
    ULONG period = e->PeriodBytes;
    if (!g_irqreg || !period || (period % JSOF_BDL_ALIGN) || (BufferBytes % period) || period > BufferBytes ||
        bdl_fill(NULL, pfns, BufferBytes, period) > JSOF_MAX_BDL) {
        period = 0;     /* no IOC: PortCls stream keeps its 1 ms timer */
    }
    ULONG entries = bdl_fill(NULL, pfns, BufferBytes, period);
    reg_ep(ctx, ep, L"BdlEntries", entries);
    reg_ep(ctx, ep, L"IrqPeriod", period);
    HDAUDIO_STREAM_FORMAT fmt = { 0 };
    fmt.SampleRate = Rate;
    fmt.ValidBitsPerSample = (USHORT)ValidBits;
    fmt.ContainerSize = (USHORT)ContainerBits;
    fmt.NumberOfChannels = (USHORT)Channels;
    status = g_epcfg[ep].Capture ?
        ctx->Bus.GetCaptureStream(ctx->Bus.Context, fmt, &e->Stream, &e->Tag) :
        ctx->Bus.GetRenderStream(ctx->Bus.Context, fmt, &e->Stream, &e->Tag);
    if (!NT_SUCCESS(status)) {
        e->Stream = NULL;
        goto out;
    }
    JSOF_BDLE* bdl = NULL;
    status = ctx->Bus.PrepareDSP(ctx->Bus.Context, e->Stream, BufferBytes, (int)entries, (PVOID*)&bdl);
    if (!NT_SUCCESS(status) || !bdl) {
        if (NT_SUCCESS(status)) status = STATUS_UNSUCCESSFUL;
        goto out;
    }
    (void)bdl_fill(bdl, pfns, BufferBytes, period);
    e->IocArmed = (period != 0);
    KeMemoryBarrier();
    ctx->Bus.DSPDisableSPIB(ctx->Bus.Context, e->Stream);

    /*
     * DAI_CONFIG(HW_PARAMS) on every stream open, like Linux (BE hw_params). Releasing a
     * stream sends DAI_CONFIG(HW_FREE); without re-sending HW_PARAMS the next stream ran
     * the SSP with a freed config -> crackles after idle periods (fixed in 0.4.2).
     */
    /* first user of a shared DAI configures it; re-configuring a running SSP would glitch */
    status = dai_shared_busy(ep) ? STATUS_SUCCESS : dai_config(ctx, ep, SOF_DAI_CONFIG_FLAGS_HW_PARAMS);
    reg_ep(ctx, ep, L"DaiCfgStatus", (ULONG)status);
    if (!NT_SUCCESS(status)) {
        goto out;
    }

    /* PCM_PARAMS */
    {
        struct j_pcm_params p;
        struct j_pcm_params_reply rep;
        RtlZeroMemory(&p, sizeof(p));
        p.hdr.size = sizeof(p);
        p.hdr.cmd = SOF_IPC_GLB_STREAM_MSG | SOF_IPC_STREAM_PCM_PARAMS;
        p.comp_id = g_epcfg[ep].HostCompId;
        p.params.hdr.size = sizeof(p.params);
        p.params.buffer.phy_addr = MmGetPhysicalAddress(e->PageTable).LowPart;
        p.params.buffer.pages = pages;
        p.params.buffer.size = BufferBytes;
        p.params.direction = g_epcfg[ep].Capture ? SOF_IPC_STREAM_CAPTURE : SOF_IPC_STREAM_PLAYBACK;
        p.params.frame_fmt = SOF_IPC_FRAME_S32_LE;
        p.params.buffer_fmt = SOF_IPC_BUFFER_INTERLEAVED;
        p.params.rate = Rate;
        p.params.stream_tag = e->Tag;
        p.params.channels = (UINT16)Channels;
        p.params.sample_valid_bytes = (UINT16)(ValidBits / 8);
        p.params.sample_container_bytes = (UINT16)(ContainerBits / 8);
        p.params.host_period_bytes = BufferBytes / 2;
        p.params.no_stream_position = 1;
        status = JsofIpcTx(ctx, &p, sizeof(p), &rep, sizeof(rep));
        reg_ep(ctx, ep, L"ParamsStatus", (ULONG)status);
        reg_ep(ctx, ep, L"BufferBytes", BufferBytes);
        if (!NT_SUCCESS(status)) {
            reg_ep(ctx, ep, L"IpcError", (ULONG)ctx->IpcLastError);
            goto out;
        }
    }
    e->Prepared = TRUE;
    e->Bytes = BufferBytes;
    /*
     * sklhdaudbus numbers streams: capture first (ISS of them, GCAP[11:8]), then playback,
     * playback tags 1..N in order -> playback stream index = ISS + tag - 1.
     */
    {
        UINT16 gcap = READ_REGISTER_USHORT((volatile USHORT*)ctx->HdaBar.Base.baseptr);
        ULONG iss = (gcap >> 8) & 0xF, oss = (gcap >> 12) & 0xF;
        if (g_epcfg[ep].Capture) {
            /* capture tags 1..ISS map to stream indexes 0..ISS-1 */
            e->HwIdx = (e->Tag >= 1 && e->Tag <= iss) ? (LONG)(e->Tag - 1) : -1;
        } else {
            e->HwIdx = (e->Tag >= 1 && e->Tag <= oss) ? (LONG)(iss + e->Tag - 1) : -1;
        }
        reg_ep(ctx, ep, L"HwIdx", (ULONG)e->HwIdx);
    }

out:
    reg_ep(ctx, ep, L"PrepareStatus", (ULONG)status);   /* diagnostics: reached prepare at all? */
    reg_ep(ctx, ep, L"PrepareFmt", (Rate / 100) << 16 | Channels << 8 | ContainerBits);
    if (!NT_SUCCESS(status)) {
        release_locked(ctx, ep);
    }
    return status;
}

NTSTATUS JsofEpPrepare(_In_ ULONG ep, _In_ PMDL Mdl, _In_ ULONG BufferBytes, _In_ ULONG Rate, _In_ ULONG Channels,
                       _In_ ULONG ContainerBits, _In_ ULONG ValidBits)
{
    PAGED_CODE();
    if (ep >= JSOF_EP_COUNT) {
        return STATUS_INVALID_PARAMETER;
    }
    if (!Mdl || !BufferBytes || Rate != 48000 || Channels != 2 || ContainerBits != 32 || ValidBits != 32) {
        return STATUS_NOT_SUPPORTED;      /* only the tested format for now */
    }
    (void)KeWaitForSingleObject(&g_lock, Executive, KernelMode, FALSE, NULL);
    PJSOF_CONTEXT ctx = g_ctx;
    JSOF_EP* e = &g_ep[ep];
    NTSTATUS status = STATUS_DEVICE_NOT_READY;
    if (ctx) {
        /* remember everything needed to re-create the stream after a power cycle */
        e->Mdl = Mdl;
        e->SavedBytes = BufferBytes;
        e->Rate = Rate;
        e->Channels = Channels;
        e->CBits = ContainerBits;
        e->VBits = ValidBits;

        if (!dsp_alive(ctx)) {
            /* DSP lost its state (or never came back): reboot it and prepare in one go */
            status = recover_locked(ctx, TRUE);
            if (NT_SUCCESS(status) && !e->Prepared) {
                status = STATUS_DEVICE_NOT_READY;
            }
        } else {
            status = prepare_locked(ctx, ep, Mdl, BufferBytes, Rate, Channels, ContainerBits, ValidBits);
            if (!NT_SUCCESS(status) && e->Available) {
                /* DSP rejected/ignored PCM_PARAMS: assume it was reset, recover once */
                status = recover_locked(ctx, TRUE);
                if (NT_SUCCESS(status) && !e->Prepared) {
                    status = STATUS_DEVICE_NOT_READY;
                }
            }
        }
        if (!NT_SUCCESS(status)) {
            e->Mdl = NULL;
            e->SavedBytes = 0;
        }
    }
    KeReleaseMutex(&g_lock, FALSE);
    return status;
}

NTSTATUS JsofEpStart(_In_ ULONG ep)
{
    PAGED_CODE();
    if (ep >= JSOF_EP_COUNT) {
        return STATUS_INVALID_PARAMETER;
    }
    (void)KeWaitForSingleObject(&g_lock, Executive, KernelMode, FALSE, NULL);
    PJSOF_CONTEXT ctx = g_ctx;
    JSOF_EP* e = &g_ep[ep];
    NTSTATUS status = STATUS_DEVICE_NOT_READY;
    if (ctx && e->IpcRunning) {
        status = STATUS_SUCCESS;
    } else if (ctx && (e->Prepared || e->Mdl)) {
        /* DSP reset behind our back (no power callback)? rebuild before starting */
        if (!dsp_alive(ctx) || !e->Prepared) {
            status = recover_locked(ctx, TRUE);
            if (!NT_SUCCESS(status) || !e->Prepared) {
                if (NT_SUCCESS(status)) status = STATUS_DEVICE_NOT_READY;
                goto out;
            }
        }
        for (int attempt = 0; attempt < 2; attempt++) {
            codec(ctx, ep, TRUE);
            if (e->IocArmed && e->HwIdx >= 0) {
                InterlockedExchange(&g_irqidx[ep], e->HwIdx);
            }
            ctx->Bus.TriggerDSP(ctx->Bus.Context, e->Stream, TRUE);
            e->DmaRunning = TRUE;
            status = stream_cmd(ctx, ep, SOF_IPC_STREAM_TRIG_START);
            if (NT_SUCCESS(status)) {
                e->IpcRunning = TRUE;
                update_timer_res_locked();
                break;
            }
            irq_disarm(ep);
            ctx->Bus.TriggerDSP(ctx->Bus.Context, e->Stream, FALSE);
            e->DmaRunning = FALSE;
            reg_ep(ctx, ep, L"StartError", (ULONG)ctx->IpcLastError);
            if (attempt == 0) {
                /* e.g. -EINVAL after the DSP silently lost the pipeline: rebuild, retry once */
                status = recover_locked(ctx, TRUE);
                if (!NT_SUCCESS(status) || !e->Prepared) {
                    if (NT_SUCCESS(status)) status = STATUS_DEVICE_NOT_READY;
                    break;
                }
            }
        }
    }
out:
    KeReleaseMutex(&g_lock, FALSE);
    return status;
}

static VOID stop_locked(PJSOF_CONTEXT ctx, ULONG ep)
{
    JSOF_EP* e = &g_ep[ep];
    irq_disarm(ep);
    if (e->IpcRunning) {
        (void)stream_cmd(ctx, ep, SOF_IPC_STREAM_TRIG_STOP);
        e->IpcRunning = FALSE;
    }
    if (e->DmaRunning) {
        ctx->Bus.TriggerDSP(ctx->Bus.Context, e->Stream, FALSE);
        e->DmaRunning = FALSE;
    }
    update_timer_res_locked();
    codec(ctx, ep, FALSE);
}

NTSTATUS JsofEpStop(_In_ ULONG ep)
{
    PAGED_CODE();
    if (ep >= JSOF_EP_COUNT) {
        return STATUS_INVALID_PARAMETER;
    }
    (void)KeWaitForSingleObject(&g_lock, Executive, KernelMode, FALSE, NULL);
    if (g_ctx) {
        stop_locked(g_ctx, ep);
    }
    KeReleaseMutex(&g_lock, FALSE);
    return STATUS_SUCCESS;
}

VOID JsofEpRelease(_In_ ULONG ep)
{
    PAGED_CODE();
    if (ep >= JSOF_EP_COUNT) {
        return;
    }
    (void)KeWaitForSingleObject(&g_lock, Executive, KernelMode, FALSE, NULL);
    if (g_ctx) {
        release_locked(g_ctx, ep);
    }
    g_ep[ep].Mdl = NULL;
    g_ep[ep].SavedBytes = 0;
    g_ep[ep].NeedRestore = FALSE;
    KeReleaseMutex(&g_lock, FALSE);
}

/* ---------------- self-recovery ---------------- */

/* Forget host-side streams without talking to the DSP (its state is unknown). */
static VOID drop_streams_nodsp(PJSOF_CONTEXT ctx)
{
    for (ULONG ep = 0; ep < JSOF_EP_COUNT; ep++) {
        JSOF_EP* e = &g_ep[ep];
        irq_disarm(ep);
        if (e->DmaRunning && e->Stream) {
            ctx->Bus.TriggerDSP(ctx->Bus.Context, e->Stream, FALSE);
        }
        e->DmaRunning = FALSE;
        e->IpcRunning = FALSE;
        codec(ctx, ep, FALSE);
        e->Prepared = FALSE;
        free_host_stream(ctx, e);
    }
    update_timer_res_locked();
}

/* Boot the DSP, send the pipelines, and re-create the saved streams if requested. */
static NTSTATUS boot_and_restore_locked(PJSOF_CONTEXT ctx, BOOLEAN restore)
{
    ipc_irq_set(ctx, FALSE);
    NTSTATUS status = JsofBootDsp(ctx);
    if (NT_SUCCESS(status) && !NT_SUCCESS(ctx->MailboxStatus)) {
        status = ctx->MailboxStatus;
    }
    if (NT_SUCCESS(status)) {
        ipc_irq_set(ctx, TRUE);
        UINT32 sent = 0;
        status = send_pipelines(ctx, &sent);
    }
    if (NT_SUCCESS(status)) {
        InterlockedExchange(&g_ready, 1);
        for (ULONG ep = 0; ep < JSOF_EP_COUNT && restore; ep++) {
            JSOF_EP* e = &g_ep[ep];
            if (e->Mdl && e->SavedBytes) {
                NTSTATUS s = prepare_locked(ctx, ep, e->Mdl, e->SavedBytes, e->Rate, e->Channels, e->CBits, e->VBits);
                reg_ep(ctx, ep, L"RestoreStatus", (ULONG)s);
            }
        }
    }
    return status;
}

/* Core 0 powered and running? (cleared when the platform power-gated the DSP) */
static BOOLEAN dsp_alive(PJSOF_CONTEXT ctx)
{
    if (!ctx->DspBooted) {
        return FALSE;
    }
    UINT32 adspcs = JsofDspRead(ctx, HDA_DSP_REG_ADSPCS);
    return (adspcs != 0xFFFFFFFF) && (adspcs & HDA_DSP_ADSPCS_CPA_MASK(CNL_INIT_CORE_MASK)) &&
           !(adspcs & HDA_DSP_ADSPCS_CRST_MASK(CNL_INIT_CORE_MASK));
}

/*
 * Full recovery: used when the DSP lost its state behind our back (e.g. a short
 * system sleep without a PortCls power callback) - cold boot it again and restore
 * the pipelines and the prepared streams.
 */
static NTSTATUS recover_locked(PJSOF_CONTEXT ctx, BOOLEAN restore)
{
    drop_streams_nodsp(ctx);
    InterlockedExchange(&g_ready, 0);
    ipc_irq_set(ctx, FALSE);
    ctx->DspBooted = TRUE;          /* force JsofShutdownDsp to reset the cores */
    JsofShutdownDsp(ctx);
    NTSTATUS status = boot_and_restore_locked(ctx, restore);
    JsofRegSetULong(ctx, L"RecoverCount", JsofRegGetULong(ctx, L"RecoverCount") + 1);
    JsofRegSetULong(ctx, L"RecoverStatus", (ULONG)status);
    return status;
}

/* ---------------- device power (called from CAdapterCommon::PowerChangeState, PASSIVE) ---------------- */

VOID JsofPowerDown(VOID)
{
    PAGED_CODE();
    (void)KeWaitForSingleObject(&g_lock, Executive, KernelMode, FALSE, NULL);
    PJSOF_CONTEXT ctx = g_ctx;
    if (ctx && ctx->DspBooted) {
        for (ULONG ep = 0; ep < JSOF_EP_COUNT; ep++) {
            JSOF_EP* e = &g_ep[ep];
            stop_locked(ctx, ep);     /* PortCls already paused running streams; make sure */
            e->NeedRestore = e->Prepared && e->Mdl != NULL;
            release_locked(ctx, ep);  /* keep the saved setup */
        }
        InterlockedExchange(&g_ready, 0);
        ipc_irq_set(ctx, FALSE);
        JsofShutdownDsp(ctx);
        if (ctx->PowerReferenced) {
            (void)ctx->Bus.SetDSPPowerState(ctx->Bus.Context, PowerDeviceD3);
            ctx->PowerReferenced = FALSE;
        }
        JsofRegSetULong(ctx, L"PowerDownCount", JsofRegGetULong(ctx, L"PowerDownCount") + 1);
    }
    KeReleaseMutex(&g_lock, FALSE);
}

VOID JsofPowerUp(VOID)
{
    PAGED_CODE();
    (void)KeWaitForSingleObject(&g_lock, Executive, KernelMode, FALSE, NULL);
    PJSOF_CONTEXT ctx = g_ctx;
    if (ctx && !ctx->DspBooted) {
        if (!ctx->PowerReferenced && NT_SUCCESS(ctx->Bus.SetDSPPowerState(ctx->Bus.Context, PowerDeviceD0))) {
            ctx->PowerReferenced = TRUE;
        }
        BOOLEAN restore = FALSE;
        for (ULONG ep = 0; ep < JSOF_EP_COUNT; ep++) {
            restore |= g_ep[ep].NeedRestore;
        }
        /* streams that were not prepared at power-down must not be re-created */
        for (ULONG ep = 0; ep < JSOF_EP_COUNT; ep++) {
            if (!g_ep[ep].NeedRestore) {
                g_ep[ep].Mdl = NULL;
                g_ep[ep].SavedBytes = 0;
            }
            g_ep[ep].NeedRestore = FALSE;
        }
        NTSTATUS status = boot_and_restore_locked(ctx, restore);
        JsofRegSetULong(ctx, L"ResumeStatus", (ULONG)status);
        JsofRegSetULong(ctx, L"ResumeCount", JsofRegGetULong(ctx, L"ResumeCount") + 1);
    }
    KeReleaseMutex(&g_lock, FALSE);
}

ULONG JsofEpPosition(_In_ ULONG ep)
{
    PJSOF_CONTEXT ctx = g_ctx;
    if (ep >= JSOF_EP_COUNT || !ctx) {
        return 0;
    }
    JSOF_EP* e = &g_ep[ep];
    HANDLE s = e->Stream;
    ULONG bytes = e->Bytes;
    LONG idx = e->HwIdx;
    if (!s || !bytes) {
        return 0;
    }
    ULONG pos;
    if (idx >= 0 && ctx->HdaBar.Base.Base) {
        /*
         * Like Linux SOF (SOF_HDA_POSITION_QUIRK_USE_DPIB_REGISTERS, the default):
         * read the DPIB register directly. The DMA position buffer in memory that the
         * bus driver exposes is updated in bursts and made the engine refill audio the
         * DMA was still reading -> crackles (fixed in 0.4.1).
         */
        pos = READ_REGISTER_ULONG((volatile ULONG*)(ctx->HdaBar.Base.baseptr +
            HDA_VS_SDXDPIB_XBASE + HDA_VS_SDXDPIB_XINTERVAL * (ULONG)idx));
    } else {
        pos = ctx->Bus.StreamPosition(ctx->Bus.Context, s);
    }
    return pos % bytes;
}
