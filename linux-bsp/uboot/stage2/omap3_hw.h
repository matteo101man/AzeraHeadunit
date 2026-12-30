/* SPDX-License-Identifier: GPL-2.0-only
 *
 * omap3_hw.h — Verified TI OMAP3530 Physical MMIO Register Definitions
 * for the 2013 Hyundai Azera HG (HACO Gen2.0) Stage-2 Failsafe Bootloader.
 *
 * All physical bases and register offsets verified against stock xldrinand,
 * ebootinand (early-boot-region.bin), omap3530_mmchs.cpp, and TI SPRUF98.
 */
#ifndef AZERA_OMAP3_HW_H
#define AZERA_OMAP3_HW_H

#include <stdint.h>
#include <stddef.h>

static inline void mmio_write32(uint32_t addr, uint32_t val) {
    *(volatile uint32_t *)addr = val;
}

static inline uint32_t mmio_read32(uint32_t addr) {
    return *(volatile uint32_t *)addr;
}

static inline void mmio_write16(uint32_t addr, uint16_t val) {
    *(volatile uint16_t *)addr = val;
}

static inline void mmio_write8(uint32_t addr, uint8_t val) {
    *(volatile uint8_t *)addr = val;
}

static inline uint8_t mmio_read8(uint32_t addr) {
    return *(volatile uint8_t *)addr;
}

/* ---- OMAP3530 SCM PADCONF (HSMMC1 feedback clk & DAT7 fix) ---- */
#define OMAP3_PADCONF_SDMMC1_CLK      0x48002144U
#define OMAP3_PADCONF_SDMMC1_DAT7     0x48002156U
#define OMAP3_PADCONF_MMC1_ACTIVE     0x0118U /* MUX0 | INPUTENABLE | PULLUP */

/* ---- OMAP3530 UART3 (Debug Console, 115200 8N1) ---- */
#define OMAP3_UART3_BASE              0x49020000U
#define UART_RHR                      0x00U   /* Receive Holding / DLL */
#define UART_THR                      0x00U   /* Transmit Holding / DLL */
#define UART_DLL                      0x00U
#define UART_IER                      0x04U   /* Interrupt Enable / DLH */
#define UART_DLH                      0x04U
#define UART_FCR                      0x08U   /* FIFO Control */
#define UART_LCR                      0x0CU   /* Line Control */
#define UART_MCR                      0x10U   /* Modem Control */
#define UART_LSR                      0x14U   /* Line Status */
#define UART_MDR1                     0x20U   /* Mode Definition 1 */
#define UART_SSR                      0x44U   /* Supplementary Status */
#define UART_SYSC                     0x54U   /* System Configuration */
#define UART_SYSS                     0x58U   /* System Status */

#define UART_LSR_RX_FIFO_E            (1U << 0)
#define UART_LSR_ERR_MASK             0x1EU
#define UART_LSR_TX_FIFO_E            (1U << 5)
#define UART_LSR_TX_SR_E              (1U << 6)
#define UART_SSR_TX_FIFO_FULL         (1U << 0)
#define UART_SYSC_SOFTRESET           (1U << 1)
#define UART_SYSS_RESETDONE           (1U << 0)

/* ---- OMAP3530 HSMMC1 (moviNAND eMMC, 8-bit) ---- */
#define OMAP3_HSMMC1_BASE             0x4809C000U
#define MMCHS_SYSCONFIG               0x010U
#define MMCHS_SYSSTATUS               0x014U
#define MMCHS_CON                     0x02CU
#define MMCHS_BLK                     0x104U
#define MMCHS_ARG                     0x108U
#define MMCHS_CMD                     0x10CU
#define MMCHS_RSP10                   0x110U
#define MMCHS_RSP32                   0x114U
#define MMCHS_RSP54                   0x118U
#define MMCHS_RSP76                   0x11CU
#define MMCHS_DATA                    0x120U
#define MMCHS_PSTATE                  0x124U
#define MMCHS_HCTL                    0x128U
#define MMCHS_SYSCTL                  0x12CU
#define MMCHS_STAT                    0x130U
#define MMCHS_IE                      0x134U
#define MMCHS_ISE                     0x138U
#define MMCHS_CAPA                    0x140U

