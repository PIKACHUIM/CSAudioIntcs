/*++

Copyright (c) Microsoft Corporation All Rights Reserved

Module Name:

    dmictoptable.h

Abstract:

    Declaration of topology tables.
--*/

#ifndef _SIMPLEAUDIOSAMPLE_DMICTOPTABLE_H_
#define _SIMPLEAUDIOSAMPLE_DMICTOPTABLE_H_

//=============================================================================
static
KSDATARANGE DmicTopoPinDataRangesBridge[] =
{
 {
   sizeof(KSDATARANGE),
   0,
   0,
   0,
   STATICGUIDOF(KSDATAFORMAT_TYPE_AUDIO),
   STATICGUIDOF(KSDATAFORMAT_SUBTYPE_ANALOG),
   STATICGUIDOF(KSDATAFORMAT_SPECIFIER_NONE)
 }
};

//=============================================================================
static
PKSDATARANGE DmicTopoPinDataRangePointersBridge[] =
{
  &DmicTopoPinDataRangesBridge[0]
};

// jinlon: jack info change event on the bridge pin
static
PCEVENT_ITEM DmicJackEvents[] =
{
    {
        &KSEVENTSETID_PinCapsChange,
        KSEVENT_PINCAPS_JACKINFOCHANGE,
        KSEVENT_TYPE_ENABLE | KSEVENT_TYPE_BASICSUPPORT,
        EventHandler_DmicJack
    }
};
DEFINE_PCAUTOMATION_TABLE_EVENT(AutomationDmicJackEvent, DmicJackEvents);

//=============================================================================
static
PCPIN_DESCRIPTOR DmicTopoMiniportPins[] =
{
  // KSPIN_TOPO_MIC_ELEMENTS (jack, physical input)
  {
    0,
    0,
    0,                                                  // InstanceCount
    &AutomationDmicJackEvent,                     // AutomationTable (jinlon: jack info change event)
    {                                                   // KsPinDescriptor
      0,                                                // InterfacesCount
      NULL,                                             // Interfaces
      0,                                                // MediumsCount
      NULL,                                             // Mediums
      SIZEOF_ARRAY(DmicTopoPinDataRangePointersBridge),// DataRangesCount
      DmicTopoPinDataRangePointersBridge,            // DataRanges
      KSPIN_DATAFLOW_IN,                                // DataFlow
      KSPIN_COMMUNICATION_NONE,                         // Communication
      &KSNODETYPE_MICROPHONE_ARRAY,                     // Category (2-mic linear array with geometry)
      NULL,                                             // Name
      0                                                 // Reserved
    }
  },
  // KSPIN_TOPO_BRIDGE (to the wave filter)
  {
    0,
    0,
    0,                                                  // InstanceCount
    NULL,                                               // AutomationTable
    {                                                   // KsPinDescriptor
      0,                                                // InterfacesCount
      NULL,                                             // Interfaces
      0,                                                // MediumsCount
      NULL,                                             // Mediums
      SIZEOF_ARRAY(DmicTopoPinDataRangePointersBridge),// DataRangesCount
      DmicTopoPinDataRangePointersBridge,            // DataRanges
      KSPIN_DATAFLOW_OUT,                               // DataFlow
      KSPIN_COMMUNICATION_NONE,                         // Communication
      &KSCATEGORY_AUDIO,                             // Category
      NULL,                                             // Name
      0                                                 // Reserved
    }
  }
};

//=============================================================================
static
KSJACK_DESCRIPTION DmicJackDescBridge =
{
    KSAUDIO_SPEAKER_DIRECTOUT,
    JACKDESC_RGB(0,0,0),                       // built-in
    eConnTypeUnknown,
    eGeoLocFront,
    eGenLocPrimaryBox,
    ePortConnIntegratedDevice,
    TRUE
};

// Only return a KSJACK_DESCRIPTION for the physical bridge pin.
static 
PKSJACK_DESCRIPTION DmicJackDescriptions[] =
{
    &DmicJackDescBridge,
    NULL
};

