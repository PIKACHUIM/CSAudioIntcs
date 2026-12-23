#pragma once

#include <initguid.h>
#include <ntddk.h>
#include <wdf.h>
#include <ntstrsafe.h>

#include "adsp_if.h"
#include "sof_regs.h"

#define JSOF_TYPES_DEFINED
typedef UINT8  j_u8;
typedef UINT16 j_u16;
typedef UINT32 j_u32;
typedef INT16  j_s16;
typedef INT32  j_s32;
#include "sof_ipc3.h"
#include "csaudio.h"

#define JSOF_POOL_TAG 'FOSJ'
#define JSOF_FW_PATH  L"\\SystemRoot\\System32\\drivers\\jinlonsof\\sof-cml.ri"

#define JSOF_LOG(fmt, ...) \
    DbgPrintEx(DPFLTR_IHVAUDIO_ID, DPFLTR_ERROR_LEVEL, "jinlonsof: " fmt "\n", __VA_ARGS__)

/* ArmBoot values (one-shot, see driver.c) */
#define JSOF_ARM_BOOT_ONLY     1
#define JSOF_ARM_SPEAKER_TEST  2

/* Boot progress, written to the registry ("Stage") so it can be read without a debugger. */
typedef enum _JSOF_STAGE {
    JsofStageNone = 0,
    JsofStageInterface = 1,      /* got ADSP bus interface */
    JsofStageResources = 2,      /* got BAR0/BAR4/ppcap */
    JsofStageFirmwareFile = 3,   /* read sof-cml.ri from disk */
    JsofStageDmaPrepared = 4,    /* code loader stream ready */
    JsofStageRomInit = 5,        /* ROM reported INIT_DONE */
    JsofStageFwEntered = 6,      /* ROM reported FW_ENTERED */
    JsofStageFwReady = 7,        /* SOF sent FW_READY IPC */
    JsofStageMailbox = 8,        /* IPC mailbox windows parsed */
} JSOF_STAGE;

/* Speaker test progress ("SpkStage") */
typedef enum _JSOF_SPK_STAGE {
    JsofSpkNone = 0,
    JsofSpkTopology = 1,         /* pipeline 7 messages accepted */
    JsofSpkAmpOn = 2,            /* speaker amp start requested via CsAudio */
    JsofSpkStream = 3,           /* host DMA stream prepared */
    JsofSpkParams = 4,           /* PCM_PARAMS accepted */
    JsofSpkRunning = 5,          /* TRIG_START accepted */
    JsofSpkDone = 6,             /* stopped and freed cleanly */
} JSOF_SPK_STAGE;

typedef struct _JSOF_CONTEXT {
    PDEVICE_OBJECT Pdo;          /* DSP child PDO (registry, bus interface) */

    ADSP_BUS_INTERFACE Bus;
    BOOLEAN BusAcquired;
    BOOLEAN PowerReferenced;

    PCI_BAR HdaBar;
    PCI_BAR DspBar;
    PUINT8 PpCap;

    PUINT8 FwData;          /* whole .ri file */
    SIZE_T FwSize;
    SIZE_T FwPayloadOffset; /* size of extended manifest */

    PVOID ClBuffer;         /* contiguous DMA buffer holding the stripped firmware */
    SIZE_T ClBufferSize;

    BOOLEAN DspBooted;
    UINT32 LastRomStatus;
    UINT32 LastRomError;
    struct sof_ipc_fw_ready FwReady;

    /* IPC3 mailboxes (offsets into BAR4), from the FW_READY extended window data */
    UINT32 HostBoxOffset, HostBoxSize;   /* DOWNBOX: host -> DSP messages and replies */
    UINT32 DspBoxOffset, DspBoxSize;     /* UPBOX: DSP -> host messages */
    UINT32 StreamBoxOffset, StreamBoxSize;
    NTSTATUS MailboxStatus;
    UINT32 ExtDiag[12];                  /* first ext headers / windows, for the registry */
    UINT32 IpcRxCount;                   /* DSP-initiated messages seen */
    UINT32 IpcLastRx;
    UINT32 IpcLastCmd;                   /* last host command sent */
    INT32  IpcLastError;                 /* reply error of the last failed command */

    JSOF_CSAUDIO CsAudio;
} JSOF_CONTEXT, * PJSOF_CONTEXT;


