/*++

Copyright (c) Microsoft Corporation All Rights Reserved

Module Name:

    headphonetoptable.h

Abstract:

    Declaration of topology tables.
--*/

#ifndef _SIMPLEAUDIOSAMPLE_HEADPHONETOPTABLE_H_
#define _SIMPLEAUDIOSAMPLE_HEADPHONETOPTABLE_H_

//=============================================================================
static
KSDATARANGE HeadphoneTopoPinDataRangesBridge[] =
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
PKSDATARANGE HeadphoneTopoPinDataRangePointersBridge[] =
{
  &HeadphoneTopoPinDataRangesBridge[0]
};

// jinlon: jack info change event on the bridge pin
static
PCEVENT_ITEM HeadphoneJackEvents[] =
{
    {
        &KSEVENTSETID_PinCapsChange,
        KSEVENT_PINCAPS_JACKINFOCHANGE,
        KSEVENT_TYPE_ENABLE | KSEVENT_TYPE_BASICSUPPORT,
        EventHandler_HeadphoneJack
    }
};
DEFINE_PCAUTOMATION_TABLE_EVENT(AutomationHeadphoneJackEvent, HeadphoneJackEvents);

//=============================================================================
static
PCPIN_DESCRIPTOR HeadphoneTopoMiniportPins[] =
{
  // KSPIN_TOPO_WAVEOUT_SOURCE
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
      SIZEOF_ARRAY(HeadphoneTopoPinDataRangePointersBridge),// DataRangesCount
      HeadphoneTopoPinDataRangePointersBridge,            // DataRanges
      KSPIN_DATAFLOW_IN,                                // DataFlow
      KSPIN_COMMUNICATION_NONE,                         // Communication
      &KSCATEGORY_AUDIO,                                // Category
      NULL,                                             // Name
      0                                                 // Reserved
    }
  },
  // KSPIN_TOPO_LINEOUT_DEST
  {
    0,
    0,
    0,                                                  // InstanceCount
    &AutomationHeadphoneJackEvent,                                               // AutomationTable (jinlon: jack info change event)
    {                                                   // KsPinDescriptor
      0,                                                // InterfacesCount
      NULL,                                             // Interfaces
      0,                                                // MediumsCount
      NULL,                                             // Mediums
      SIZEOF_ARRAY(HeadphoneTopoPinDataRangePointersBridge),// DataRangesCount
      HeadphoneTopoPinDataRangePointersBridge,            // DataRanges
      KSPIN_DATAFLOW_OUT,                               // DataFlow
      KSPIN_COMMUNICATION_NONE,                         // Communication
      &KSNODETYPE_HEADPHONES,                             // Category
      NULL,                                             // Name
      0                                                 // Reserved
    }
  }
};

//=============================================================================
static
KSJACK_DESCRIPTION HeadphoneJackDescBridge =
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
PKSJACK_DESCRIPTION HeadphoneJackDescriptions[] =
{
    NULL,
    &HeadphoneJackDescBridge
};

//=============================================================================
static
PCPROPERTY_ITEM HeadphonePropertiesVolume[] =
{
    {
    &KSPROPSETID_Audio,
    KSPROPERTY_AUDIO_VOLUMELEVEL,
    KSPROPERTY_TYPE_GET | KSPROPERTY_TYPE_SET | KSPROPERTY_TYPE_BASICSUPPORT,
    PropertyHandler_HeadphoneTopology
    }
};

DEFINE_PCAUTOMATION_TABLE_PROP(AutomationHeadphoneVolume, HeadphonePropertiesVolume);

//=============================================================================
static
PCPROPERTY_ITEM HeadphonePropertiesMute[] =
{
  {
    &KSPROPSETID_Audio,
    KSPROPERTY_AUDIO_MUTE,
    KSPROPERTY_TYPE_GET | KSPROPERTY_TYPE_SET | KSPROPERTY_TYPE_BASICSUPPORT,
    PropertyHandler_HeadphoneTopology
  }
};

DEFINE_PCAUTOMATION_TABLE_PROP(AutomationHeadphoneMute, HeadphonePropertiesMute);

//=============================================================================
// jinlon: no volume/mute nodes. The sample's nodes only stored the values (no
// hardware behind them), so the Windows volume slider did nothing. Without them the
// audio engine applies endpoint volume/mute in software.
static
PCCONNECTION_DESCRIPTOR HeadphoneTopoMiniportConnections[] =
{
    //  FromNode,                 FromPin,                    ToNode,                 ToPin
    {   PCFILTER_NODE,            KSPIN_TOPO_WAVEOUT_SOURCE,  PCFILTER_NODE,          KSPIN_TOPO_LINEOUT_DEST }
};

//=============================================================================
static
PCPROPERTY_ITEM PropertiesHeadphoneTopoFilter[] =
{
    {
        &KSPROPSETID_Jack,
        KSPROPERTY_JACK_DESCRIPTION,
        KSPROPERTY_TYPE_GET |
        KSPROPERTY_TYPE_BASICSUPPORT,
        PropertyHandler_HeadphoneTopoFilter
    },
    {
        &KSPROPSETID_Jack,
        KSPROPERTY_JACK_DESCRIPTION2,
        KSPROPERTY_TYPE_GET |
        KSPROPERTY_TYPE_BASICSUPPORT,
        PropertyHandler_HeadphoneTopoFilter
    }
};

DEFINE_PCAUTOMATION_TABLE_PROP_EVENT(AutomationHeadphoneTopoFilter, PropertiesHeadphoneTopoFilter, HeadphoneJackEvents);   // jinlon: filter-level jack event

//=============================================================================
static
PCFILTER_DESCRIPTOR HeadphoneTopoMiniportFilterDescriptor =
{
  0,                                            // Version
  &AutomationHeadphoneTopoFilter,                 // AutomationTable
  sizeof(PCPIN_DESCRIPTOR),                     // PinSize
  SIZEOF_ARRAY(HeadphoneTopoMiniportPins),        // PinCount
  HeadphoneTopoMiniportPins,                      // Pins
  sizeof(PCNODE_DESCRIPTOR),                    // NodeSize
  0,                                            // NodeCount
  NULL,                                         // Nodes
  SIZEOF_ARRAY(HeadphoneTopoMiniportConnections), // ConnectionCount
  HeadphoneTopoMiniportConnections,               // Connections
  0,                                            // CategoryCount
  NULL                                          // Categories
};

#endif // _SIMPLEAUDIOSAMPLE_HEADPHONETOPTABLE_H_
