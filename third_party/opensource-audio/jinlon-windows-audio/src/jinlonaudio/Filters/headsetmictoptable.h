/*++

Copyright (c) Microsoft Corporation All Rights Reserved

Module Name:

    headsetmictoptable.h

Abstract:

    Declaration of topology tables.
--*/

#ifndef _SIMPLEAUDIOSAMPLE_HEADSETMICTOPTABLE_H_
#define _SIMPLEAUDIOSAMPLE_HEADSETMICTOPTABLE_H_

//=============================================================================
static
KSDATARANGE HeadsetMicTopoPinDataRangesBridge[] =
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
PKSDATARANGE HeadsetMicTopoPinDataRangePointersBridge[] =
{
  &HeadsetMicTopoPinDataRangesBridge[0]
};

// jinlon: jack info change event on the bridge pin
static
PCEVENT_ITEM HeadsetMicJackEvents[] =
{
    {
        &KSEVENTSETID_PinCapsChange,
        KSEVENT_PINCAPS_JACKINFOCHANGE,
        KSEVENT_TYPE_ENABLE | KSEVENT_TYPE_BASICSUPPORT,
        EventHandler_HeadsetMicJack
    }
};
DEFINE_PCAUTOMATION_TABLE_EVENT(AutomationHeadsetMicJackEvent, HeadsetMicJackEvents);

//=============================================================================
static
PCPIN_DESCRIPTOR HeadsetMicTopoMiniportPins[] =
{
  // KSPIN_TOPO_MIC_ELEMENTS (jack, physical input)
  {
    0,
    0,
    0,                                                  // InstanceCount
    &AutomationHeadsetMicJackEvent,                     // AutomationTable (jinlon: jack info change event)
    {                                                   // KsPinDescriptor
      0,                                                // InterfacesCount
      NULL,                                             // Interfaces
      0,                                                // MediumsCount
      NULL,                                             // Mediums
      SIZEOF_ARRAY(HeadsetMicTopoPinDataRangePointersBridge),// DataRangesCount
      HeadsetMicTopoPinDataRangePointersBridge,            // DataRanges
      KSPIN_DATAFLOW_IN,                                // DataFlow
      KSPIN_COMMUNICATION_NONE,                         // Communication
      &KSNODETYPE_HEADSET_MICROPHONE,                              // Category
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
      SIZEOF_ARRAY(HeadsetMicTopoPinDataRangePointersBridge),// DataRangesCount
      HeadsetMicTopoPinDataRangePointersBridge,            // DataRanges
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
KSJACK_DESCRIPTION HeadsetMicJackDescBridge =
{
    KSAUDIO_SPEAKER_STEREO,
    JACKDESC_RGB(0,0,0),                       // black 3.5 mm combo jack
    eConnType3Point5mm,
    eGeoLocLeft,
    eGenLocPrimaryBox,
    ePortConnJack,
    TRUE
};

// Only return a KSJACK_DESCRIPTION for the physical bridge pin.
static 
PKSJACK_DESCRIPTION HeadsetMicJackDescriptions[] =
{
    &HeadsetMicJackDescBridge,
    NULL
};

//=============================================================================
static
PCPROPERTY_ITEM HeadsetMicPropertiesVolume[] =
{
    {
    &KSPROPSETID_Audio,
    KSPROPERTY_AUDIO_VOLUMELEVEL,
    KSPROPERTY_TYPE_GET | KSPROPERTY_TYPE_SET | KSPROPERTY_TYPE_BASICSUPPORT,
    PropertyHandler_HeadsetMicTopology
    }
};

DEFINE_PCAUTOMATION_TABLE_PROP(AutomationHeadsetMicVolume, HeadsetMicPropertiesVolume);

//=============================================================================
static
PCPROPERTY_ITEM HeadsetMicPropertiesMute[] =
{
  {
    &KSPROPSETID_Audio,
    KSPROPERTY_AUDIO_MUTE,
    KSPROPERTY_TYPE_GET | KSPROPERTY_TYPE_SET | KSPROPERTY_TYPE_BASICSUPPORT,
    PropertyHandler_HeadsetMicTopology
  }
};

DEFINE_PCAUTOMATION_TABLE_PROP(AutomationHeadsetMicMute, HeadsetMicPropertiesMute);

//=============================================================================
// jinlon: no volume/mute nodes. The sample's nodes only stored the values (no
// hardware behind them), so the Windows volume slider did nothing. Without them the
// audio engine applies endpoint volume/mute in software.
static
PCCONNECTION_DESCRIPTOR HeadsetMicTopoMiniportConnections[] =
{
    //  FromNode,                 FromPin,                    ToNode,                 ToPin
    {   PCFILTER_NODE,            KSPIN_TOPO_MIC_ELEMENTS,    PCFILTER_NODE,          KSPIN_TOPO_BRIDGE }
};

//=============================================================================
static
PCPROPERTY_ITEM PropertiesHeadsetMicTopoFilter[] =
{
    {
        &KSPROPSETID_Jack,
        KSPROPERTY_JACK_DESCRIPTION,
        KSPROPERTY_TYPE_GET |
        KSPROPERTY_TYPE_BASICSUPPORT,
        PropertyHandler_HeadsetMicTopoFilter
    },
    {
        &KSPROPSETID_Jack,
        KSPROPERTY_JACK_DESCRIPTION2,
        KSPROPERTY_TYPE_GET |
        KSPROPERTY_TYPE_BASICSUPPORT,
        PropertyHandler_HeadsetMicTopoFilter
    }
};

DEFINE_PCAUTOMATION_TABLE_PROP_EVENT(AutomationHeadsetMicTopoFilter, PropertiesHeadsetMicTopoFilter, HeadsetMicJackEvents);   // jinlon: filter-level jack event

//=============================================================================
static
PCFILTER_DESCRIPTOR HeadsetMicTopoMiniportFilterDescriptor =
{
  0,                                            // Version
  &AutomationHeadsetMicTopoFilter,                 // AutomationTable
  sizeof(PCPIN_DESCRIPTOR),                     // PinSize
  SIZEOF_ARRAY(HeadsetMicTopoMiniportPins),        // PinCount
  HeadsetMicTopoMiniportPins,                      // Pins
  sizeof(PCNODE_DESCRIPTOR),                    // NodeSize
  0,                                            // NodeCount
  NULL,                                         // Nodes
  SIZEOF_ARRAY(HeadsetMicTopoMiniportConnections), // ConnectionCount
  HeadsetMicTopoMiniportConnections,               // Connections
  0,                                            // CategoryCount
  NULL                                          // Categories
};

#endif // _SIMPLEAUDIOSAMPLE_HEADSETMICTOPTABLE_H_