//=============================================================================
static
PCPROPERTY_ITEM DmicPropertiesVolume[] =
{
    {
    &KSPROPSETID_Audio,
    KSPROPERTY_AUDIO_VOLUMELEVEL,
    KSPROPERTY_TYPE_GET | KSPROPERTY_TYPE_SET | KSPROPERTY_TYPE_BASICSUPPORT,
    PropertyHandler_DmicTopology
    }
};

DEFINE_PCAUTOMATION_TABLE_PROP(AutomationDmicVolume, DmicPropertiesVolume);

//=============================================================================
static
PCPROPERTY_ITEM DmicPropertiesMute[] =
{
  {
    &KSPROPSETID_Audio,
    KSPROPERTY_AUDIO_MUTE,
    KSPROPERTY_TYPE_GET | KSPROPERTY_TYPE_SET | KSPROPERTY_TYPE_BASICSUPPORT,
    PropertyHandler_DmicTopology
  }
};

DEFINE_PCAUTOMATION_TABLE_PROP(AutomationDmicMute, DmicPropertiesMute);

//=============================================================================
// jinlon: no volume/mute nodes. The sample's nodes only stored the values (no
// hardware behind them), so the Windows volume slider did nothing. Without them the
// audio engine applies endpoint volume/mute in software.
static
PCCONNECTION_DESCRIPTOR DmicTopoMiniportConnections[] =
{
    //  FromNode,                 FromPin,                    ToNode,                 ToPin
    {   PCFILTER_NODE,            KSPIN_TOPO_MIC_ELEMENTS,    PCFILTER_NODE,          KSPIN_TOPO_BRIDGE }
};

//=============================================================================
static
PCPROPERTY_ITEM PropertiesDmicTopoFilter[] =
{
    {
        &KSPROPSETID_Jack,
        KSPROPERTY_JACK_DESCRIPTION,
        KSPROPERTY_TYPE_GET |
        KSPROPERTY_TYPE_BASICSUPPORT,
        PropertyHandler_DmicTopoFilter
    },
    {
        &KSPROPSETID_Jack,
        KSPROPERTY_JACK_DESCRIPTION2,
        KSPROPERTY_TYPE_GET |
        KSPROPERTY_TYPE_BASICSUPPORT,
        PropertyHandler_DmicTopoFilter
    },
    {
        &KSPROPSETID_Audio,
        KSPROPERTY_AUDIO_MIC_ARRAY_GEOMETRY,
        KSPROPERTY_TYPE_GET |
        KSPROPERTY_TYPE_BASICSUPPORT,
        PropertyHandler_DmicTopoFilter
    },
    {
        &KSPROPSETID_Audio,
        KSPROPERTY_AUDIO_MIC_SNR,
        KSPROPERTY_TYPE_GET |
        KSPROPERTY_TYPE_BASICSUPPORT,
        PropertyHandler_DmicTopoFilter
    },
    {
        &KSPROPSETID_Audio,
        KSPROPERTY_AUDIO_MIC_SENSITIVITY2,
        KSPROPERTY_TYPE_GET |
        KSPROPERTY_TYPE_BASICSUPPORT,
        PropertyHandler_DmicTopoFilter
    }
};

DEFINE_PCAUTOMATION_TABLE_PROP_EVENT(AutomationDmicTopoFilter, PropertiesDmicTopoFilter, DmicJackEvents);   // jinlon: filter-level jack event

//=============================================================================
static
PCFILTER_DESCRIPTOR DmicTopoMiniportFilterDescriptor =
{
  0,                                            // Version
  &AutomationDmicTopoFilter,                 // AutomationTable
  sizeof(PCPIN_DESCRIPTOR),                     // PinSize
  SIZEOF_ARRAY(DmicTopoMiniportPins),        // PinCount
  DmicTopoMiniportPins,                      // Pins
  sizeof(PCNODE_DESCRIPTOR),                    // NodeSize
  0,                                            // NodeCount
  NULL,                                         // Nodes
  SIZEOF_ARRAY(DmicTopoMiniportConnections), // ConnectionCount
  DmicTopoMiniportConnections,               // Connections
  0,                                            // CategoryCount
  NULL                                          // Categories
};

#endif // _SIMPLEAUDIOSAMPLE_DMICTOPTABLE_H_
