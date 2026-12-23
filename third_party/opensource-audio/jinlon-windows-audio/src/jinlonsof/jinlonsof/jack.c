/*
 * jack.c - headphone jack state from the coolstar/rt5682 codec driver.
 *
 * rt5682 exposes a vendor-defined HID collection (HID\10EC5682&COL02) and sends input
 * report 2 = { 0x02, CONTROL_CODE_JACK_TYPE (1), JackType } on every jack change
 * (JackType bit0 = headphone, bit1 = microphone). Writing output report { 0x02, 0x00 }
 * makes it send the current state. (coolstar/rt5682 rt5682.c, hidcommon.h; Apache-2.0)
 *
 * We open that collection from kernel mode and keep one read IRP outstanding. All I/O
 * uses our own IRPs + completion routines (no APC-based completion; see the 0.3.x
 * deadlocks). State changes are delivered to the PortCls code at PASSIVE_LEVEL.
 */
#include "driver.h"
#include <initguid.h>
#include <hidclass.h>
#include <wdmguid.h>

#define JACK_REPORT_ID       0x02
#define JACK_CONTROL_TYPE    0x01
#define JACK_READ_LEN        3
#define JACK_TAG             'kcaJ'

typedef struct _JSOF_JACK {
    PDEVICE_OBJECT Fdo;                 /* for work items */
    PVOID NotifyEntry;                  /* PnP interface notification */
    PJSOF_JACK_CALLBACK Callback;

    KMUTEX Mutex;                       /* serializes open / close / cleanup (PASSIVE only) */
    BOOLEAN Opening;                    /* an open is queued/in progress */
    BOOLEAN Stopping;
    volatile BOOLEAN Closing;           /* close_target in progress: read loop must stop */
    PVOID TargetEntry;                  /* target device change notification (query-remove) */
    PFILE_OBJECT File;
    PDEVICE_OBJECT Target;
    PIRP ReadIrp;
    PMDL ReadMdl;
    UCHAR ReadBuf[16];
    KEVENT ReadIdle;                    /* signaled when no read IRP is in flight */
    volatile BOOLEAN ReadFailed;
    PIO_WORKITEM ReportWork;            /* delivers state + re-arms the read */
    LONG ReportWorkQueued;
    LONG LastJack;                      /* -1 = unknown */
    NTSTATUS LastReadStatus;            /* diagnostics */
    ULONG LastReadInfo;
    ULONG LastReadBytes;
    ULONG Reports;
    ULONG Arrivals;
    UNICODE_STRING Link;
} JSOF_JACK;

static JSOF_JACK g_jack;

static IO_COMPLETION_ROUTINE read_complete;
static IO_WORKITEM_ROUTINE report_work;
static IO_WORKITEM_ROUTINE open_work;
static DRIVER_NOTIFICATION_CALLBACK_ROUTINE iface_notify;
static DRIVER_NOTIFICATION_CALLBACK_ROUTINE target_notify;

#define JACK_QUIET() (g_jack.Stopping || g_jack.Closing)

static VOID jack_lock(VOID)
{
    (void)KeWaitForSingleObject(&g_jack.Mutex, Executive, KernelMode, FALSE, NULL);
}

static VOID jack_unlock(VOID)
{
    KeReleaseMutex(&g_jack.Mutex, FALSE);
}

static VOID close_target(VOID);

static VOID unregister_target(VOID)
{
    if (g_jack.TargetEntry) {
        (void)IoUnregisterPlugPlayNotificationEx(g_jack.TargetEntry);
        g_jack.TargetEntry = NULL;
    }
}

static BOOLEAN link_is_rt5682_vendor(PCUNICODE_STRING link)
{
    /* e.g. \??\HID#10EC5682&Col02#5&2765e445&0&0001#{4d1e55b2-...} */
    static const WCHAR pat[] = L"10EC5682&COL02";
    const USHORT plen = (USHORT)(sizeof(pat) / sizeof(WCHAR) - 1);
    USHORT n = link->Length / sizeof(WCHAR);
    for (USHORT i = 0; i + plen <= n; i++) {
        USHORT k = 0;
        for (; k < plen; k++) {
            if (RtlUpcaseUnicodeChar(link->Buffer[i + k]) != pat[k]) break;
        }
        if (k == plen) return TRUE;
    }
    return FALSE;
}