#define MMCHS_SYSSTATUS_RESETDONE     (1U << 0)

#define MMCHS_CMD_DE                  (1U << 0)
#define MMCHS_CMD_BCE                 (1U << 1)
#define MMCHS_CMD_ACEN                (1U << 2)
#define MMCHS_CMD_DDIR_READ           (1U << 4)
#define MMCHS_CMD_MSBS                (1U << 5)
#define MMCHS_CMD_RSP_NONE            (0U << 16)
#define MMCHS_CMD_RSP_136             (1U << 16)
#define MMCHS_CMD_RSP_48              (2U << 16)
#define MMCHS_CMD_RSP_48_BUSY         (3U << 16)
#define MMCHS_CMD_CCCE                (1U << 19)
#define MMCHS_CMD_CICE                (1U << 20)
#define MMCHS_CMD_DP                  (1U << 21)
#define MMCHS_CMD_INDX(c)             (((uint32_t)(c) & 0x3FU) << 24)

#define MMCHS_PSTATE_CMDI             (1U << 0)
#define MMCHS_PSTATE_DATI             (1U << 1)
#define MMCHS_PSTATE_BWE              (1U << 10)
#define MMCHS_PSTATE_BRE              (1U << 11)

#define MMCHS_SYSCTL_SRC              (1U << 25)
#define MMCHS_SYSCTL_SRD              (1U << 26)

#define MMCHS_STAT_CC                 (1U << 0)
#define MMCHS_STAT_TC                 (1U << 1)
#define MMCHS_STAT_BWR                (1U << 4)
#define MMCHS_STAT_BRR                (1U << 5)
#define MMCHS_STAT_ERRI               (1U << 15)
#define MMCHS_STAT_ERR_MASK           0xFFFF8000U
#define MMCHS_IE_PIO_ALL              0x307F0033U

/* ---- OMAP3530 Watchdog Timer2 (32.768 kHz) ---- */
#define OMAP3_WDT2_BASE               0x48314000U
#define WDT_WCLR                      0x24U
#define WDT_WCRR                      0x28U
#define WDT_WLDR                      0x2CU
#define WDT_WTGR                      0x30U
#define WDT_WWPS                      0x34U
#define WDT_WSPR                      0x48U

/* ---- OMAP3530 GPTIMER1 (32.768 kHz always-on counter) ---- */
#define OMAP3_GPTIMER1_BASE           0x48318000U
#define GPT_TIOCP_CFG                 0x10U
#define GPT_TISTAT                    0x14U
#define GPT_TCLR                      0x24U
#define GPT_TCRR                      0x28U
#define GPT_TLDR                      0x2CU

/* ---- OMAP3530 GPIO2 (GPIO_42 = gpmc_a9 = EBOOT boot indicator) ---- */
#define OMAP3_GPIO2_BASE              0x49050000U
#define GPIO_CLEARDATAOUT             0x90U
#define GPIO_SETDATAOUT               0x94U
#define GPIO_42_BIT                   (1U << 10)

/* ---- Staging RAM for Golden EBOOT bounce ---- */
#define AZERA_GOLDEN_STAGE_PA         0x82000000U

/* ---- Optional Full U-Boot Slot Header ("AZUB") ---- */
#define AZUB_MAGIC                    0x42555A41U /* "AZUB" LE */
#define AZUB_VERSION                  1U

