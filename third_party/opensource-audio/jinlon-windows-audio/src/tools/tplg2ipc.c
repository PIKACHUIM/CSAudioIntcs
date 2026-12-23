/*
 * tplg2ipc - converts selected pipelines of a SOF IPC3 ASoC topology into the exact IPC3
 * messages Linux (sound/soc/sof/ipc3-topology.c) would send, and writes them as a C header.
 *
 * usage: tplg2ipc <file.tplg> <out.h> <pipeline index>...
 *
 * Supported widget types: scheduler, aif_in/aif_out (host), pga (volume), buffer,
 * dai_in/dai_out with SSP links. Anything else in a selected pipeline is an error.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#define _USE_MATH_DEFINES
#include <math.h>

static double pow10db(double db) { return pow(10.0, db / 20.0); }
#include "tplg.h"
#include "../jinlonsof/jinlonsof/sof_ipc3.h"

#define MAXW 128
#define MAXT 64

/* SOF tokens (include/uapi/sound/sof/tokens.h) */
enum {
    TKN_BUF_SIZE = 100, TKN_BUF_CAPS = 101, TKN_BUF_FLAGS = 102,
    TKN_DAI_TYPE = 154, TKN_DAI_INDEX = 155, TKN_DAI_DIRECTION = 156,
    TKN_SCHED_PERIOD = 200, TKN_SCHED_PRIORITY = 201, TKN_SCHED_MIPS = 202, TKN_SCHED_CORE = 203,
    TKN_SCHED_FRAMES = 204, TKN_SCHED_TIME_DOMAIN = 205, TKN_SCHED_DYNAMIC = 206,
    TKN_VOLUME_RAMP_STEP_TYPE = 250, TKN_VOLUME_RAMP_STEP_MS = 251,
    TKN_PCM_DMAC_CONFIG = 353,
    TKN_COMP_PERIOD_SINK_COUNT = 400, TKN_COMP_PERIOD_SOURCE_COUNT = 401, TKN_COMP_FORMAT = 402,
    TKN_COMP_CORE_ID = 404, TKN_COMP_UUID = 405,
    TKN_SSP_CLKS_CONTROL = 500, TKN_SSP_MCLK_ID = 501, TKN_SSP_SAMPLE_BITS = 502,
    TKN_SSP_FRAME_PULSE_WIDTH = 503, TKN_SSP_QUIRKS = 504, TKN_SSP_TDM_PADDING = 505, TKN_SSP_BCLK_DELAY = 506,
};

typedef struct { uint32_t token, type; uint32_t value; char str[NAMELEN + 1]; uint8_t uuid[16]; } tuple;
typedef struct { int nt; tuple t[MAXT]; } tuples;

typedef struct {
    char name[NAMELEN + 1], sname[NAMELEN + 1];
    uint32_t id, index, comp_id;
    tuples tp;
    /* first mixer kcontrol (for pga) */
    int has_mixer; uint32_t mix_min, mix_max, mix_channels; int32_t tlv[3];
} widget;

typedef struct { char sink[NAMELEN + 1], source[NAMELEN + 1]; uint32_t index; } route;
typedef struct { char name[NAMELEN + 1]; uint32_t default_id, num_hw; tplg_hw_config hw[TPLG_HW_CONFIG_MAX]; tuples tp; } link;

static widget W[MAXW]; static int nw;
static route R[256]; static int nr;
static link K[32]; static int nk;

static void die(const char* fmt, ...) { va_list a; va_start(a, fmt); vfprintf(stderr, fmt, a); va_end(a); fputc('\n', stderr); exit(1); }

static void parse_tuples(const uint8_t* p, uint32_t size, tuples* out)
{
    uint32_t off = 0;
    while (off + sizeof(tplg_vendor_array) <= size) {
        const tplg_vendor_array* a = (const tplg_vendor_array*)(p + off);
        if (!a->size || off + a->size > size) break;
        const uint8_t* e = (const uint8_t*)(a + 1);
        for (uint32_t i = 0; i < a->num_elems; i++) {
            if (out->nt >= MAXT) die("too many tuples");
            tuple* t = &out->t[out->nt++]; memset(t, 0, sizeof(*t)); t->type = a->type;
            if (a->type == TUPLE_UUID) { const tplg_uuid_elem* u = (const tplg_uuid_elem*)e + i; t->token = u->token; memcpy(t->uuid, u->uuid, 16); }
            else if (a->type == TUPLE_STRING) { const tplg_string_elem* s = (const tplg_string_elem*)e + i; t->token = s->token; memcpy(t->str, s->string, NAMELEN); }
            else { const tplg_value_elem* v = (const tplg_value_elem*)e + i; t->token = v->token; t->value = v->value; }
        }
        off += a->size;
    }
}

static const tuple* find(const tuples* tp, uint32_t token)
{
    for (int i = 0; i < tp->nt; i++) if (tp->t[i].token == token) return &tp->t[i];
    return NULL;
}
static void get_u32(const tuples* tp, uint32_t token, uint32_t* dst) { const tuple* t = find(tp, token); if (t) *dst = t->value; }
static void get_u16(const tuples* tp, uint32_t token, uint16_t* dst) { const tuple* t = find(tp, token); if (t) *dst = (uint16_t)t->value; }

static uint32_t frame_fmt(const char* s)
{
    if (!strcmp(s, "s16le")) return SOF_IPC_FRAME_S16_LE;
    if (!strcmp(s, "s24le")) return SOF_IPC_FRAME_S24_4LE;
    if (!strcmp(s, "s32le")) return SOF_IPC_FRAME_S32_LE;
    if (!strcmp(s, "float")) return SOF_IPC_FRAME_FLOAT;
    die("unknown format %s", s); return 0;
}
static uint32_t dai_type(const char* s)
{
    if (!strcmp(s, "SSP")) return SOF_DAI_INTEL_SSP;
    if (!strcmp(s, "DMIC")) return SOF_DAI_INTEL_DMIC;
    if (!strcmp(s, "HDA")) return SOF_DAI_INTEL_HDA;
    die("unknown dai type %s", s); return 0;
}
static void get_comp_tokens(const tuples* tp, struct j_comp_config* c)
{
    get_u32(tp, TKN_COMP_PERIOD_SINK_COUNT, &c->periods_sink);
    get_u32(tp, TKN_COMP_PERIOD_SOURCE_COUNT, &c->periods_source);
    const tuple* f = find(tp, TKN_COMP_FORMAT); if (f) c->frame_fmt = frame_fmt(f->str);
}

static size_t skip_ctl(const uint8_t* p, widget* w)
{
    const tplg_ctl_hdr* h = (const tplg_ctl_hdr*)p;
    if (h->ops.info == 1 /* SND_SOC_TPLG_CTL_VOLSW */ || h->ops.info == 4) {
        const tplg_mixer_control* m = (const tplg_mixer_control*)p;
        if (w && !w->has_mixer) {
            w->has_mixer = 1; w->mix_min = m->min; w->mix_max = m->max; w->mix_channels = m->num_channels;
            w->tlv[0] = (int32_t)h->tlv.data[0]; w->tlv[1] = (int32_t)h->tlv.data[1]; w->tlv[2] = (int32_t)h->tlv.data[2];
        }
        return sizeof(*m) + m->priv.size;
    }
    if (h->ops.info == 3 || h->ops.info == 0x41 || h->ops.info == 0x42 || h->ops.info == 0x43) {
        const tplg_enum_control* e = (const tplg_enum_control*)p; return sizeof(*e) + e->priv.size;
    }
    const tplg_bytes_control* b = (const tplg_bytes_control*)p; return sizeof(*b) + b->priv.size;
}

