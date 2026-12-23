
/*++

Copyright (c) Microsoft Corporation All Rights Reserved

Module Name:

    headsetmictopo.h

Abstract:

    Declaration of topology miniport for the headsetmic (internal).
--*/

#ifndef _SIMPLEAUDIOSAMPLE_HEADSETMICTOPO_H_
#define _SIMPLEAUDIOSAMPLE_HEADSETMICTOPO_H_

NTSTATUS PropertyHandler_HeadsetMicTopoFilter(_In_ PPCPROPERTY_REQUEST PropertyRequest);

NTSTATUS PropertyHandler_HeadsetMicTopology(_In_ PPCPROPERTY_REQUEST PropertyRequest);

// jinlon: jack presence (dynamic IsConnected + KSEVENT_PINCAPS_JACKINFOCHANGE)
NTSTATUS EventHandler_HeadsetMicJack(_In_ PPCEVENT_REQUEST EventRequest);
VOID     JinlonHeadsetMicSetConnected(_In_ BOOL Connected);

#endif // _SIMPLEAUDIOSAMPLE_HEADSETMICTOPO_H_