static VOID send_read(VOID)
{
    PIRP irp = g_jack.ReadIrp;
    IoReuseIrp(irp, STATUS_NOT_SUPPORTED);
    RtlZeroMemory(g_jack.ReadBuf, sizeof(g_jack.ReadBuf));
    irp->MdlAddress = g_jack.ReadMdl;
    irp->AssociatedIrp.SystemBuffer = g_jack.ReadBuf;
    irp->UserBuffer = g_jack.ReadBuf;
    PIO_STACK_LOCATION sl = IoGetNextIrpStackLocation(irp);
    sl->MajorFunction = IRP_MJ_READ;
    sl->FileObject = g_jack.File;
    sl->Parameters.Read.Length = JACK_READ_LEN;
    sl->Parameters.Read.ByteOffset.QuadPart = 0;
    IoSetCompletionRoutine(irp, read_complete, NULL, TRUE, TRUE, TRUE);
    KeClearEvent(&g_jack.ReadIdle);
    (void)IoCallDriver(g_jack.Target, irp);
}

static NTSTATUS read_complete(PDEVICE_OBJECT DeviceObject, PIRP Irp, PVOID Context)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    UNREFERENCED_PARAMETER(Context);
    NTSTATUS st = Irp->IoStatus.Status;
    if (NT_SUCCESS(st) && !JACK_QUIET() && Irp->IoStatus.Information >= JACK_READ_LEN &&
        g_jack.ReadBuf[0] == JACK_REPORT_ID && g_jack.ReadBuf[1] == JACK_CONTROL_TYPE) {
        InterlockedExchange(&g_jack.LastJack, g_jack.ReadBuf[2]);
    }
    if (!JACK_QUIET()) {
        /* deliver + re-arm (or clean up after an error) from a work item (PASSIVE) */
        g_jack.ReadFailed = !NT_SUCCESS(st);
        g_jack.LastReadStatus = st;
        g_jack.LastReadInfo = (ULONG)Irp->IoStatus.Information;
        RtlCopyMemory(&g_jack.LastReadBytes, g_jack.ReadBuf, 3);
        if (InterlockedExchange(&g_jack.ReportWorkQueued, 1) == 0) {
            IoQueueWorkItem(g_jack.ReportWork, report_work, DelayedWorkQueue, NULL);
            return STATUS_MORE_PROCESSING_REQUIRED;
        }
    }
    /* stopping (cancelled by close_target): stop reading */
    KeSetEvent(&g_jack.ReadIdle, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

static VOID report_work(PDEVICE_OBJECT DeviceObject, PVOID Context)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    UNREFERENCED_PARAMETER(Context);
    if (g_jack.ReadFailed && !JACK_QUIET()) {
        /* device went away (or read error): release it; a new arrival reopens it */
        g_jack.ReadFailed = FALSE;
        /* the read is idle now; mark it so before taking the lock (close_target waits on it) */
        InterlockedExchange(&g_jack.ReportWorkQueued, 0);
        KeSetEvent(&g_jack.ReadIdle, IO_NO_INCREMENT, FALSE);
        jack_lock();
        if (!g_jack.Stopping) {
            close_target();
            unregister_target();
        }
        jack_unlock();
        return;
    }
    g_jack.Reports++;
    JsofDiag(L"JackReports", g_jack.Reports);
    JsofDiag(L"JackReadStatus", (ULONG)g_jack.LastReadStatus);
    JsofDiag(L"JackReadInfo", g_jack.LastReadInfo);
    JsofDiag(L"JackReadBytes", g_jack.LastReadBytes);
    LONG jack = g_jack.LastJack;
    JsofDiag(L"JackState", (ULONG)jack);
    if (jack >= 0 && g_jack.Callback && !JACK_QUIET()) {
        g_jack.Callback((jack & 1) != 0, (jack & 2) != 0);
    }
    /* must be cleared before re-arming, or a fast completion would see it still set */
    InterlockedExchange(&g_jack.ReportWorkQueued, 0);
    if (!JACK_QUIET()) {
        send_read();
    } else {
        KeSetEvent(&g_jack.ReadIdle, IO_NO_INCREMENT, FALSE);
    }
}