static void load(const char* path)
{
    FILE* f = fopen(path, "rb"); if (!f) die("cannot open %s", path);
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t* buf = malloc(sz); if (fread(buf, 1, sz, f) != (size_t)sz) die("read"); fclose(f);
    uint32_t next_comp_id = 0;
    long off = 0;
    while (off + (long)sizeof(tplg_hdr) <= sz) {
        const tplg_hdr* h = (const tplg_hdr*)(buf + off);
        if (h->magic != TPLG_MAGIC || h->abi != 5) die("bad header at %ld", off);
        const uint8_t* p = buf + off + h->size;
        for (uint32_t i = 0; i < h->count; i++) {
            if (h->type == TPLG_TYPE_DAPM_WIDGET) {
                const tplg_dapm_widget* dw = (const tplg_dapm_widget*)p;
                if (nw >= MAXW) die("too many widgets");
                widget* w = &W[nw++]; memset(w, 0, sizeof(*w));
                memcpy(w->name, dw->name, NAMELEN); memcpy(w->sname, dw->sname, NAMELEN);
                w->id = dw->id; w->index = h->index;
                w->comp_id = next_comp_id++;          /* sof_widget_ready(): sdev->next_comp_id++ */
                parse_tuples((const uint8_t*)(&dw->priv + 1), dw->priv.size, &w->tp);
                p += sizeof(*dw) + dw->priv.size;
                for (uint32_t k = 0; k < dw->num_kcontrols; k++) p += skip_ctl(p, w);
            } else if (h->type == TPLG_TYPE_DAPM_GRAPH) {
                const tplg_graph_elem* g = (const tplg_graph_elem*)p;
                route* r = &R[nr++]; memset(r, 0, sizeof(*r));
                memcpy(r->sink, g->sink, NAMELEN); memcpy(r->source, g->source, NAMELEN); r->index = h->index;
                p += sizeof(*g);
            } else if (h->type == TPLG_TYPE_DAI_LINK || h->type == TPLG_TYPE_BACKEND_LINK) {
                const tplg_link_config* l = (const tplg_link_config*)p;
                link* k = &K[nk++]; memset(k, 0, sizeof(*k));
                memcpy(k->name, l->name, NAMELEN); k->default_id = l->default_hw_config_id;
                k->num_hw = l->num_hw_configs > TPLG_HW_CONFIG_MAX ? TPLG_HW_CONFIG_MAX : l->num_hw_configs;
                memcpy(k->hw, l->hw_config, sizeof(k->hw));
                parse_tuples((const uint8_t*)(&l->priv + 1), l->priv.size, &k->tp);
                p += sizeof(*l) + l->priv.size;
            } else if (h->type == TPLG_TYPE_PCM) {
                const tplg_pcm* c = (const tplg_pcm*)p; p += sizeof(*c) + c->priv.size;
            } else if (h->type == TPLG_TYPE_MANIFEST) {
                const tplg_manifest* m = (const tplg_manifest*)p; p += sizeof(*m) + m->priv.size;
            } else if (h->type == TPLG_TYPE_MIXER || h->type == TPLG_TYPE_BYTES || h->type == TPLG_TYPE_ENUM) {
                p += skip_ctl(p, NULL);
            } else {
                die("unhandled block type %u", h->type);
            }
        }
        off += h->size + h->payload_size;
    }
}

static widget* by_name(const char* n)
{
    for (int i = 0; i < nw; i++) if (!strcmp(W[i].name, n)) return &W[i];
    return NULL;
}

/* ---------------- output ---------------- */
static FILE* out;
static int msg_count;
static char cur_prefix[64];

static void emit(const char* what, const void* msg, uint32_t size)
{
    const uint8_t* b = msg;
    const struct j_cmd_hdr* h = msg;
    if (h->size != size) die("size mismatch in %s", what);
    fprintf(out, "    /* %s: cmd 0x%08x size %u */\n    %u,%u,%u,%u, ", what, h->cmd, size,
        size & 0xff, (size >> 8) & 0xff, (size >> 16) & 0xff, size >> 24);
    for (uint32_t i = 0; i < size; i++) fprintf(out, "0x%02x,%s", b[i], (i % 16 == 15) ? "\n    " : "");
    fprintf(out, "\n");
    msg_count++;
}

static size_t with_uuid(const widget* w, void* msg, size_t base)
{
    const tuple* u = find(&w->tp, TKN_COMP_UUID);
    struct j_comp* c = msg;
    if (u) {
        int nz = 0; for (int i = 0; i < 16; i++) nz |= u->uuid[i];
        if (nz) { memcpy((uint8_t*)msg + base, u->uuid, 16); c->ext_data_length = 16; base += 16; }
    }
    c->hdr.size = (uint32_t)base;
    return base;
}

static void comp_common(const widget* w, struct j_comp* c, uint32_t type)
{
    c->hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_COMP_NEW;
    c->id = w->comp_id; c->type = type; c->pipeline_id = w->index;
    get_u32(&w->tp, TKN_COMP_CORE_ID, &c->core);
}

/* DMIC DAI config (sof_ipc_dai_dmic_params, SOF dai-intel.h), like Linux sof_link_dmic_load.
 * Link tokens: 600 driver version, 601/602 pdmclk min/max, 603/604 duty min/max,
 * 605 num pdm active, 608 fifo rate, 609 fifo bits, 610 unmute ramp ms;
 * per PDM controller in order: 700 id, 701/702 mic a/b enable, 703/704 polarity, 705 clk edge, 706 skew. */
#pragma pack(push, 1)
struct j_dmic_pdm { uint32_t reserved0; uint16_t id, en_a, en_b, pol_a, pol_b, clk_edge, skew, reserved[3]; };
struct j_dmic_params {
    uint32_t reserved0, driver_ipc_version, pdmclk_min, pdmclk_max, fifo_fs, reserved_1;
    uint16_t fifo_bits, fifo_bits_b, duty_min, duty_max;
    uint32_t num_pdm_active, wake_up_time, min_clock_on_time, unmute_ramp_time, reserved[5];
    struct j_dmic_pdm pdm[4];
};
#pragma pack(pop)
#define JINLON_DMIC_PDM_ACTIVE 1

