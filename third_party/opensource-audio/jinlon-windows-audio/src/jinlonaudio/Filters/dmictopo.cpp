/*++

Copyright (c) Microsoft Corporation All Rights Reserved

Module Name:

    dmictopo.cpp

Abstract:

    Implementation of topology miniport for the dmic (internal).
--*/

#pragma warning (disable : 4127)

#include "definitions.h"
#include "endpoints.h"
#include "kshelper.h"
#include "mintopo.h"
#include "dmictopo.h"
#include "dmictoptable.h"


extern "C" VOID JsofDiag(_In_ PCWSTR name, _In_ ULONG value);   // jsof.c

#pragma code_seg("PAGE")
//=============================================================================
static NTSTATUS
PropertyHandler_DmicMicArrayGeometry
(
    _In_ PPCPROPERTY_REQUEST      PropertyRequest
)
{
    PAGED_CODE();

    NTSTATUS ntStatus = STATUS_INVALID_DEVICE_REQUEST;

    if (PropertyRequest->InstanceSize >= sizeof(ULONG))
    {
        ULONG nPinId = *(PULONG(PropertyRequest->Instance));
        if (nPinId == KSPIN_TOPO_MIC_ELEMENTS)
        {
            if (PropertyRequest->Verb & KSPROPERTY_TYPE_BASICSUPPORT)
            {
                ntStatus = PropertyHandler_BasicSupport(
                    PropertyRequest,
                    KSPROPERTY_TYPE_BASICSUPPORT | KSPROPERTY_TYPE_GET,
                    VT_ILLEGAL
                    );
            }
            else
            {
                const ULONG cElements = 2;
                const ULONG cbNeeded = FIELD_OFFSET(KSAUDIO_MIC_ARRAY_GEOMETRY, KsMicCoord) +
                    cElements * sizeof(KSAUDIO_MICROPHONE_COORDINATES);

                if (PropertyRequest->ValueSize == 0)
                {
                    PropertyRequest->ValueSize = cbNeeded;
                    ntStatus = STATUS_BUFFER_OVERFLOW;
                }
                else if (PropertyRequest->ValueSize < cbNeeded)
                {
                    ntStatus = STATUS_BUFFER_TOO_SMALL;
                }
                else if (PropertyRequest->Verb & KSPROPERTY_TYPE_GET)
                {
                    PKSAUDIO_MIC_ARRAY_GEOMETRY pMAG = (PKSAUDIO_MIC_ARRAY_GEOMETRY)PropertyRequest->Value;
                    const SHORT MicArray_45_Degrees = 7854;  // 10000 * pi / 4

                    // HP Elite c1030 (Jinlon): 2-mic linear omnidirectional array in the top screen bezel
                    pMAG->usVersion = 0x0100;
                    pMAG->usMicArrayType = (USHORT)KSMICARRAY_MICARRAYTYPE_LINEAR;
                    pMAG->wVerticalAngleBegin = -MicArray_45_Degrees;
                    pMAG->wVerticalAngleEnd = MicArray_45_Degrees;
                    pMAG->wHorizontalAngleBegin = -MicArray_45_Degrees;
                    pMAG->wHorizontalAngleEnd = MicArray_45_Degrees;
                    pMAG->usFrequencyBandLo = 100;
                    pMAG->usFrequencyBandHi = 8000;
                    pMAG->usNumberOfMicrophones = 2;

                    pMAG->KsMicCoord[0].usType = (USHORT)KSMICARRAY_MICTYPE_OMNIDIRECTIONAL;
                    pMAG->KsMicCoord[0].wXCoord = -25;  // mm (left of camera)
                    pMAG->KsMicCoord[0].wYCoord = 0;
                    pMAG->KsMicCoord[0].wZCoord = 0;
                    pMAG->KsMicCoord[0].wVerticalAngle = 0;
                    pMAG->KsMicCoord[0].wHorizontalAngle = 0;

                    pMAG->KsMicCoord[1].usType = (USHORT)KSMICARRAY_MICTYPE_OMNIDIRECTIONAL;
                    pMAG->KsMicCoord[1].wXCoord = 25;   // mm (right of camera)
                    pMAG->KsMicCoord[1].wYCoord = 0;
                    pMAG->KsMicCoord[1].wZCoord = 0;
                    pMAG->KsMicCoord[1].wVerticalAngle = 0;
                    pMAG->KsMicCoord[1].wHorizontalAngle = 0;

                    PropertyRequest->ValueSize = cbNeeded;
                    static ULONG s_geoReads;
                    JsofDiag(L"DmicGeoReads", ++s_geoReads);
                    ntStatus = STATUS_SUCCESS;
                }
            }
        }
    }

    return ntStatus;
}

