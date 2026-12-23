/*
 * CoolStar "CsAudio" callback protocol, as used by the open-source codec drivers
 * coolstar/rt5682 and coolstar/max98357a (Apache-2.0). The DSP driver is the
 * provider: it announces itself (DSP/Register) and tells codecs when to start/stop.
 * Layout must match the codec drivers' CsAudioArg (rt5682 has the largest union).
 */
#pragma once

typedef enum {
    CSAudioEndpointTypeDSP,
    CSAudioEndpointTypeSpeaker,
    CSAudioEndpointTypeHeadphone,
    CSAudioEndpointTypeMicArray,
    CSAudioEndpointTypeMicJack
} CSAudioEndpointType;

typedef enum {
    CSAudioEndpointRegister,
    CSAudioEndpointStart,
    CSAudioEndpointStop,
    CSAudioEndpointOverrideFormat,
    CSAudioEndpointI2SParameters
} CSAudioEndpointRequest;

typedef struct CSAUDIOFORMATOVERRIDE {
    UINT16 channels;
    UINT16 frequency;
    UINT16 bitsPerSample;
    UINT16 validBitsPerSample;
    BOOLEAN force32BitOutputContainer;
} CsAudioFormatOverride;

typedef struct CSAUDIOI2SPARAMS {
    UINT32 version;
    UINT32 mclk;
    UINT32 bclk_rate;
    UINT32 frequency;
    UINT32 tdm_slots;
    UINT32 tdm_slot_width;
    UINT32 rx_slots;
    UINT32 tx_slots;
    UINT32 valid_bits;
} CsAudioI2SParameters;

#pragma warning(push)
#pragma warning(disable:4201)
typedef struct CSAUDIOARG {
    UINT32 argSz;
    CSAudioEndpointType endpointType;
    CSAudioEndpointRequest endpointRequest;
    union {
        CsAudioFormatOverride formatOverride;
        CsAudioI2SParameters i2sParameters;
    };
} CsAudioArg, * PCsAudioArg;
#pragma warning(pop)

typedef struct _JSOF_CSAUDIO {
    PCALLBACK_OBJECT Callback;
    PVOID Registration;
    volatile LONG SpeakerRegistered;
    volatile LONG HeadphoneRegistered;
    volatile LONG MicJackRegistered;
} JSOF_CSAUDIO, * PJSOF_CSAUDIO;

NTSTATUS JsofCsAudioInit(_Inout_ PJSOF_CSAUDIO cs);
VOID JsofCsAudioDeinit(_Inout_ PJSOF_CSAUDIO cs);
VOID JsofCsAudioNotify(_In_ PJSOF_CSAUDIO cs, _In_ CSAudioEndpointType type, _In_ CSAudioEndpointRequest request);