static void emit_dmic_config(const link* k, const struct j_comp_dai* cd, uint32_t flags, const char* sym)
{
    struct j_dai_config c; memset(&c, 0, sizeof(c));
    typedef char dmic_size_check[(sizeof(struct j_dmic_params) == sizeof(c.raw)) ? 1 : -1]; (void)sizeof(dmic_size_check);
    struct j_dmic_params* d = (struct j_dmic_params*)c.raw;
    c.hdr.size = sizeof(c);
    c.hdr.cmd = SOF_IPC_GLB_DAI_MSG | SOF_IPC_DAI_CONFIG;
    c.type = SOF_DAI_INTEL_DMIC;
    c.dai_index = cd->dai_index;
    c.flags = (uint8_t)flags;
    get_u32(&k->tp, 600, &d->driver_ipc_version);
    get_u32(&k->tp, 601, &d->pdmclk_min);
    get_u32(&k->tp, 602, &d->pdmclk_max);
    get_u16(&k->tp, 603, &d->duty_min);
    get_u16(&k->tp, 604, &d->duty_max);
    get_u32(&k->tp, 605, &d->num_pdm_active);
    get_u32(&k->tp, 608, &d->fifo_fs);
    get_u16(&k->tp, 609, &d->fifo_bits);
    get_u32(&k->tp, 610, &d->unmute_ramp_time);
    int p = -1;
    for (int i = 0; i < k->tp.nt; i++) {
        const tuple* t = &k->tp.t[i];
        if (t->token == 700) { if (++p >= 4) die("too many PDM controllers"); d->pdm[p].id = (uint16_t)t->value; continue; }
        if (p < 0) continue;
        switch (t->token) {
        case 701: d->pdm[p].en_a = (uint16_t)t->value; break;
        case 702: d->pdm[p].en_b = (uint16_t)t->value; break;
        case 703: d->pdm[p].pol_a = (uint16_t)t->value; break;
        case 704: d->pdm[p].pol_b = (uint16_t)t->value; break;
        case 705: d->pdm[p].clk_edge = (uint16_t)t->value; break;
        case 706: d->pdm[p].skew = (uint16_t)t->value; break;
        }
    }
    if (d->num_pdm_active < 1 || d->num_pdm_active > 4 || (int)d->num_pdm_active != p + 1 ||
        d->fifo_fs < 8000 || d->pdmclk_min < 100000 || d->pdmclk_max < d->pdmclk_min)
        die("invalid DMIC config for %s (pdm %d/%u)", k->name, p + 1, d->num_pdm_active);
    /* Jinlon has only 2 DMICs (on PDM controller 0; a 4-ch recording showed channels 3+4 silent).
     * Keep only the first PDM controller so the DAI produces 2 channels. */
    if (d->num_pdm_active > JINLON_DMIC_PDM_ACTIVE) {
        for (int i = JINLON_DMIC_PDM_ACTIVE; i < 4; i++) memset(&d->pdm[i], 0, sizeof(d->pdm[i]));
        d->num_pdm_active = JINLON_DMIC_PDM_ACTIVE;
        p = JINLON_DMIC_PDM_ACTIVE - 1;
    }
    fprintf(stderr, "  DMIC%u: ver %u clk %u-%u duty %u-%u fifo %u/%u pdm %u",
        c.dai_index, d->driver_ipc_version, d->pdmclk_min, d->pdmclk_max, d->duty_min, d->duty_max,
        d->fifo_fs, d->fifo_bits, d->num_pdm_active);
    for (int i = 0; i <= p; i++) fprintf(stderr, " [id %u a%u b%u]", d->pdm[i].id, d->pdm[i].en_a, d->pdm[i].en_b);
    fprintf(stderr, "\n");
    if (sym) {
        fprintf(out, "static const unsigned char %s[%u] = {\n    ", sym, (unsigned)sizeof(c));
        const uint8_t* b = (const uint8_t*)&c;
        for (size_t i = 0; i < sizeof(c); i++) fprintf(out, "0x%02x,%s", b[i], (i % 16 == 15) ? "\n    " : "");
        fprintf(out, "\n};\n");
    } else {
        emit("DAI_CONFIG", &c, sizeof(c));
    }
}

static void emit_dai_config(const widget* w, const struct j_comp_dai* cd, uint32_t flags, const char* sym)
{
    link* k = NULL;
    for (int i = 0; i < nk; i++) if (!strcmp(K[i].name, w->sname)) k = &K[i];
    if (!k) die("no link %s for dai %s", w->sname, w->name);
    const tuple* lt = find(&k->tp, TKN_DAI_TYPE); if (!lt) die("link %s has no dai type", k->name);
    if (dai_type(lt->str) == SOF_DAI_INTEL_DMIC) { emit_dmic_config(k, cd, flags, sym); return; }
    if (dai_type(lt->str) != SOF_DAI_INTEL_SSP) die("only SSP/DMIC links are supported (%s)", k->name);

    int cur = 0;
    for (uint32_t i = 0; i < k->num_hw; i++) if (k->hw[i].id == k->default_id) cur = (int)i;
    const tplg_hw_config* hw = &k->hw[cur];

    struct j_dai_config c; memset(&c, 0, sizeof(c));
    c.hdr.size = sizeof(c);
    c.hdr.cmd = SOF_IPC_GLB_DAI_MSG | SOF_IPC_DAI_CONFIG;
    c.format = (uint16_t)hw->fmt;
    c.type = SOF_DAI_INTEL_SSP;
    c.dai_index = cd->dai_index;
    /* sof_dai_set_format */
    c.format &= ~SOF_DAI_FMT_CLOCK_PROVIDER_MASK;
    if (hw->bclk_provider == 0) c.format |= (hw->fsync_provider == 0) ? SOF_DAI_FMT_CBP_CFP : SOF_DAI_FMT_CBP_CFC;
    else c.format |= (hw->fsync_provider == 0) ? SOF_DAI_FMT_CBC_CFP : SOF_DAI_FMT_CBC_CFC;
    c.format &= ~SOF_DAI_FMT_INV_MASK;
    if (hw->invert_bclk) c.format |= hw->invert_fsync ? SOF_DAI_FMT_IB_IF : SOF_DAI_FMT_IB_NF;
    else c.format |= hw->invert_fsync ? SOF_DAI_FMT_NB_IF : SOF_DAI_FMT_NB_NF;
    /* ssp tokens */
    get_u32(&k->tp, TKN_SSP_CLKS_CONTROL, &c.ssp.clks_control);
    get_u16(&k->tp, TKN_SSP_MCLK_ID, &c.ssp.mclk_id);
    get_u32(&k->tp, TKN_SSP_SAMPLE_BITS, &c.ssp.sample_valid_bits);
    get_u16(&k->tp, TKN_SSP_FRAME_PULSE_WIDTH, &c.ssp.frame_pulse_width);
    get_u32(&k->tp, TKN_SSP_QUIRKS, &c.ssp.quirks);
    get_u16(&k->tp, TKN_SSP_TDM_PADDING, &c.ssp.tdm_per_slot_padding_flag);
    get_u32(&k->tp, TKN_SSP_BCLK_DELAY, &c.ssp.bclk_delay);
    c.ssp.mclk_rate = hw->mclk_rate; c.ssp.bclk_rate = hw->bclk_rate; c.ssp.fsync_rate = hw->fsync_rate;
    c.ssp.tdm_slots = hw->tdm_slots; c.ssp.tdm_slot_width = (uint16_t)hw->tdm_slot_width;
    c.ssp.mclk_direction = hw->mclk_direction; c.ssp.rx_slots = hw->rx_slots; c.ssp.tx_slots = hw->tx_slots;
    if (c.ssp.fsync_rate < 8000 || c.ssp.fsync_rate > 192000 || c.ssp.tdm_slots < 1 || c.ssp.tdm_slots > 8)
        die("invalid SSP config for %s", k->name);
    c.flags = (uint8_t)flags;

    fprintf(stderr, "  SSP%u: fmt 0x%04x mclk %u bclk %u fsync %u slots %u x %u valid %u mclk_id %u mclkdir %u\n",
        c.dai_index, c.format, c.ssp.mclk_rate, c.ssp.bclk_rate, c.ssp.fsync_rate, c.ssp.tdm_slots,
        c.ssp.tdm_slot_width, c.ssp.sample_valid_bits, c.ssp.mclk_id, c.ssp.mclk_direction);

    if (sym) {
        /* standalone copy so the driver can resend it with HW_FREE */
        fprintf(out, "static const unsigned char %s[%u] = {\n    ", sym, (unsigned)sizeof(c));
        const uint8_t* b = (const uint8_t*)&c;
        for (size_t i = 0; i < sizeof(c); i++) fprintf(out, "0x%02x,%s", b[i], (i % 16 == 15) ? "\n    " : "");
        fprintf(out, "\n};\n");
    } else {
        emit("DAI_CONFIG", &c, sizeof(c));
    }
}