typedef struct {
    uint32_t magic;         /* +0x00: AZUB_MAGIC */
    uint32_t version;       /* +0x04: AZUB_VERSION (1) */
    uint32_t image_offset;  /* +0x08: byte offset from slot start (512) */
    uint32_t image_size;    /* +0x0C: byte size of u-boot.bin */
    uint32_t load_pa;       /* +0x10: SDRAM load & entry address (0x80008000) */
    uint32_t image_crc32;   /* +0x14: IEEE CRC32 of u-boot.bin */
    uint8_t  reserved[480]; /* +0x18..0x1F7 */
    uint32_t header_crc32;  /* +0x1F8: IEEE CRC32 of bytes [0x00..0x1F7] */
    uint32_t magic_tail;    /* +0x1FC: ~AZUB_MAGIC */
} azera_azub_t;

/* ---- WinCE GFCB 512-byte sector (sector 0x0BFF) ---- */
#define AZERA_GFCB_MAGIC              0x42434647U /* "GFCB" */
#define AZERA_ECEC_MAGIC              0x43454345U /* "ECEC" */
#define AZERA_BSP_ARGS_MAGIC          0x53475241U /* "ARGS" */
#define AZERA_WINCE_MAX_SPAN          0x02FFF000U
#define AZERA_WINCE_CHUNK_BYTES       10000000U

typedef struct {
    uint32_t checksum;          /* +0x00: sum(u32[0..127]) == 0 */
    uint32_t signature;         /* +0x04: 0x42434647 ('GFCB') */
    uint32_t version;           /* +0x08: 1 */
    uint32_t boot_ifc_type;     /* +0x0C */
    uint32_t boot_bus_num;      /* +0x10 */
    uint32_t boot_logical_loc;  /* +0x14 */
    uint32_t boot_phys_loc;     /* +0x18 */
    uint32_t boot_pin;          /* +0x1C */
    uint32_t kitl_dev_loc[5];   /* +0x20..+0x33 */
    uint32_t kitl_flags;        /* +0x34 */
    uint32_t ip_address;        /* +0x38 */
    uint32_t ip_mask;           /* +0x3C */
    uint32_t ip_route;          /* +0x40 */
    uint32_t device_id;         /* +0x44 */
    uint32_t os_part_size;      /* +0x48 */
    uint32_t nk_image_start;    /* +0x4C: 0x80001000 */
    uint32_t nk_image_length;   /* +0x50 */
    uint32_t nk_entry_pa;       /* +0x54: 0x8000AADC */
    uint32_t nk_cksum_chunk0;   /* +0x58 */
    uint32_t nk_cksum_chunk1;   /* +0x5C */
    uint32_t nk_cksum_chunk2;   /* +0x60 */
    uint8_t  pad[412];          /* +0x64..+0x1FF */
} azera_gfcb_t;

/* ---- Driver & Utility Prototypes ---- */
void     uart3_init(void);
void     uart3_putc(char c);
void     uart3_puts(const char *s);
void     uart3_put_hex32(uint32_t v);
void     uart3_put_dec(uint32_t v);
void     uart3_flush_tx(void);
int      uart3_try_getc(void); /* returns -1 if RX FIFO empty */

void     wdt2_disarm(void);
void     wdt2_arm_seconds(uint32_t seconds);

int      hsmmc1_init(void);
int      hsmmc1_read_sector(uint32_t lba, void *dst);
int      hsmmc1_read_sectors(uint32_t lba, uint32_t count, void *dst);
int      hsmmc1_write_sector(uint32_t lba, const void *src);

uint32_t crc32_ieee(const void *data, uint32_t len);
void     wince_chunk_sums(const uint8_t *img, uint32_t span, uint32_t out_sums[3]);

/* ---- Assembly Handoff Trampolines (start.S) ---- */
extern void azera_jump_linux(uint32_t zimage_pa, uint32_t dtb_pa) __attribute__((noreturn));
extern void azera_jump_wince(uint32_t entry_pa) __attribute__((noreturn));
extern void azera_jump_raw(uint32_t entry_pa) __attribute__((noreturn));
extern const uint8_t azera_golden_bounce_stub[];
extern const uint8_t azera_golden_bounce_stub_end[];

#endif /* AZERA_OMAP3_HW_H */