static IO_COMPLETION_ROUTINE write_complete;
static NTSTATUS write_complete(PDEVICE_OBJECT DeviceObject, PIRP Irp, PVOID Context)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    UNREFERENCED_PARAMETER(Irp);
    KeSetEvent((PKEVENT)Context, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* Ask rt5682 to report the current jack state: output report { 0x02, 0x00 }. */
static NTSTATUS request_state(VOID)
{
    UCHAR* buf = (UCHAR*)ExAllocatePool2(POOL_FLAG_NON_PAGED, 8, JACK_TAG);
    if (!buf) return STATUS_INSUFFICIENT_RESOURCES;
    buf[0] = JACK_REPORT_ID; buf[1] = 0;
    PIRP irp = IoAllocateIrp(g_jack.Target->StackSize, FALSE);
    PMDL mdl = IoAllocateMdl(buf, 2, FALSE, FALSE, NULL);
    if (!irp || !mdl) {
        if (irp) IoFreeIrp(irp);
        if (mdl) IoFreeMdl(mdl);
        ExFreePoolWithTag(buf, JACK_TAG);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    MmBuildMdlForNonPagedPool(mdl);
    KEVENT ev;
    KeInitializeEvent(&ev, NotificationEvent, FALSE);
    irp->MdlAddress = mdl;
    irp->AssociatedIrp.SystemBuffer = buf;
    irp->UserBuffer = buf;
    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    PIO_STACK_LOCATION sl = IoGetNextIrpStackLocation(irp);
    sl->MajorFunction = IRP_MJ_WRITE;
    sl->FileObject = g_jack.File;
    sl->Parameters.Write.Length = 2;
    IoSetCompletionRoutine(irp, write_complete, &ev, TRUE, TRUE, TRUE);
    (void)IoCallDriver(g_jack.Target, irp);
    LARGE_INTEGER to; to.QuadPart = -10LL * 1000 * 2000;   /* 2 s */
    if (KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, &to) == STATUS_TIMEOUT) {
        IoCancelIrp(irp);
        (void)KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, NULL);
    }
    NTSTATUS st = irp->IoStatus.Status;
    irp->MdlAddress = NULL;
    IoFreeMdl(mdl);
    IoFreeIrp(irp);
    ExFreePoolWithTag(buf, JACK_TAG);
    return st;
}

/* Idempotent. The target notification entry is NOT unregistered here (close_target can
 * run inside that entry's own callback); unregister_target() does it later. */
static VOID close_target(VOID)
{
    g_jack.Closing = TRUE;
    if (g_jack.ReadIrp) {
        IoCancelIrp(g_jack.ReadIrp);
        (void)KeWaitForSingleObject(&g_jack.ReadIdle, Executive, KernelMode, FALSE, NULL);
        /* a report work item may still be finishing (it sees Closing and only sets ReadIdle) */
        for (int i = 0; i < 200 && g_jack.ReportWorkQueued; i++) {
            LARGE_INTEGER t; t.QuadPart = -10LL * 1000 * 10;
            KeDelayExecutionThread(KernelMode, FALSE, &t);
        }
        IoFreeIrp(g_jack.ReadIrp);
        g_jack.ReadIrp = NULL;
    }
    if (g_jack.ReadMdl) {
        IoFreeMdl(g_jack.ReadMdl);
        g_jack.ReadMdl = NULL;
    }
    if (g_jack.File) {
        ObDereferenceObject(g_jack.File);
        g_jack.File = NULL;
        g_jack.Target = NULL;
    }
    g_jack.Closing = FALSE;
}