/* ===================== speaker EQ (ChromeOS Jinlon tuning) =====================
 * Source: ChromiumOS board-overlays overlay-hatch/chromeos-base/chromeos-bsp-hatch/
 * files/jinlon/audio/cras-config/dsp.ini, section [eq2] (CRAS "speaker_eq").
 * Biquads designed with the CRAS formulas (adhd/cras/src/dsp/biquad.c, WebAudio based),
 * quantized like SOF tools/tune/eq/eq_iir_blob_quant.m. DRC from the same file is not
 * possible: the CML SOF 2.2 firmware has no DRC component.
 */
enum { BQ_NONE = 0, BQ_HIGHPASS = 2, BQ_HIGHSHELF = 5, BQ_PEAKING = 6 };
typedef struct { int type; double f, q, gain; } eqband;
/*
 * Speaker EQ tuned for Windows (without ChromeOS's 3-band DRC makeup gain).
 * Based on the Jinlon ChromeOS dsp.ini resonance frequencies, with gentler mid cuts
 * (~50% depth), symmetric L/R stereo image, 140 Hz HPF to protect the tiny speakers,
 * and 0 dB passband gain so it stays loud and open.
 */
static const eqband EQ_LEFT[] = {
    /* Pure 150 Hz HPF in DSP for excursion safety; full ChromeOS B&O [drc]->[eq2] runs in jinlonapo.dll */
    { BQ_HIGHPASS, 150, 0, 0 },
};
static const eqband EQ_RIGHT[] = {
    { BQ_HIGHPASS, 150, 0, 0 },
};
#define EQ_RATE 48000.0
#define EQ_HEADROOM_DB (0.0)    /* 150 Hz Butterworth HPF has 0 dB passband peak */
#define SOF_COMP_EQ_IIR 13
#define SOF_IPC_COMP_SET_DATA_ SOF_CMD_TYPE(0x003)
#define SOF_CTRL_TYPE_DATA_SET_ 5
#define SOF_CTRL_CMD_BINARY_ 3
#define SOF_ABI_MAGIC_ 0x00464F53
#define SOF_ABI_FW_ 0x03016001   /* firmware ABI 3.22.1 (from FW_READY) */
#define EQ_COMP_ID 60            /* unused ids (topology has 52 widgets) */
#define EQ_BUF_ID 61
#define DMIC_EQ_COMP_ID 62       /* 100 Hz HPF on pipeline 3 (built-in DMIC) */
#define DMIC_EQ_BUF_ID 63
#define HSMIC_EQ_COMP_ID 64      /* 100 Hz HPF on pipeline 2 (headset mic) */
#define HSMIC_EQ_BUF_ID 65
static const eqband EQ_DMIC[] = {
    { BQ_HIGHPASS, 100, 0, 0 },
};
static const uint8_t EQ_IIR_UUID[16] = { 0xe6,0xc0,0x50,0x51, 0xf9,0x27, 0xc8,0x4e, 0x83,0x51,0xc7,0x05,0xb6,0x42,0xd1,0x2f };

/* b[3], a[3] (a[0] = 1) */
static void bq_design(const eqband* e, double b[3], double a[3])
{
    double nyq = EQ_RATE / 2, cutoff = e->f / nyq;
    double A, w0, alpha, k, a0;
    switch (e->type) {
    case BQ_HIGHPASS: {        /* CRAS biquad_highpass(cutoff, resonance dB) */
        double res = e->q < 0 ? 0 : e->q;
        double g = pow(10.0, 0.05 * res);
        double d = sqrt((4 - sqrt(16 - 16 / (g * g))) / 2);
        double theta = M_PI * cutoff, sn = 0.5 * d * sin(theta);
        double beta = 0.5 * (1 - sn) / (1 + sn), gamma = (0.5 + beta) * cos(theta);
        double al = 0.25 * (0.5 + beta + gamma);
        b[0] = 2 * al; b[1] = 2 * -2 * al; b[2] = 2 * al; a[0] = 1; a[1] = 2 * -gamma; a[2] = 2 * beta;
        return; }
    case BQ_PEAKING:           /* CRAS biquad_peaking(freq, Q, dB) */
        A = pow(10.0, e->gain / 40); w0 = M_PI * cutoff; alpha = sin(w0) / (2 * e->q); k = cos(w0);
        a0 = 1 + alpha / A;
        b[0] = (1 + alpha * A) / a0; b[1] = (-2 * k) / a0; b[2] = (1 - alpha * A) / a0;
        a[0] = 1; a[1] = (-2 * k) / a0; a[2] = (1 - alpha / A) / a0;
        return;
    case BQ_HIGHSHELF: {       /* CRAS biquad_highshelf(freq, dB), shelf slope S = 1 */
        A = pow(10.0, e->gain / 40); w0 = M_PI * cutoff; k = cos(w0);
        double s = sin(w0), S = 1, beta;
        alpha = 0.5 * s * sqrt((A + 1 / A) * (1 / S - 1) + 2);
        beta = 2 * sqrt(A) * alpha;
        double B0 = A * ((A + 1) + (A - 1) * k + beta), B1 = -2 * A * ((A - 1) + (A + 1) * k);
        double B2 = A * ((A + 1) + (A - 1) * k - beta), A0 = (A + 1) - (A - 1) * k + beta;
        double A1 = 2 * ((A - 1) - (A + 1) * k), A2 = (A + 1) - (A - 1) * k - beta;
        b[0] = B0 / A0; b[1] = B1 / A0; b[2] = B2 / A0; a[0] = 1; a[1] = A1 / A0; a[2] = A2 / A0;
        return; }
    default:
        b[0] = 1; b[1] = b[2] = 0; a[0] = 1; a[1] = a[2] = 0;
    }
}

