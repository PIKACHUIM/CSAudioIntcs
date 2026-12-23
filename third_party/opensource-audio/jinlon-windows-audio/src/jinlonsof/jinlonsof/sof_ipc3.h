/*
 * SOF IPC3 message layouts (subset), from Linux include/sound/sof/{header,topology,
 * dai,dai-intel,stream,control,info}.h - dual licensed (GPL-2.0-only OR BSD-3-Clause),
 * Copyright(c) Intel Corporation; used under BSD-3-Clause.
 * Sizes are checked against the values computed from the original headers.
 * Usable from both kernel and user mode (only needs UINT8/16/32 or stdint).
 */
#pragma once

#ifndef JSOF_TYPES_DEFINED
#include <stdint.h>
typedef uint8_t  j_u8;
typedef uint16_t j_u16;
typedef uint32_t j_u32;
typedef int16_t  j_s16;
typedef int32_t  j_s32;
#endif

/* global message types (bits 31..28) and command types (bits 27..16) */
#define SOF_GLB_TYPE(x)            ((j_u32)(x) << 28)
#define SOF_CMD_TYPE(x)            ((j_u32)(x) << 16)
#define SOF_IPC_GLB_REPLY          SOF_GLB_TYPE(0x1U)
#define SOF_IPC_GLB_TPLG_MSG       SOF_GLB_TYPE(0x3U)
#define SOF_IPC_GLB_COMP_MSG       SOF_GLB_TYPE(0x5U)
#define SOF_IPC_GLB_STREAM_MSG     SOF_GLB_TYPE(0x6U)
#define SOF_IPC_GLB_FW_READY_      SOF_GLB_TYPE(0x7U)
#define SOF_IPC_GLB_DAI_MSG        SOF_GLB_TYPE(0x8U)
#define SOF_IPC_GLB_TRACE_MSG      SOF_GLB_TYPE(0x9U)

#define SOF_IPC_TPLG_COMP_NEW      SOF_CMD_TYPE(0x001)
#define SOF_IPC_TPLG_COMP_CONNECT  SOF_CMD_TYPE(0x003)
#define SOF_IPC_TPLG_PIPE_NEW      SOF_CMD_TYPE(0x010)
#define SOF_IPC_TPLG_PIPE_COMPLETE SOF_CMD_TYPE(0x013)
#define SOF_IPC_TPLG_BUFFER_NEW    SOF_CMD_TYPE(0x020)
#define SOF_IPC_COMP_SET_VALUE     SOF_CMD_TYPE(0x001)
#define SOF_IPC_DAI_CONFIG         SOF_CMD_TYPE(0x001)
#define SOF_IPC_STREAM_PCM_PARAMS  SOF_CMD_TYPE(0x001)
#define SOF_IPC_STREAM_PCM_FREE    SOF_CMD_TYPE(0x003)
#define SOF_IPC_STREAM_TRIG_START  SOF_CMD_TYPE(0x004)
#define SOF_IPC_STREAM_TRIG_STOP   SOF_CMD_TYPE(0x005)
#define SOF_IPC_STREAM_POSITION    SOF_CMD_TYPE(0x00a)

enum { SOF_COMP_NONE = 0, SOF_COMP_HOST = 1, SOF_COMP_DAI = 2, SOF_COMP_VOLUME = 5, SOF_COMP_BUFFER = 12 };
enum { SOF_IPC_FRAME_S16_LE = 0, SOF_IPC_FRAME_S24_4LE = 1, SOF_IPC_FRAME_S32_LE = 2, SOF_IPC_FRAME_FLOAT = 3 };
enum { SOF_IPC_STREAM_PLAYBACK = 0, SOF_IPC_STREAM_CAPTURE = 1 };
enum { SOF_IPC_BUFFER_INTERLEAVED = 0 };
enum { SOF_DAI_INTEL_NONE = 0, SOF_DAI_INTEL_SSP = 1, SOF_DAI_INTEL_DMIC = 2, SOF_DAI_INTEL_HDA = 3 };
enum { SOF_CTRL_TYPE_VALUE_CHAN_SET = 1 };
enum { SOF_CTRL_CMD_VOLUME = 0, SOF_CTRL_CMD_SWITCH = 2 };

#define SOF_DAI_FMT_I2S              1
#define SOF_DAI_FMT_DSP_A            4
#define SOF_DAI_FMT_NB_NF            (0 << 8)
#define SOF_DAI_FMT_NB_IF            (2 << 8)
#define SOF_DAI_FMT_IB_NF            (3 << 8)
#define SOF_DAI_FMT_IB_IF            (4 << 8)
#define SOF_DAI_FMT_CBP_CFP          (0 << 12)
#define SOF_DAI_FMT_CBC_CFP          (2 << 12)
#define SOF_DAI_FMT_CBP_CFC          (3 << 12)
#define SOF_DAI_FMT_CBC_CFC          (4 << 12)
#define SOF_DAI_FMT_INV_MASK         0x0f00
#define SOF_DAI_FMT_CLOCK_PROVIDER_MASK 0xf000
#define SOF_DAI_CONFIG_FLAGS_HW_PARAMS (1 << 0)
#define SOF_DAI_CONFIG_FLAGS_HW_FREE   (1 << 1)

#define SOF_IPC_EXT_WINDOW      1
#define SOF_IPC_REGION_DOWNBOX  0
#define SOF_IPC_REGION_UPBOX    1
#define SOF_IPC_REGION_STREAM   4
#define SOF_IPC_MAX_ELEMS       16
#define SOF_IPC_MAX_CHANNELS    8
#define VOL_ZERO_DB             (1u << 16)