/* dsp.c */
NTSTATUS JsofLoadFirmwareFile(_In_ PJSOF_CONTEXT ctx);
NTSTATUS JsofBootDsp(_In_ PJSOF_CONTEXT ctx);
VOID JsofShutdownDsp(_In_ PJSOF_CONTEXT ctx);
VOID JsofReportStage(_In_ PJSOF_CONTEXT ctx, _In_ JSOF_STAGE stage, _In_ NTSTATUS status);
VOID JsofRegSetULong(_In_ PJSOF_CONTEXT ctx, _In_ PCWSTR name, _In_ ULONG value);
VOID JsofRegDumpBar(_In_ PJSOF_CONTEXT ctx, _In_ PCWSTR name, _In_ UINT32 off, _In_ UINT32 size);
ULONG JsofRegGetULong(_In_ PJSOF_CONTEXT ctx, _In_ PCWSTR name);
NTSTATUS JsofRegSetULongFlush(_In_ PJSOF_CONTEXT ctx, _In_ PCWSTR name, _In_ ULONG value);
UINT32 JsofDspRead(_In_ PJSOF_CONTEXT ctx, _In_ UINT32 off);
VOID JsofDspWrite(_In_ PJSOF_CONTEXT ctx, _In_ UINT32 off, _In_ UINT32 val);
VOID JsofDspUpdateBitsForced(_In_ PJSOF_CONTEXT ctx, _In_ UINT32 off, _In_ UINT32 mask, _In_ UINT32 value);
VOID JsofSleepUs(_In_ UINT32 us);

/* ipc.c */
NTSTATUS JsofIpcParseWindows(_In_ PJSOF_CONTEXT ctx);
NTSTATUS JsofIpcTx(_In_ PJSOF_CONTEXT ctx, _In_reads_bytes_(size) const VOID* msg, _In_ UINT32 size,
    _Out_writes_bytes_opt_(replySize) VOID* reply, _In_ UINT32 replySize);
NTSTATUS JsofIpcSendList(_In_ PJSOF_CONTEXT ctx, _In_ const UINT8* list, _Out_ UINT32* sent);
BOOLEAN  JsofIpcIrqActive(VOID);
PKEVENT  JsofIpcIrqEvent(VOID);


/*
 * jsof.c - interface used by the PortCls driver (C++, extern "C").
 * One DSP per system; one stream per endpoint.
 */
#define JSOF_EP_SPK   0     /* speakers: pipeline 7, SSP1, MAX98357A */
#define JSOF_EP_HP    1     /* headphones: pipeline 1, SSP0, RT5682 */
#define JSOF_EP_HSMIC 2     /* headset mic: pipeline 2, SSP0 capture, RT5682 */
#define JSOF_EP_DMIC  3     /* built-in mics: pipeline 3, DMIC0, 2 ch S32 (PDM0 only) */
#define JSOF_EP_COUNT 4
NTSTATUS JsofStart(_In_ PDEVICE_OBJECT Pdo);     /* boot DSP + set up pipelines; PASSIVE */
VOID     JsofStop(VOID);                         /* PASSIVE */
BOOLEAN  JsofIsReady(VOID);
BOOLEAN  JsofEpAvailable(_In_ ULONG ep);
NTSTATUS JsofEpPrepare(_In_ ULONG ep, _In_ PMDL Mdl, _In_ ULONG BufferBytes, _In_ ULONG Rate, _In_ ULONG Channels,
                       _In_ ULONG ContainerBits, _In_ ULONG ValidBits);   /* PASSIVE */
NTSTATUS JsofEpStart(_In_ ULONG ep);             /* PASSIVE */
NTSTATUS JsofEpStop(_In_ ULONG ep);              /* PASSIVE */
VOID     JsofEpRelease(_In_ ULONG ep);           /* PASSIVE */
ULONG    JsofEpPosition(_In_ ULONG ep);          /* any IRQL: byte offset in the cyclic buffer */
typedef VOID JSOF_EP_IRQ_CALLBACK(_In_opt_ PVOID Context);
typedef JSOF_EP_IRQ_CALLBACK* PJSOF_EP_IRQ_CALLBACK;
NTSTATUS JsofEpSetIrq(_In_ ULONG ep, _In_opt_ PJSOF_EP_IRQ_CALLBACK Callback, _In_opt_ PVOID Context, _In_ ULONG PeriodBytes);
BOOLEAN  JsofEpIrqArmed(_In_ ULONG ep);
VOID     JsofEpIrqReport(_In_ ULONG ep, _In_ ULONG Mode, _In_ ULONG NoAdvance);
VOID     JsofPowerDown(VOID);
VOID     JsofPowerUp(VOID);

/* jack.c - headphone jack state from the rt5682 codec driver's HID reports (PASSIVE callback) */
typedef VOID JSOF_JACK_CALLBACK(BOOLEAN Headphone, BOOLEAN Microphone);
typedef JSOF_JACK_CALLBACK* PJSOF_JACK_CALLBACK;
NTSTATUS JsofJackStart(_In_ PDEVICE_OBJECT Fdo, _In_ PJSOF_JACK_CALLBACK Callback);
VOID     JsofJackStop(VOID);
VOID     JsofDiag(_In_ PCWSTR name, _In_ ULONG value);   /* jsof.c, PASSIVE */
