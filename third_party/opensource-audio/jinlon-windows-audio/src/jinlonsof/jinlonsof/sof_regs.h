/*
 * Register and protocol constants for the Intel cAVS 1.8 (Cannon Lake /
 * Comet Lake) audio DSP, as used by Sound Open Firmware.
 *
 * Values taken from Linux sound/soc/sof/intel/{hda.h,shim.h,cnl.c} and
 * include/sound/sof/*.h, which are dual licensed (GPL-2.0-only OR
 * BSD-3-Clause), Copyright(c) Intel Corporation. Used here under BSD-3-Clause.
 */
#pragma once

#define JSOF_BIT(n) (1UL << (n))

/* ---- HDA controller (BAR0) / processing pipe capability (ppcap) ---- */
#define SOF_HDA_REG_PP_PPCTL        0x04
#define SOF_HDA_PPCTL_PIE           JSOF_BIT(31)
#define SOF_HDA_PPCTL_GPROCEN       JSOF_BIT(30)

/* per-stream DMA position (DPIB) registers in BAR0 (Linux AZX_REG_VS_SDXDPIB_*) */
#define HDA_VS_SDXDPIB_XBASE        0x1084
#define HDA_VS_SDXDPIB_XINTERVAL    0x20

/* ---- DSP (BAR4) ---- */
#define HDA_DSP_GEN_BASE            0x0
#define HDA_DSP_REG_ADSPCS          (HDA_DSP_GEN_BASE + 0x04)
#define HDA_DSP_REG_ADSPIC          (HDA_DSP_GEN_BASE + 0x08)
#define HDA_DSP_REG_ADSPIS          (HDA_DSP_GEN_BASE + 0x0C)
#define HDA_DSP_ADSPIC_IPC          JSOF_BIT(0)
#define HDA_DSP_ADSPIS_IPC          JSOF_BIT(0)

#define HDA_DSP_ADSPCS_CRST_MASK(cm)    ((cm) << 0)
#define HDA_DSP_ADSPCS_CSTALL_MASK(cm)  ((cm) << 8)
#define HDA_DSP_ADSPCS_SPA_MASK(cm)     ((cm) << 16)
#define HDA_DSP_ADSPCS_CPA_MASK(cm)     ((cm) << 24)

#define CNL_DSP_IPC_BASE            0xc0
#define CNL_DSP_REG_HIPCTDR         (CNL_DSP_IPC_BASE + 0x00)
#define CNL_DSP_REG_HIPCTDA         (CNL_DSP_IPC_BASE + 0x04)
#define CNL_DSP_REG_HIPCTDD         (CNL_DSP_IPC_BASE + 0x08)
#define CNL_DSP_REG_HIPCIDR         (CNL_DSP_IPC_BASE + 0x10)
#define CNL_DSP_REG_HIPCIDA         (CNL_DSP_IPC_BASE + 0x14)
#define CNL_DSP_REG_HIPCIDD         (CNL_DSP_IPC_BASE + 0x18)
#define CNL_DSP_REG_HIPCCTL         (CNL_DSP_IPC_BASE + 0x28)

#define CNL_DSP_REG_HIPCIDR_BUSY    JSOF_BIT(31)
#define CNL_DSP_REG_HIPCIDA_DONE    JSOF_BIT(31)
#define CNL_DSP_REG_HIPCTDR_BUSY    JSOF_BIT(31)
#define CNL_DSP_REG_HIPCTDA_DONE    JSOF_BIT(31)
#define CNL_DSP_REG_HIPCTDR_MSG_MASK 0x7FFFFFFF
#define CNL_DSP_REG_HIPCTDD_MSG_MASK 0x7FFFFFFF
#define HDA_DSP_REG_HIPCCTL_DONE    JSOF_BIT(1)
#define HDA_DSP_REG_HIPCCTL_BUSY    JSOF_BIT(0)