static double bq_peak(const double b[3], const double a[3])
{
    double m = 0;
    for (int i = 0; i < 1024; i++) {   /* freqz(b, a, 1024): w = pi*i/1024 */
        double w = M_PI * i / 1024, c1 = cos(w), s1 = sin(w), c2 = cos(2 * w), s2 = sin(2 * w);
        double nr = b[0] + b[1] * c1 + b[2] * c2, ni = -(b[1] * s1 + b[2] * s2);
        double dr = a[0] + a[1] * c1 + a[2] * c2, di = -(a[1] * s1 + a[2] * s2);
        double h = sqrt((nr * nr + ni * ni) / (dr * dr + di * di));
        if (h > m) m = h;
    }
    return m;
}

static int32_t q_round(double v, int bits, int qf)
{
    double s = v * pow(2.0, qf), mx = pow(2.0, bits - 1) - 1, mn = -pow(2.0, bits - 1);
    double r = floor(s + 0.5);
    if (s < 0) r = -floor(-s + 0.5);   /* round half away from zero, like Octave round() */
    if (r > mx) { fprintf(stderr, "warning: Q overflow %f\n", v); r = mx; }
    if (r < mn) { fprintf(stderr, "warning: Q overflow %f\n", v); r = mn; }
    return (int32_t)r;
}

/* eq_iir_blob_quant for one response; returns number of int32 words written */
static int eq_response(const eqband* bands, int n, double headroom_db, int32_t* out)
{
    double gain = 1, scale_max = pow(10.0, -6.0 / 20);
    out[0] = n; out[1] = n; out[2] = out[3] = out[4] = out[5] = 0;
    for (int i = 0; i < n; i++) {
        double b[3], a[3];
        bq_design(&bands[i], b, a);
        double scale = scale_max / bq_peak(b, a);
        gain *= 1 / scale;
        for (int j = 0; j < 3; j++) b[j] *= scale;
        int shift = 0; double sgain = 1;
        if (i == n - 1) {
            gain *= pow(10.0, headroom_db / 20);
            shift = -(int)(log(gain) / log(2.0));          /* -fix(log2(gain)) */
            sgain = gain / pow(2.0, -shift);
        }
        int32_t* q = &out[6 + i * 7];
        q[0] = q_round(-a[2], 32, 30); q[1] = q_round(-a[1], 32, 30);
        q[2] = q_round(b[2], 32, 30); q[3] = q_round(b[1], 32, 30); q[4] = q_round(b[0], 32, 30);
        q[5] = shift; q[6] = q_round(sgain, 16, 14);
    }
    return 6 + n * 7;
}

/* Magnitude (dB) of the quantized response as the DSP will compute it vs. the ideal design. */
static void eq_verify(const char* name, const eqband* bands, int n, const int32_t* resp)
{
    static const double F[] = { 60, 100, 150, 300, 590, 850, 1000, 1870, 2800, 4800, 6750, 10700, 16000 };
    fprintf(stderr, "  %s:  f[Hz]  ideal[dB]  quantized[dB]\n", name);
    for (size_t k = 0; k < sizeof(F) / sizeof(F[0]); k++) {
        double w = 2 * M_PI * F[k] / EQ_RATE, ideal = 0, quant = 0;
        for (int i = 0; i < n; i++) {
            double b[3], a[3];
            bq_design(&bands[i], b, a);
            double nr = b[0] + b[1] * cos(w) + b[2] * cos(2 * w), ni = -(b[1] * sin(w) + b[2] * sin(2 * w));
            double dr = 1 + a[1] * cos(w) + a[2] * cos(2 * w), di = -(a[1] * sin(w) + a[2] * sin(2 * w));
            ideal += 10 * log10((nr * nr + ni * ni) / (dr * dr + di * di));
            const int32_t* q = &resp[6 + i * 7];
            double qa2 = -q[0] / 1073741824.0, qa1 = -q[1] / 1073741824.0;
            double qb2 = q[2] / 1073741824.0, qb1 = q[3] / 1073741824.0, qb0 = q[4] / 1073741824.0;
            nr = qb0 + qb1 * cos(w) + qb2 * cos(2 * w); ni = -(qb1 * sin(w) + qb2 * sin(2 * w));
            dr = 1 + qa1 * cos(w) + qa2 * cos(2 * w); di = -(qa1 * sin(w) + qa2 * sin(2 * w));
            quant += 10 * log10((nr * nr + ni * ni) / (dr * dr + di * di));
            if (i == n - 1) quant += 20 * log10(q[6] / 16384.0 * pow(2.0, -q[5]));
        }
        fprintf(stderr, "        %6.0f  %8.2f  %8.2f\n", F[k], ideal, quant);
    }
}

static void emit_spk_eq(widget* pga)
{
    /* 1. EQ IIR component (created without data; coefficients follow via SET_DATA) */
    uint8_t buf[256]; memset(buf, 0, sizeof(buf));
    struct { struct j_comp comp; struct j_comp_config config; uint32_t size, type, reserved[7]; } *p = (void*)buf;
    p->comp.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_COMP_NEW;
    p->comp.id = EQ_COMP_ID; p->comp.type = SOF_COMP_EQ_IIR; p->comp.pipeline_id = pga->index;
    get_u32(&pga->tp, TKN_COMP_CORE_ID, &p->comp.core);
    p->config.hdr.size = sizeof(p->config);
    get_comp_tokens(&pga->tp, &p->config);           /* same periods / s32le as the PGA */
    size_t base = sizeof(*p);
    if (base != 100) die("process comp size %zu", base);
    memcpy(buf + base, EQ_IIR_UUID, 16);
    p->comp.ext_data_length = 16; p->comp.hdr.size = (uint32_t)(base + 16);
    emit("EQIIR7.0 (speaker EQ)", buf, p->comp.hdr.size);

    /* 2. buffer after the EQ, same size/caps as the buffer feeding the DAI */
    widget* src = NULL;
    for (int i = 0; i < nr; i++) if (R[i].index == pga->index) {
        widget* s = by_name(R[i].source); widget* d = by_name(R[i].sink);
        if (s && d && s->id == DAPM_BUFFER && (d->id == DAPM_DAI_IN || d->id == DAPM_DAI_OUT)) src = s;
    }
    if (!src) die("no buffer feeding the DAI");
    struct j_buffer bb; memset(&bb, 0, sizeof(bb));
    bb.comp.hdr.size = sizeof(bb); bb.comp.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_BUFFER_NEW;
    bb.comp.id = EQ_BUF_ID; bb.comp.type = SOF_COMP_BUFFER; bb.comp.pipeline_id = src->index;
    get_u32(&src->tp, TKN_COMP_CORE_ID, &bb.comp.core);
    get_u32(&src->tp, TKN_BUF_SIZE, &bb.size); get_u32(&src->tp, TKN_BUF_CAPS, &bb.caps); get_u32(&src->tp, TKN_BUF_FLAGS, &bb.flags);
    emit("BUF7.2 (after EQ)", &bb, sizeof(bb));

    /* 3. coefficient blob: sof_eq_iir_config, 2 channels -> responses 0 (L) and 1 (R) */
    int32_t blob[512]; memset(blob, 0, sizeof(blob));
    int w = 9;                                        /* size, ch, nresp, reserved[4], assign[2] */
    blob[1] = 2; blob[2] = 2; blob[7] = 0; blob[8] = 1;
    int nl = (int)(sizeof(EQ_LEFT) / sizeof(EQ_LEFT[0])), nrr = (int)(sizeof(EQ_RIGHT) / sizeof(EQ_RIGHT[0]));
    int wl = w;
    w += eq_response(EQ_LEFT, nl, EQ_HEADROOM_DB, &blob[w]);
    int wr = w;
    w += eq_response(EQ_RIGHT, nrr, EQ_HEADROOM_DB, &blob[w]);
    eq_verify("left", EQ_LEFT, nl, &blob[wl]);
    eq_verify("right", EQ_RIGHT, nrr, &blob[wr]);
    uint32_t blob_bytes = (uint32_t)w * 4;
    blob[0] = (int32_t)blob_bytes;
    if (blob_bytes > 1024) die("EQ blob too large");
    fprintf(stderr, "  speaker EQ blob %u bytes\n", blob_bytes);

    /* 4. SET_DATA, split like sof_ipc3_set_get_data(): header = ctrl_data + abi_hdr per chunk */
    const uint32_t max_msg = 384, hdr_bytes = 92 + 32, payload = max_msg - hdr_bytes;
    uint32_t remaining = blob_bytes, off = 0;
    for (uint32_t idx = 0; remaining; idx++) {
        uint8_t m[384]; memset(m, 0, sizeof(m));
        struct j_ctrl_data* c = (struct j_ctrl_data*)m;
        uint32_t* abi = (uint32_t*)(m + 92);
        uint32_t send = remaining < payload ? remaining : payload;
        remaining -= send;
        c->rhdr.hdr.size = hdr_bytes + send; c->rhdr.hdr.cmd = SOF_IPC_GLB_COMP_MSG | SOF_IPC_COMP_SET_DATA_;
        c->comp_id = EQ_COMP_ID; c->type = SOF_CTRL_TYPE_DATA_SET_; c->cmd = SOF_CTRL_CMD_BINARY_; c->index = 0;
        c->num_elems = send; c->elems_remaining = remaining; c->msg_index = idx;
        abi[0] = SOF_ABI_MAGIC_; abi[1] = 0; abi[2] = blob_bytes; abi[3] = SOF_ABI_FW_;
        memcpy(m + hdr_bytes, (uint8_t*)blob + off, send);
        off += send;
        char what[64]; snprintf(what, sizeof(what), "EQ coefficients part %u", idx);
        emit(what, m, c->rhdr.hdr.size);
    }
}

