/* C interface of the SOF DSP service (jinlonsof\jinlonsof\jsof.c), for the C++ PortCls code. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define JSOF_EP_SPK   0     /* speakers */
#define JSOF_EP_HP    1     /* headphones */
#define JSOF_EP_HSMIC 2     /* headset mic: pipeline 2, SSP0 capture, RT5682 */
#define JSOF_EP_DMIC  3     /* built-in mics: pipeline 3, DMIC0, 2 ch S32 (PDM0 only) */
#define JSOF_EP_COUNT 4

NTSTATUS JsofStart(_In_ PDEVICE_OBJECT Pdo);
VOID     JsofStop(VOID);
BOOLEAN  JsofIsReady(VOID);
BOOLEAN  JsofEpAvailable(_In_ ULONG ep);
NTSTATUS JsofEpPrepare(_In_ ULONG ep, _In_ PMDL Mdl, _In_ ULONG BufferBytes, _In_ ULONG Rate, _In_ ULONG Channels,
                       _In_ ULONG ContainerBits, _In_ ULONG ValidBits);
NTSTATUS JsofEpStart(_In_ ULONG ep);
NTSTATUS JsofEpStop(_In_ ULONG ep);
VOID     JsofEpRelease(_In_ ULONG ep);
ULONG    JsofEpPosition(_In_ ULONG ep);
typedef VOID JSOF_EP_IRQ_CALLBACK(_In_opt_ PVOID Context);
typedef JSOF_EP_IRQ_CALLBACK* PJSOF_EP_IRQ_CALLBACK;
NTSTATUS JsofEpSetIrq(_In_ ULONG ep, _In_opt_ PJSOF_EP_IRQ_CALLBACK Callback, _In_opt_ PVOID Context, _In_ ULONG PeriodBytes);
BOOLEAN  JsofEpIrqArmed(_In_ ULONG ep);
VOID     JsofEpIrqReport(_In_ ULONG ep, _In_ ULONG Mode, _In_ ULONG NoAdvance);
VOID     JsofPowerDown(VOID);
VOID     JsofPowerUp(VOID);

typedef VOID JSOF_JACK_CALLBACK(BOOLEAN Headphone, BOOLEAN Microphone);
typedef JSOF_JACK_CALLBACK* PJSOF_JACK_CALLBACK;
NTSTATUS JsofJackStart(_In_ PDEVICE_OBJECT Fdo, _In_ PJSOF_JACK_CALLBACK Callback);
VOID     JsofJackStop(VOID);
VOID     JsofDiag(_In_ PCWSTR name, _In_ ULONG value);   /* diagnostics in the device key; PASSIVE */

#ifdef __cplusplus
}
#endif