static NTSTATUS
PropertyHandler_DmicMicProperties
(
    _In_ PPCPROPERTY_REQUEST      PropertyRequest
)
{
    PAGED_CODE();

    NTSTATUS ntStatus = STATUS_INVALID_DEVICE_REQUEST;

    if (PropertyRequest->InstanceSize >= sizeof(ULONG))
    {
        ULONG nPinId = *(PULONG(PropertyRequest->Instance));
        if (nPinId == KSPIN_TOPO_MIC_ELEMENTS)
        {
            if (PropertyRequest->Verb & KSPROPERTY_TYPE_BASICSUPPORT)
            {
                ntStatus = PropertyHandler_BasicSupport(
                    PropertyRequest,
                    KSPROPERTY_TYPE_BASICSUPPORT | KSPROPERTY_TYPE_GET,
                    VT_ILLEGAL
                    );
            }
            else
            {
                ntStatus = ValidatePropertyParams(PropertyRequest, sizeof(LONG), 0);
                if (NT_SUCCESS(ntStatus))
                {
                    if (PropertyRequest->Verb & KSPROPERTY_TYPE_GET)
                    {
                        LONG* val = (LONG*)PropertyRequest->Value;
                        if (PropertyRequest->PropertyItem->Id == KSPROPERTY_AUDIO_MIC_SNR)
                        {
                            *val = 65 * 65536;          // 65.0 dB (16.16 fixed point)
                            ntStatus = STATUS_SUCCESS;
                        }
                        else if (PropertyRequest->PropertyItem->Id == KSPROPERTY_AUDIO_MIC_SENSITIVITY2)
                        {
                            *val = -26 * 65536;         // -26.0 dBFS (16.16 fixed point)
                            ntStatus = STATUS_SUCCESS;
                        }
                    }
                    else
                    {
                        ntStatus = STATUS_INVALID_DEVICE_REQUEST;
                    }
                }
            }
        }
    }

    return ntStatus;
}

//=============================================================================
NTSTATUS
PropertyHandler_DmicTopoFilter
( 
    _In_ PPCPROPERTY_REQUEST      PropertyRequest 
)
/*++

Routine Description:

  Redirects property request to miniport object

Arguments:

  PropertyRequest - 

Return Value:

  NT status code.

--*/
{
    PAGED_CODE();

    ASSERT(PropertyRequest);

    DPF_ENTER(("[PropertyHandler_DmicTopoFilter]"));

    // PropertryRequest structure is filled by portcls. 
    // MajorTarget is a pointer to miniport object for miniports.
    //
    NTSTATUS            ntStatus = STATUS_INVALID_DEVICE_REQUEST;
    PCMiniportTopology  pMiniport = (PCMiniportTopology)PropertyRequest->MajorTarget;

    if (IsEqualGUIDAligned(*PropertyRequest->PropertyItem->Set, KSPROPSETID_Audio))
    {
        if (PropertyRequest->PropertyItem->Id == KSPROPERTY_AUDIO_MIC_ARRAY_GEOMETRY)
        {
            ntStatus = PropertyHandler_DmicMicArrayGeometry(PropertyRequest);
        }
        else if (PropertyRequest->PropertyItem->Id == KSPROPERTY_AUDIO_MIC_SNR ||
                 PropertyRequest->PropertyItem->Id == KSPROPERTY_AUDIO_MIC_SENSITIVITY2)
        {
            ntStatus = PropertyHandler_DmicMicProperties(PropertyRequest);
        }
    }
    else if (IsEqualGUIDAligned(*PropertyRequest->PropertyItem->Set, KSPROPSETID_Jack))
    {
        if (PropertyRequest->PropertyItem->Id == KSPROPERTY_JACK_DESCRIPTION)
        {
            ntStatus = pMiniport->PropertyHandlerJackDescription(
                PropertyRequest,
                ARRAYSIZE(DmicJackDescriptions),
                DmicJackDescriptions
                );
        }
        else if (PropertyRequest->PropertyItem->Id == KSPROPERTY_JACK_DESCRIPTION2)
        {
            ntStatus = pMiniport->PropertyHandlerJackDescription2(
                PropertyRequest,
                ARRAYSIZE(DmicJackDescriptions),
                DmicJackDescriptions,
                0   // integrated mic array: always connected, no jack presence detection
                );
        }
    }

    return ntStatus;
} // PropertyHandler_DmicTopoFilter

//=============================================================================
NTSTATUS
PropertyHandler_DmicTopology
(
    _In_ PPCPROPERTY_REQUEST      PropertyRequest
)
/*++

Routine Description:

  Redirects property request to miniport object

Arguments:

  PropertyRequest -

Return Value:

  NT status code.

--*/
{
    PAGED_CODE();

    ASSERT(PropertyRequest);

    DPF_ENTER(("[PropertyHandler_DmicTopology]"));

    // PropertryRequest structure is filled by portcls. 
    // MajorTarget is a pointer to miniport object for miniports.
    //
    PCMiniportTopology pMiniport = (PCMiniportTopology)PropertyRequest->MajorTarget;

    return pMiniport->PropertyHandlerGeneric(PropertyRequest);
} // PropertyHandler_DmicTopology

#pragma code_seg()

//=============================================================================
// jinlon: jack presence support
#pragma code_seg()
VOID JinlonDmicSetConnected(_In_ BOOL Connected)
{
    DmicJackDescBridge.IsConnected = Connected ? TRUE : FALSE;
}

#pragma code_seg("PAGE")
NTSTATUS EventHandler_DmicJack(_In_ PPCEVENT_REQUEST EventRequest)
{
    PAGED_CODE();
    PCMiniportTopology pMiniport = (PCMiniportTopology)EventRequest->MajorTarget;
    switch (EventRequest->Verb)
    {
    case PCEVENT_VERB_SUPPORT:
        return STATUS_SUCCESS;
    case PCEVENT_VERB_ADD:
        if (pMiniport && EventRequest->EventEntry)
        {
            pMiniport->AddEventToEventList(EventRequest->EventEntry);
            return STATUS_SUCCESS;
        }
        return STATUS_UNSUCCESSFUL;
    case PCEVENT_VERB_REMOVE:
        return STATUS_SUCCESS;
    default:
        return STATUS_INVALID_PARAMETER;
    }
}
#pragma code_seg()
