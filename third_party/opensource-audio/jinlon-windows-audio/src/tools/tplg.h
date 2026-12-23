/* ALSA ASoC topology binary format (from Linux include/uapi/sound/asoc.h, which
 * is licensed GPL-2.0 WITH Linux-syscall-note; these are interface definitions). */
#pragma once
#include <stdint.h>

#define NAMELEN 44                      /* SNDRV_CTL_ELEM_ID_NAME_MAXLEN */
#define TPLG_MAX_CHAN 8
#define TPLG_TLV_SIZE 32
#define TPLG_STREAM_CONFIG_MAX 8
#define TPLG_HW_CONFIG_MAX 8
#define TPLG_MAGIC 0x41536F43

enum {
    TPLG_TYPE_MIXER = 1, TPLG_TYPE_BYTES = 2, TPLG_TYPE_ENUM = 3, TPLG_TYPE_DAPM_GRAPH = 4,
    TPLG_TYPE_DAPM_WIDGET = 5, TPLG_TYPE_DAI_LINK = 6, TPLG_TYPE_PCM = 7, TPLG_TYPE_MANIFEST = 8,
    TPLG_TYPE_CODEC_LINK = 9, TPLG_TYPE_BACKEND_LINK = 10, TPLG_TYPE_PDATA = 11, TPLG_TYPE_DAI = 12,
};
enum { TUPLE_UUID = 0, TUPLE_STRING = 1, TUPLE_BOOL = 2, TUPLE_BYTE = 3, TUPLE_WORD = 4, TUPLE_SHORT = 5 };
enum {
    DAPM_INPUT = 0, DAPM_OUTPUT, DAPM_MUX, DAPM_MIXER, DAPM_PGA, DAPM_OUT_DRV, DAPM_ADC, DAPM_DAC,
    DAPM_SWITCH, DAPM_PRE, DAPM_POST, DAPM_AIF_IN, DAPM_AIF_OUT, DAPM_DAI_IN, DAPM_DAI_OUT,
    DAPM_DAI_LINK, DAPM_BUFFER, DAPM_SCHEDULER, DAPM_EFFECT, DAPM_SIGGEN, DAPM_SRC, DAPM_ASRC,
    DAPM_ENCODER, DAPM_DECODER,
};

#pragma pack(push, 1)
typedef struct { uint32_t magic, abi, version, type, size, vendor_type, payload_size, index, count; } tplg_hdr;
typedef struct { uint32_t token; char uuid[16]; } tplg_uuid_elem;
typedef struct { uint32_t token; uint32_t value; } tplg_value_elem;
typedef struct { uint32_t token; char string[NAMELEN]; } tplg_string_elem;
typedef struct { uint32_t size, type, num_elems; } tplg_vendor_array;   /* elems follow */
typedef struct { uint32_t size; } tplg_private;                         /* data follows */
typedef struct { uint32_t size, type; uint32_t data[TPLG_TLV_SIZE]; } tplg_ctl_tlv;
typedef struct { uint32_t size, reg, shift, id; } tplg_channel;
typedef struct { uint32_t get, put, info; } tplg_io_ops;
typedef struct { uint32_t size, type; char name[NAMELEN]; uint32_t access; tplg_io_ops ops; tplg_ctl_tlv tlv; } tplg_ctl_hdr;
typedef struct {
    uint32_t size; char name[NAMELEN]; uint64_t formats; uint32_t rates, rate_min, rate_max,
    channels_min, channels_max, periods_min, periods_max, period_size_min, period_size_max,
    buffer_size_min, buffer_size_max, sig_bits;
} tplg_stream_caps;
typedef struct { uint32_t size; char name[NAMELEN]; uint64_t format; uint32_t rate, period_bytes, buffer_bytes, channels; } tplg_stream;
typedef struct {
    uint32_t size, id, fmt; uint8_t clock_gated, invert_bclk, invert_fsync, bclk_provider, fsync_provider, mclk_direction;
    uint16_t reserved; uint32_t mclk_rate, bclk_rate, fsync_rate, tdm_slots, tdm_slot_width, tx_slots, rx_slots,
    tx_channels, tx_chanmap[TPLG_MAX_CHAN], rx_channels, rx_chanmap[TPLG_MAX_CHAN];
} tplg_hw_config;
typedef struct { uint32_t size, control_elems, widget_elems, graph_elems, pcm_elems, dai_link_elems, dai_elems, reserved[20]; tplg_private priv; } tplg_manifest;
typedef struct { tplg_ctl_hdr hdr; uint32_t size, min, max, platform_max, invert, num_channels; tplg_channel channel[TPLG_MAX_CHAN]; tplg_private priv; } tplg_mixer_control;
typedef struct {
    tplg_ctl_hdr hdr; uint32_t size, num_channels; tplg_channel channel[TPLG_MAX_CHAN]; uint32_t items, mask, count;
    char texts[16][NAMELEN]; uint32_t values[16 * NAMELEN / 4]; tplg_private priv;
} tplg_enum_control;
typedef struct { tplg_ctl_hdr hdr; uint32_t size, max, mask, base, num_regs; tplg_io_ops ext_ops; tplg_private priv; } tplg_bytes_control;
typedef struct { char sink[NAMELEN], control[NAMELEN], source[NAMELEN]; } tplg_graph_elem;
typedef struct {
    uint32_t size, id; char name[NAMELEN], sname[NAMELEN]; uint32_t reg, shift, mask, subseq, invert, ignore_suspend;
    uint16_t event_flags, event_type; uint32_t num_kcontrols; tplg_private priv;
} tplg_dapm_widget;
typedef struct {
    uint32_t size; char pcm_name[NAMELEN], dai_name[NAMELEN]; uint32_t pcm_id, dai_id, playback, capture, compress;
    tplg_stream stream[TPLG_STREAM_CONFIG_MAX]; uint32_t num_streams; tplg_stream_caps caps[2];
    uint32_t flag_mask, flags; tplg_private priv;
} tplg_pcm;
typedef struct {
    uint32_t size, id; char name[NAMELEN], stream_name[NAMELEN]; tplg_stream stream[TPLG_STREAM_CONFIG_MAX];
    uint32_t num_streams; tplg_hw_config hw_config[TPLG_HW_CONFIG_MAX]; uint32_t num_hw_configs, default_hw_config_id,
    flag_mask, flags; tplg_private priv;
} tplg_link_config;
#pragma pack(pop)