/* rt5682 HID device query-remove (driver update/disable): drop our handle so we never veto
 * it; reopen if the removal is cancelled. Interface arrival reopens after a reinstall. */
static NTSTATUS target_notify(PVOID NotificationStructure, PVOID Context)
{
    UNREFERENCED_PARAMETER(Context);
    PTARGET_DEVICE_REMOVAL_NOTIFICATION n = (PTARGET_DEVICE_REMOVAL_NOTIFICATION)NotificationStructure;
    if (g_jack.Stopping) {
        return STATUS_SUCCESS;
    }
    if (IsEqualGUID(&n->Event, &GUID_TARGET_DEVICE_QUERY_REMOVE) ||
        IsEqualGUID(&n->Event, &GUID_TARGET_DEVICE_REMOVE_COMPLETE)) {
        jack_lock();
        close_target();
        jack_unlock();
    } else if (IsEqualGUID(&n->Event, &GUID_TARGET_DEVICE_REMOVE_CANCELLED)) {
        if (!g_jack.File && !g_jack.Opening && g_jack.Link.Buffer) {
            PIO_WORKITEM wi = IoAllocateWorkItem(g_jack.Fdo);
            if (wi) {
                g_jack.Opening = TRUE;
                IoQueueWorkItem(wi, open_work, DelayedWorkQueue, wi);
            }
        }
    }
    return STATUS_SUCCESS;
}

static VOID open_work(PDEVICE_OBJECT DeviceObject, PVOID Context)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    PIO_WORKITEM wi = (PIO_WORKITEM)Context;
    NTSTATUS st = STATUS_UNSUCCESSFUL;

    jack_lock();
    if (g_jack.Stopping || g_jack.File) {
        goto out;
    }
    unregister_target();             /* stale entry from a previous (removed) instance */
    st = IoGetDeviceObjectPointer(&g_jack.Link, FILE_READ_DATA | FILE_WRITE_DATA, &g_jack.File, &g_jack.Target);
    JsofDiag(L"JackOpenStatus", (ULONG)st);
    if (!NT_SUCCESS(st)) {
        g_jack.File = NULL;
        goto out;
    }
    g_jack.ReadIrp = IoAllocateIrp(g_jack.Target->StackSize, FALSE);
    g_jack.ReadMdl = IoAllocateMdl(g_jack.ReadBuf, JACK_READ_LEN, FALSE, FALSE, NULL);
    if (!g_jack.ReadIrp || !g_jack.ReadMdl) {
        st = STATUS_INSUFFICIENT_RESOURCES;
        close_target();
        goto out;
    }
    MmBuildMdlForNonPagedPool(g_jack.ReadMdl);
    (void)IoRegisterPlugPlayNotification(EventCategoryTargetDeviceChange, 0, g_jack.File,
        g_jack.Fdo->DriverObject, target_notify, NULL, &g_jack.TargetEntry);
    send_read();                     /* read first, so the requested report is caught */
    JsofDiag(L"JackRequestStatus", (ULONG)request_state());
    st = STATUS_SUCCESS;
out:
    UNREFERENCED_PARAMETER(st);
    g_jack.Opening = FALSE;
    jack_unlock();
    IoFreeWorkItem(wi);
}

