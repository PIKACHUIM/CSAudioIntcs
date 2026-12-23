
/*++

Copyright (c) Microsoft Corporation All Rights Reserved

Module Name:

    dmictopo.h

Abstract:

    Declaration of topology miniport for the dmic (internal).
--*/

#ifndef _SIMPLEAUDIOSAMPLE_DMICTOPO_H_
#define _SIMPLEAUDIOSAMPLE_DMICTOPO_H_

NTSTATUS PropertyHandler_DmicTopoFilter(_In_ PPCPROPERTY_REQUEST PropertyRequest);

NTSTATUS PropertyHandler_DmicTopology(_In_ PPCPROPERTY_REQUEST PropertyRequest);

// jinlon: jack presence (dynamic IsConnected + KSEVENT_PINCAPS_JACKINFOCHANGE)
NTSTATUS EventHandler_DmicJack(_In_ PPCEVENT_REQUEST EventRequest);
VOID     JinlonDmicSetConnected(_In_ BOOL Connected);

#endif // _SIMPLEAUDIOSAMPLE_DMICTOPO_H_