#define SRAM_WINDOW_OFFSET(x)       (0x80000 + (x) * 0x20000)
#define HDA_DSP_MBOX_OFFSET         SRAM_WINDOW_OFFSET(0)
#define HDA_DSP_SRAM_REG_ROM_STATUS (HDA_DSP_MBOX_OFFSET + 0x0)
#define HDA_DSP_SRAM_REG_ROM_ERROR  (HDA_DSP_MBOX_OFFSET + 0x4)
#define HDA_DSP_MBOX_UPLINK_OFFSET  0x81000

#define CNL_SSP_BASE_OFFSET         0x10000
#define SSP_DEV_MEM_SIZE            0x1000
#define CNL_SSP_COUNT               3
#define SSP_SSC1_OFFSET             0x4
#define SSP_SET_SCLK_CONSUMER       JSOF_BIT(25)
#define SSP_SET_SFRM_CONSUMER       JSOF_BIT(24)
#define SSP_SET_CBP_CFP             (SSP_SET_SCLK_CONSUMER | SSP_SET_SFRM_CONSUMER)

/* ROM / firmware status register (FSR) */
#define FSR_STATE_MASK              0x00FFFFFF
#define FSR_TO_STATE_CODE(x)        ((x) & FSR_STATE_MASK)
#define FSR_STATE_INIT_DONE         0x1
#define FSR_STATE_FW_ENTERED        0x5

#define HDA_DSP_ROM_IPC_CONTROL     0x01000000
#define HDA_DSP_ROM_IPC_PURGE_FW    0x00004000

/* timeouts (Linux hda.h) */
#define HDA_DSP_REG_POLL_INTERVAL_US 500
#define HDA_DSP_RESET_TIMEOUT_US    50000
#define HDA_DSP_PD_TIMEOUT_US       (50 * 1000)
#define HDA_DSP_INIT_TIMEOUT_US     500000
#define HDA_DSP_ROM_INIT_TIMEOUT_US (300 * 1000)   /* cnl_chip_info.rom_init_timeout */
#define HDA_DSP_BASEFW_TIMEOUT_US   3000000
#define HDA_FW_BOOT_ATTEMPTS        3
#define JSOF_FW_READY_TIMEOUT_US    2000000

/* cnl_chip_info (used for Comet Lake via cml_desc) */
#define CNL_HOST_MANAGED_CORES_MASK 0xF
#define CNL_INIT_CORE_MASK          0x1

/* ---- SOF IPC3 ---- */
#define SOF_GLB_TYPE_SHIFT          28
#define SOF_GLB_TYPE_MASK           (0xFUL << SOF_GLB_TYPE_SHIFT)
#define SOF_IPC_FW_READY            (0x7UL << SOF_GLB_TYPE_SHIFT)

#define SOF_EXT_MAN_MAGIC_NUMBER    0x6e614d58  /* "XMan" */

#include <pshpack1.h>
struct sof_ext_man_header {
    UINT32 magic;
    UINT32 full_size;
    UINT32 header_size;
    UINT32 header_version;
};

struct sof_ipc_hdr {
    UINT32 size;
};

struct sof_ipc_cmd_hdr {
    UINT32 size;
    UINT32 cmd;
};

struct sof_ipc_fw_version {
    struct sof_ipc_hdr hdr;
    UINT16 major;
    UINT16 minor;
    UINT16 micro;
    UINT16 build;
    UINT8 date[12];
    UINT8 time[10];
    UINT8 tag[6];
    UINT32 abi_version;
    UINT32 src_hash;
    UINT32 reserved[3];
};

struct sof_ipc_fw_ready {
    struct sof_ipc_cmd_hdr hdr;
    UINT32 dspbox_offset;
    UINT32 hostbox_offset;
    UINT32 dspbox_size;
    UINT32 hostbox_size;
    struct sof_ipc_fw_version version;
    UINT64 flags;
    UINT32 reserved[4];
};
#include <poppack.h>

/* HDA buffer descriptor list entry */
typedef struct _JSOF_BDLE {
    UINT32 addr_l;
    UINT32 addr_h;
    UINT32 size;
    UINT32 ioc;
} JSOF_BDLE;