static void emit_mic_hpf(widget* host, widget* pga, uint32_t comp_id, uint32_t buf_id, const char* tag)
{
    /* 1. EQ IIR component (100 Hz Butterworth high-pass filter) */
    uint8_t buf[256]; memset(buf, 0, sizeof(buf));
    struct { struct j_comp comp; struct j_comp_config config; uint32_t size, type, reserved[7]; } *p = (void*)buf;
    p->comp.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_COMP_NEW;
    p->comp.id = comp_id; p->comp.type = SOF_COMP_EQ_IIR; p->comp.pipeline_id = host->index;
    get_u32(&host->tp, TKN_COMP_CORE_ID, &p->comp.core);
    p->config.hdr.size = sizeof(p->config);
    if (pga) {
        get_comp_tokens(&pga->tp, &p->config);
    } else {
        p->config.periods_sink = 2; p->config.periods_source = 2; p->config.frame_fmt = 2; /* S32_LE */
    }
    size_t base = sizeof(*p);
    if (base != 100) die("process comp size %zu", base);
    memcpy(buf + base, EQ_IIR_UUID, 16);
    p->comp.ext_data_length = 16; p->comp.hdr.size = (uint32_t)(base + 16);
    char label[64]; snprintf(label, sizeof(label), "EQIIR%u.0 (%s 100Hz HPF)", host->index, tag);
    emit(label, buf, p->comp.hdr.size);

    /* 2. buffer after the EQ, same size/caps as the buffer feeding the host */
    widget* src = NULL;
    for (int i = 0; i < nr; i++) if (R[i].index == host->index) {
        widget* s = by_name(R[i].source); widget* d = by_name(R[i].sink);
        if (s && d && s->id == DAPM_BUFFER && d == host) src = s;
    }
    if (!src) die("no buffer feeding capture host %s", host->name);
    struct j_buffer bb; memset(&bb, 0, sizeof(bb));
    bb.comp.hdr.size = sizeof(bb); bb.comp.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_BUFFER_NEW;
    bb.comp.id = buf_id; bb.comp.type = SOF_COMP_BUFFER; bb.comp.pipeline_id = src->index;
    get_u32(&src->tp, TKN_COMP_CORE_ID, &bb.comp.core);
    get_u32(&src->tp, TKN_BUF_SIZE, &bb.size); get_u32(&src->tp, TKN_BUF_CAPS, &bb.caps); get_u32(&src->tp, TKN_BUF_FLAGS, &bb.flags);
    snprintf(label, sizeof(label), "BUF%u.eq (after %s HPF)", host->index, tag);
    emit(label, &bb, sizeof(bb));

    /* 3. coefficient blob: 2 channels -> same response 0 (100 Hz HPF, 0 dB headroom) */
    int32_t blob[128]; memset(blob, 0, sizeof(blob));
    int w = 9;
    blob[1] = 2; blob[2] = 1; blob[7] = 0; blob[8] = 0;
    int nd = (int)(sizeof(EQ_DMIC) / sizeof(EQ_DMIC[0]));
    int wd = w;
    w += eq_response(EQ_DMIC, nd, 0.0, &blob[w]);
    eq_verify(tag, EQ_DMIC, nd, &blob[wd]);
    uint32_t blob_bytes = (uint32_t)w * 4;
    blob[0] = (int32_t)blob_bytes;
    fprintf(stderr, "  %s HPF EQ blob %u bytes\n", tag, blob_bytes);

    /* 4. SET_DATA */
    const uint32_t max_msg = 384, hdr_bytes = 92 + 32, payload = max_msg - hdr_bytes;
    uint32_t remaining = blob_bytes, off = 0;
    for (uint32_t idx = 0; remaining; idx++) {
        uint8_t m[384]; memset(m, 0, sizeof(m));
        struct j_ctrl_data* c = (struct j_ctrl_data*)m;
        uint32_t* abi = (uint32_t*)(m + 92);
        uint32_t send = remaining < payload ? remaining : payload;
        remaining -= send;
        c->rhdr.hdr.size = hdr_bytes + send; c->rhdr.hdr.cmd = SOF_IPC_GLB_COMP_MSG | SOF_IPC_COMP_SET_DATA_;
        c->comp_id = comp_id; c->type = SOF_CTRL_TYPE_DATA_SET_; c->cmd = SOF_CTRL_CMD_BINARY_; c->index = 0;
        c->num_elems = send; c->elems_remaining = remaining; c->msg_index = idx;
        abi[0] = SOF_ABI_MAGIC_; abi[1] = 0; abi[2] = blob_bytes; abi[3] = SOF_ABI_FW_;
        memcpy(m + hdr_bytes, (uint8_t*)blob + off, send);
        off += send;
        char what[64]; snprintf(what, sizeof(what), "%s HPF coefficients part %u", tag, idx);
        emit(what, m, c->rhdr.hdr.size);
    }
}