static NTSTATUS iface_notify(PVOID NotificationStructure, PVOID Context)
{
    UNREFERENCED_PARAMETER(Context);
    PDEVICE_INTERFACE_CHANGE_NOTIFICATION n = (PDEVICE_INTERFACE_CHANGE_NOTIFICATION)NotificationStructure;
    if (g_jack.Stopping || !n->SymbolicLinkName || !link_is_rt5682_vendor(n->SymbolicLinkName)) {
        return STATUS_SUCCESS;
    }
    if (IsEqualGUID(&n->Event, &GUID_DEVICE_INTERFACE_ARRIVAL)) {
        g_jack.Arrivals++;
        JsofDiag(L"JackArrivals", g_jack.Arrivals);
        if (g_jack.File || g_jack.Opening) {
            return STATUS_SUCCESS;
        }
        if (g_jack.Link.Buffer) {
            ExFreePoolWithTag(g_jack.Link.Buffer, JACK_TAG);
            RtlZeroMemory(&g_jack.Link, sizeof(g_jack.Link));
        }
        USHORT len = n->SymbolicLinkName->Length;
        g_jack.Link.Buffer = (PWCH)ExAllocatePool2(POOL_FLAG_NON_PAGED, len + sizeof(WCHAR), JACK_TAG);
        if (!g_jack.Link.Buffer) {
            return STATUS_SUCCESS;
        }
        RtlCopyMemory(g_jack.Link.Buffer, n->SymbolicLinkName->Buffer, len);
        g_jack.Link.Length = len;
        g_jack.Link.MaximumLength = len + sizeof(WCHAR);
        /* never open from the PnP notification thread: defer to a work item */
        PIO_WORKITEM wi = IoAllocateWorkItem(g_jack.Fdo);
        if (wi) {
            g_jack.Opening = TRUE;
            IoQueueWorkItem(wi, open_work, DelayedWorkQueue, wi);
        }
    }
    /* removal: the outstanding read fails and the read loop stops by itself */
    return STATUS_SUCCESS;
}

NTSTATUS JsofJackStart(_In_ PDEVICE_OBJECT Fdo, _In_ PJSOF_JACK_CALLBACK Callback)
{
    PAGED_CODE();
    RtlZeroMemory(&g_jack, sizeof(g_jack));
    g_jack.Fdo = Fdo;
    g_jack.Callback = Callback;
    g_jack.LastJack = -1;
    KeInitializeMutex(&g_jack.Mutex, 0);
    KeInitializeEvent(&g_jack.ReadIdle, NotificationEvent, TRUE);
    g_jack.ReportWork = IoAllocateWorkItem(Fdo);
    if (!g_jack.ReportWork) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    NTSTATUS st = IoRegisterPlugPlayNotification(EventCategoryDeviceInterfaceChange,
        PNPNOTIFY_DEVICE_INTERFACE_INCLUDE_EXISTING_INTERFACES, (PVOID)&GUID_DEVINTERFACE_HID,
        Fdo->DriverObject, iface_notify, NULL, &g_jack.NotifyEntry);
    if (!NT_SUCCESS(st)) {
        IoFreeWorkItem(g_jack.ReportWork);
        g_jack.ReportWork = NULL;
    }
    return st;
}

VOID JsofJackStop(VOID)
{
    PAGED_CODE();
    g_jack.Stopping = TRUE;
    if (g_jack.NotifyEntry) {
        (void)IoUnregisterPlugPlayNotificationEx(g_jack.NotifyEntry);
        g_jack.NotifyEntry = NULL;
    }
    /* wait for a queued open to finish */
    for (int i = 0; i < 200 && g_jack.Opening; i++) {
        LARGE_INTEGER t; t.QuadPart = -10LL * 1000 * 10;
        KeDelayExecutionThread(KernelMode, FALSE, &t);
    }
    jack_lock();
    close_target();
    unregister_target();
    jack_unlock();
    /* wait for a queued report work item */
    for (int i = 0; i < 200 && g_jack.ReportWorkQueued; i++) {
        LARGE_INTEGER t; t.QuadPart = -10LL * 1000 * 10;
        KeDelayExecutionThread(KernelMode, FALSE, &t);
    }
    if (g_jack.ReportWork) {
        IoFreeWorkItem(g_jack.ReportWork);
        g_jack.ReportWork = NULL;
    }
    if (g_jack.Link.Buffer) {
        ExFreePoolWithTag(g_jack.Link.Buffer, JACK_TAG);
        RtlZeroMemory(&g_jack.Link, sizeof(g_jack.Link));
    }
    g_jack.Callback = NULL;
}