#pragma warning(push)
#pragma warning(disable:4201) /* nameless union in j_dai_config */
#pragma pack(push, 1)
struct j_hdr { j_u32 size; };
struct j_cmd_hdr { j_u32 size; j_u32 cmd; };
struct j_reply { struct j_cmd_hdr hdr; j_s32 error; };

struct j_comp { struct j_cmd_hdr hdr; j_u32 id, type, pipeline_id, core, ext_data_length; };
struct j_comp_config { struct j_cmd_hdr hdr; j_u32 periods_sink, periods_source, reserved1, frame_fmt, xrun_action, reserved[2]; };
struct j_comp_host { struct j_comp comp; struct j_comp_config config; j_u32 direction, no_irq, dmac_config; };
struct j_comp_dai { struct j_comp comp; struct j_comp_config config; j_u32 direction, dai_index, type, reserved; };
struct j_comp_volume { struct j_comp comp; struct j_comp_config config; j_u32 channels, min_value, max_value, ramp, initial_ramp; };
struct j_buffer { struct j_comp comp; j_u32 size, caps, flags, reserved; };
struct j_pipe_new {
    struct j_cmd_hdr hdr; j_u32 comp_id, pipeline_id, sched_id, core, period, priority, period_mips,
    frames_per_sched, xrun_limit_usecs, time_domain;
};
struct j_pipe_ready { struct j_cmd_hdr hdr; j_u32 comp_id; };
struct j_pipe_comp_connect { struct j_cmd_hdr hdr; j_u32 source_id, sink_id; };

struct j_dai_ssp_params {
    struct j_hdr hdr; j_u16 reserved1, mclk_id; j_u32 mclk_rate, fsync_rate, bclk_rate, tdm_slots, rx_slots, tx_slots,
    sample_valid_bits; j_u16 tdm_slot_width, reserved2; j_u32 mclk_direction; j_u16 frame_pulse_width,
    tdm_per_slot_padding_flag; j_u32 clks_control, quirks, bclk_delay;
};
struct j_dai_config {
    struct j_cmd_hdr hdr; j_u32 type, dai_index; j_u16 format; j_u8 group_id, flags; j_u32 reserved[8];
    union { struct j_dai_ssp_params ssp; j_u8 raw[164]; };   /* largest union member (dmic) is 164 bytes */
};

struct j_host_buffer { struct j_hdr hdr; j_u32 phy_addr, pages, size, reserved[3]; };
struct j_stream_params {
    struct j_hdr hdr; struct j_host_buffer buffer; j_u32 direction, frame_fmt, buffer_fmt, rate;
    j_u16 stream_tag, channels, sample_valid_bytes, sample_container_bytes; j_u32 host_period_bytes;
    j_u16 no_stream_position; j_u8 cont_update_posn, reserved0; j_s16 ext_data_length; j_u8 reserved[2];
    j_u16 chmap[SOF_IPC_MAX_CHANNELS];
};
struct j_pcm_params { struct j_cmd_hdr hdr; j_u32 comp_id, flags, reserved[2]; struct j_stream_params params; };
struct j_pcm_params_reply { struct j_reply rhdr; j_u32 comp_id, posn_offset; };
struct j_stream { struct j_cmd_hdr hdr; j_u32 comp_id; };

struct j_ctrl_value_chan { j_u32 channel, value; };
struct j_ctrl_data {
    struct j_reply rhdr; j_u32 comp_id, type, cmd, index; struct j_host_buffer buffer; j_u32 num_elems,
    elems_remaining, msg_index, reserved[6];
    /* struct j_ctrl_value_chan chanv[] follows */
};

struct j_ext_data_hdr { struct j_cmd_hdr hdr; j_u32 type; };
struct j_window_elem { struct j_hdr hdr; j_u32 type, id, flags, size, offset; };
struct j_window { struct j_ext_data_hdr ext_hdr; j_u32 num_windows; struct j_window_elem window[SOF_IPC_MAX_ELEMS]; };
#pragma pack(pop)
#pragma warning(pop)

/* sizes computed by compiling the original Linux headers (ctrl_data corrected for GCC flex-array rules) */
#define J_ASSERT_SIZE(t, n) typedef char j_size_check_##t[(sizeof(struct t) == (n)) ? 1 : -1]
J_ASSERT_SIZE(j_comp, 28);
J_ASSERT_SIZE(j_comp_config, 36);
J_ASSERT_SIZE(j_comp_host, 76);
J_ASSERT_SIZE(j_comp_dai, 80);
J_ASSERT_SIZE(j_comp_volume, 84);
J_ASSERT_SIZE(j_buffer, 44);
J_ASSERT_SIZE(j_pipe_new, 48);
J_ASSERT_SIZE(j_pipe_comp_connect, 16);
J_ASSERT_SIZE(j_pipe_ready, 12);
J_ASSERT_SIZE(j_dai_ssp_params, 60);
J_ASSERT_SIZE(j_dai_config, 216);
J_ASSERT_SIZE(j_host_buffer, 28);
J_ASSERT_SIZE(j_stream_params, 84);
J_ASSERT_SIZE(j_pcm_params, 108);
J_ASSERT_SIZE(j_pcm_params_reply, 20);
J_ASSERT_SIZE(j_stream, 12);
J_ASSERT_SIZE(j_ctrl_data, 92);   /* GCC size; flexible chanv[] not counted */
J_ASSERT_SIZE(j_reply, 12);