static void gen_pipeline(uint32_t idx, int with_eq)
{
    widget* sched = NULL; widget* host = NULL; widget* pga = NULL; widget* dai = NULL;
    for (int i = 0; i < nw; i++) if (W[i].index == idx && W[i].id == DAPM_SCHEDULER) sched = &W[i];
    if (!sched) die("pipeline %u has no scheduler widget", idx);
    snprintf(cur_prefix, sizeof(cur_prefix), "JSOF_PIPE%u", idx);

    /* DAI config blobs first (outside the message array) */
    for (int i = 0; i < nw && !with_eq; i++) {
        widget* w = &W[i];
        if (w->index != idx || (w->id != DAPM_DAI_IN && w->id != DAPM_DAI_OUT)) continue;
        struct j_comp_dai cd; memset(&cd, 0, sizeof(cd));
        get_u32(&w->tp, TKN_DAI_INDEX, &cd.dai_index);
        char sym[96]; snprintf(sym, sizeof(sym), "%s_DAI_CONFIG_HW_FREE", cur_prefix);
        emit_dai_config(w, &cd, SOF_DAI_CONFIG_FLAGS_HW_FREE, sym);
    }

    fprintf(out, "static const unsigned char %s_SETUP%s[] = {\n", cur_prefix, with_eq ? "_EQ" : "");
    msg_count = 0;

    /* Linux order (observed in the IPC trace): pipeline, then the other widgets in
     * reverse load order (dai, buffers, pga, host), then routes, then pipe complete. */
    {
        struct j_pipe_new p; memset(&p, 0, sizeof(p));
        p.hdr.size = sizeof(p); p.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_PIPE_NEW;
        p.pipeline_id = sched->index; p.comp_id = sched->comp_id;
        widget* first = by_name(sched->sname); if (!first) die("scheduler refers to unknown %s", sched->sname);
        p.sched_id = first->comp_id;
        get_u32(&sched->tp, TKN_SCHED_PERIOD, &p.period); get_u32(&sched->tp, TKN_SCHED_PRIORITY, &p.priority);
        get_u32(&sched->tp, TKN_SCHED_MIPS, &p.period_mips); get_u32(&sched->tp, TKN_SCHED_CORE, &p.core);
        get_u32(&sched->tp, TKN_SCHED_FRAMES, &p.frames_per_sched); get_u32(&sched->tp, TKN_SCHED_TIME_DOMAIN, &p.time_domain);
        const tuple* dyn = find(&sched->tp, TKN_SCHED_DYNAMIC);
        if (dyn && dyn->value) die("dynamic pipelines are not supported");
        if (p.core != 0) die("pipeline on core %u not supported", p.core);
        emit(sched->name, &p, sizeof(p));
    }
    for (int i = nw - 1; i >= 0; i--) {
        widget* w = &W[i];
        if (w->index != idx || w->id == DAPM_SCHEDULER) continue;
        uint8_t buf[512]; memset(buf, 0, sizeof(buf));
        switch (w->id) {
        case DAPM_DAI_IN: case DAPM_DAI_OUT: {
            struct j_comp_dai* cd = (struct j_comp_dai*)buf;
            comp_common(w, &cd->comp, SOF_COMP_DAI);
            cd->config.hdr.size = sizeof(cd->config);
            const tuple* t = find(&w->tp, TKN_DAI_TYPE); if (!t) die("dai %s without type", w->name);
            cd->type = dai_type(t->str);
            get_u32(&w->tp, TKN_DAI_INDEX, &cd->dai_index); get_u32(&w->tp, TKN_DAI_DIRECTION, &cd->direction);
            get_comp_tokens(&w->tp, &cd->config);
            emit(w->name, buf, (uint32_t)with_uuid(w, buf, sizeof(*cd)));
            emit_dai_config(w, cd, SOF_DAI_CONFIG_FLAGS_HW_PARAMS, NULL);
            dai = w;
            break; }
        case DAPM_BUFFER: {
            struct j_buffer* b = (struct j_buffer*)buf;
            b->comp.hdr.size = sizeof(*b); b->comp.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_BUFFER_NEW;
            b->comp.id = w->comp_id; b->comp.type = SOF_COMP_BUFFER; b->comp.pipeline_id = w->index;
            get_u32(&w->tp, TKN_COMP_CORE_ID, &b->comp.core);
            get_u32(&w->tp, TKN_BUF_SIZE, &b->size); get_u32(&w->tp, TKN_BUF_CAPS, &b->caps); get_u32(&w->tp, TKN_BUF_FLAGS, &b->flags);
            emit(w->name, b, sizeof(*b));
            break; }
        case DAPM_PGA: {
            struct j_comp_volume* v = (struct j_comp_volume*)buf;
            comp_common(w, &v->comp, SOF_COMP_VOLUME);
            v->config.hdr.size = sizeof(v->config);
            get_u32(&w->tp, TKN_VOLUME_RAMP_STEP_TYPE, &v->ramp); get_u32(&w->tp, TKN_VOLUME_RAMP_STEP_MS, &v->initial_ramp);
            get_comp_tokens(&w->tp, &v->config);
            if (!w->has_mixer || w->mix_max < 2) die("pga %s without volume control", w->name);
            /* volume_table[min]/[max]: step 0 is muted (tlv mute flag) -> 0; max step is the tlv max */
            int mute = w->tlv[2] != 0;
            double dbmin = w->tlv[0] / 100.0, step = w->tlv[1] / 100.0;
            double dbmax = dbmin + step * w->mix_max;
            v->min_value = (mute && w->mix_min == 0) ? 0 : (uint32_t)(65536.0 * pow10db(dbmin + step * w->mix_min));
            v->max_value = (uint32_t)(65536.0 * pow10db(dbmax) + 0.5);
            v->channels = w->mix_channels;
            emit(w->name, buf, (uint32_t)with_uuid(w, buf, sizeof(*v)));
            /* sof_ipc3_control_load_volume + kcontrol setup: SET_VALUE (0 dB, or +18 dB on pipeline 2 headset mic
             * where rt5682 analog boost is 0 dB to avoid preamp hiss) */
            uint32_t init_vol = (w->index == 2) ? (uint32_t)(65536.0 * pow10db(18.0) + 0.5) : VOL_ZERO_DB;
            if (init_vol > v->max_value) init_vol = v->max_value;
            uint8_t cb[256]; memset(cb, 0, sizeof(cb));
            struct j_ctrl_data* cdata = (struct j_ctrl_data*)cb;
            struct j_ctrl_value_chan* chanv = (struct j_ctrl_value_chan*)(cdata + 1);
            uint32_t sz = (uint32_t)(sizeof(*cdata) + w->mix_channels * sizeof(*chanv));
            cdata->rhdr.hdr.size = sz; cdata->rhdr.hdr.cmd = SOF_IPC_GLB_COMP_MSG | SOF_IPC_COMP_SET_VALUE;
            cdata->comp_id = w->comp_id; cdata->type = SOF_CTRL_TYPE_VALUE_CHAN_SET; cdata->cmd = SOF_CTRL_CMD_VOLUME;
            cdata->num_elems = w->mix_channels;
            for (uint32_t c = 0; c < w->mix_channels; c++) { chanv[c].channel = c; chanv[c].value = init_vol; }
            emit(w->index == 2 ? "volume +18dB" : "volume 0dB", cdata, sz);
            fprintf(stderr, "  %s: volume min 0x%x max 0x%x ch %u ramp %u/%u fmt %u\n", w->name, v->min_value, v->max_value,
                v->channels, v->ramp, v->initial_ramp, v->config.frame_fmt);
            pga = w;
            break; }
        case DAPM_AIF_IN: case DAPM_AIF_OUT: {
            struct j_comp_host* hc = (struct j_comp_host*)buf;
            comp_common(w, &hc->comp, SOF_COMP_HOST);
            hc->config.hdr.size = sizeof(hc->config);
            hc->direction = (w->id == DAPM_AIF_OUT) ? SOF_IPC_STREAM_CAPTURE : SOF_IPC_STREAM_PLAYBACK;
            get_u32(&w->tp, TKN_PCM_DMAC_CONFIG, &hc->dmac_config);
            get_comp_tokens(&w->tp, &hc->config);
            emit(w->name, buf, (uint32_t)with_uuid(w, buf, sizeof(*hc)));
            host = w;
            break; }
        default:
            die("widget %s type %u not supported", w->name, w->id);
        }
    }
    if (with_eq) {
        if (idx == 3) {
            if (!host) die("DMIC EQ needs a host widget in pipeline %u", idx);
            emit_mic_hpf(host, NULL, DMIC_EQ_COMP_ID, DMIC_EQ_BUF_ID, "dmic_hpf");
        } else if (idx == 2) {
            if (!host || !pga) die("HsMic EQ needs host+PGA in pipeline %u", idx);
            emit_mic_hpf(host, pga, HSMIC_EQ_COMP_ID, HSMIC_EQ_BUF_ID, "hsmic_hpf");
        } else {
            if (!pga) die("EQ needs a PGA in pipeline %u", idx);
            emit_spk_eq(pga);
        }
    }
    for (int i = 0; i < nr; i++) {
        route* r = &R[i];
        if (r->index != idx) continue;
        widget* src = by_name(r->source); widget* snk = by_name(r->sink);
        if (!src || !snk) die("route %s -> %s has unknown widget", r->source, r->sink);
        struct j_pipe_comp_connect c; memset(&c, 0, sizeof(c));
        c.hdr.size = sizeof(c); c.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_COMP_CONNECT;
        char what[128];
        if (with_eq && idx != 2 && idx != 3 && src->id == DAPM_BUFFER && (snk->id == DAPM_DAI_IN || snk->id == DAPM_DAI_OUT)) {
            /* buffer -> EQ -> new buffer -> DAI */
            uint32_t chain[4] = { src->comp_id, EQ_COMP_ID, EQ_BUF_ID, snk->comp_id };
            for (int k = 0; k < 3; k++) {
                c.source_id = chain[k]; c.sink_id = chain[k + 1];
                snprintf(what, sizeof(what), "connect %u -> %u (EQ chain)", chain[k], chain[k + 1]);
                emit(what, &c, sizeof(c));
            }
            continue;
        }
        if (with_eq && (idx == 2 || idx == 3) && src->id == DAPM_BUFFER && snk->id == DAPM_AIF_OUT) {
            /* buffer -> mic HPF EQ -> new buffer -> host */
            uint32_t eq_id = (idx == 3) ? DMIC_EQ_COMP_ID : HSMIC_EQ_COMP_ID;
            uint32_t buf_id = (idx == 3) ? DMIC_EQ_BUF_ID : HSMIC_EQ_BUF_ID;
            uint32_t chain[4] = { src->comp_id, eq_id, buf_id, snk->comp_id };
            for (int k = 0; k < 3; k++) {
                c.source_id = chain[k]; c.sink_id = chain[k + 1];
                snprintf(what, sizeof(what), "connect %u -> %u (mic HPF chain)", chain[k], chain[k + 1]);
                emit(what, &c, sizeof(c));
            }
            continue;
        }
        c.source_id = src->comp_id; c.sink_id = snk->comp_id;
        snprintf(what, sizeof(what), "connect %s -> %s", src->name, snk->name);
        emit(what, &c, sizeof(c));
    }
    {
        struct j_pipe_ready rdy; memset(&rdy, 0, sizeof(rdy));
        rdy.hdr.size = sizeof(rdy); rdy.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_PIPE_COMPLETE;
        rdy.comp_id = sched->comp_id;
        emit("pipe complete", &rdy, sizeof(rdy));
    }
    fprintf(out, "    0,0,0,0 /* end */\n};\n");
    if (with_eq) {
        fprintf(out, "#define %s_EQ_MSG_COUNT %d\n#define %s_EQ_COMP_ID %u\n\n", cur_prefix, msg_count, cur_prefix,
            idx == 3 ? (unsigned)DMIC_EQ_COMP_ID : idx == 2 ? (unsigned)HSMIC_EQ_COMP_ID : (unsigned)EQ_COMP_ID);
        fprintf(stderr, "pipeline %u with EQ: %d messages\n", idx, msg_count);
        return;
    }
    fprintf(out, "#define %s_MSG_COUNT %d\n", cur_prefix, msg_count);
    if (host) fprintf(out, "#define %s_HOST_COMP_ID %u /* %s */\n#define %s_HOST_DIRECTION %u\n", cur_prefix, host->comp_id, host->name,
        cur_prefix, host->id == DAPM_AIF_OUT ? 1u : 0u);
    if (pga) fprintf(out, "#define %s_PGA_COMP_ID %u /* %s */\n#define %s_PGA_CHANNELS %u\n", cur_prefix, pga->comp_id, pga->name, cur_prefix, pga->mix_channels);
    if (dai) fprintf(out, "#define %s_DAI_COMP_ID %u /* %s */\n", cur_prefix, dai->comp_id, dai->name);
    fprintf(out, "#define %s_SCHED_COMP_ID %u\n\n", cur_prefix, sched->comp_id);
    fprintf(stderr, "pipeline %u: %d messages\n", idx, msg_count);
}

int main(int argc, char** argv)
{
    if (argc < 4) die("usage: tplg2ipc file.tplg out.h pipeline...");
    load(argv[1]);
    out = fopen(argv[2], "w"); if (!out) die("cannot write %s", argv[2]);
    fprintf(out, "/* Generated by tools/tplg2ipc from %s - do not edit.\n * Each message: u32 length (LE) followed by the IPC3 message bytes; length 0 ends the list. */\n#pragma once\n\n", argv[1]);
    for (int i = 3; i < argc; i++) {
        /* "7eq" -> pipeline 7 with the ChromeOS speaker EQ inserted before the DAI */
        int eq = strstr(argv[i], "eq") != NULL;
        gen_pipeline((uint32_t)atoi(argv[i]), eq);
    }
    fclose(out);
    return 0;
}
