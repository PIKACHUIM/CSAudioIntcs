/*++

Copyright (c) Microsoft Corporation All Rights Reserved

Module Name:

    headphonetopo.cpp

Abstract:

    Implementation of topology miniport for the headphone (internal).
--*/

#pragma warning (disable : 4127)

#include "definitions.h"
#include "endpoints.h"
#include "mintopo.h"
#include "headphonetopo.h"
#include "headphonetoptable.h"


extern "C" VOID JsofDiag(_In_ PCWSTR name, _In_ ULONG value);   // jsof.c

#pragma code_seg("PAGE")
//=============================================================================
NTSTATUS
PropertyHandler_HeadphoneTopoFilter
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

    DPF_ENTER(("[PropertyHandler_HeadphoneTopoFilter]"));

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
                ARRAYSIZE(HeadphoneJackDescriptions),
                HeadphoneJackDescriptions
                );
        }
        else if (PropertyRequest->PropertyItem->Id == KSPROPERTY_JACK_DESCRIPTION2)
        {
            ntStatus = pMiniport->PropertyHandlerJackDescription2(
                PropertyRequest,
                ARRAYSIZE(HeadphoneJackDescriptions),
                HeadphoneJackDescriptions,
                JACKDESC2_PRESENCE_DETECT_CAPABILITY // jinlon: IsConnected reflects the real jack state
                );
        }
    }

    return ntStatus;
} // PropertyHandler_HeadphoneTopoFilter

//=============================================================================
NTSTATUS
PropertyHandler_HeadphoneTopology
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

    DPF_ENTER(("[PropertyHandler_HeadphoneTopology]"));

    // PropertryRequest structure is filled by portcls. 
    // MajorTarget is a pointer to miniport object for miniports.
    //
    PCMiniportTopology pMiniport = (PCMiniportTopology)PropertyRequest->MajorTarget;

    return pMiniport->PropertyHandlerGeneric(PropertyRequest);
} // PropertyHandler_HeadphoneTopology

#pragma code_seg()

//=============================================================================
// jinlon: jack presence support
#pragma code_seg()
VOID JinlonHeadphoneSetConnected(_In_ BOOL Connected)
{
    HeadphoneJackDescBridge.IsConnected = Connected ? TRUE : FALSE;
}

#pragma code_seg("PAGE")
NTSTATUS EventHandler_HeadphoneJack(_In_ PPCEVENT_REQUEST EventRequest)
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
