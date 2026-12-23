/*++

Copyright (c) Microsoft Corporation All Rights Reserved

Module Name:

    headsetmictopo.cpp

Abstract:

    Implementation of topology miniport for the headsetmic (internal).
--*/

#pragma warning (disable : 4127)

#include "definitions.h"
#include "endpoints.h"
#include "mintopo.h"
#include "headsetmictopo.h"
#include "headsetmictoptable.h"


extern "C" VOID JsofDiag(_In_ PCWSTR name, _In_ ULONG value);   // jsof.c

#pragma code_seg("PAGE")
//=============================================================================
NTSTATUS
PropertyHandler_HeadsetMicTopoFilter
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

    DPF_ENTER(("[PropertyHandler_HeadsetMicTopoFilter]"));

    // PropertryRequest structure is filled by portcls. 
    // MajorTarget is a pointer to miniport object for miniports.
    //
    NTSTATUS            ntStatus = STATUS_INVALID_DEVICE_REQUEST;
    PCMiniportTopology  pMiniport = (PCMiniportTopology)PropertyRequest->MajorTarget;

    if (IsEqualGUIDAligned(*PropertyRequest->PropertyItem->Set, KSPROPSETID_Jack))
    {
        if (PropertyRequest->PropertyItem->Id == KSPROPERTY_JACK_DESCRIPTION)
        {
            ntStatus = pMiniport->PropertyHandlerJackDescription(
                PropertyRequest,
                ARRAYSIZE(HeadsetMicJackDescriptions),
                HeadsetMicJackDescriptions
                );
        }
        else if (PropertyRequest->PropertyItem->Id == KSPROPERTY_JACK_DESCRIPTION2)
        {
            ntStatus = pMiniport->PropertyHandlerJackDescription2(
                PropertyRequest,
                ARRAYSIZE(HeadsetMicJackDescriptions),
                HeadsetMicJackDescriptions,
                JACKDESC2_PRESENCE_DETECT_CAPABILITY // jinlon: IsConnected reflects the real jack state
                );
        }
    }

    return ntStatus;
} // PropertyHandler_HeadsetMicTopoFilter

//=============================================================================
NTSTATUS
PropertyHandler_HeadsetMicTopology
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

    DPF_ENTER(("[PropertyHandler_HeadsetMicTopology]"));

    // PropertryRequest structure is filled by portcls. 
    // MajorTarget is a pointer to miniport object for miniports.
    //
    PCMiniportTopology pMiniport = (PCMiniportTopology)PropertyRequest->MajorTarget;

    return pMiniport->PropertyHandlerGeneric(PropertyRequest);
} // PropertyHandler_HeadsetMicTopology

#pragma code_seg()

//=============================================================================
// jinlon: jack presence support
#pragma code_seg()
VOID JinlonHeadsetMicSetConnected(_In_ BOOL Connected)
{
    HeadsetMicJackDescBridge.IsConnected = Connected ? TRUE : FALSE;
}

#pragma code_seg("PAGE")
NTSTATUS EventHandler_HeadsetMicJack(_In_ PPCEVENT_REQUEST EventRequest)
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
