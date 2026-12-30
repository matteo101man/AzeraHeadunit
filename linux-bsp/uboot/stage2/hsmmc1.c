/* SPDX-License-Identifier: GPL-2.0-only
 *
 * hsmmc1.c — OMAP3530 HSMMC1 (0x4809C000) moviNAND PIO Block Reader & Writer
 *
 * Implements:
 *   - CMD17 (READ_SINGLE_BLOCK)
 *   - CMD18 + CMD12 (READ_MULTIPLE_BLOCK + STOP_TRANSMISSION)
 *   - CMD24 (WRITE_SINGLE_BLOCK) — strictly locked to AZBC sectors 0x0B00 & 0x0B08!
 *
 * Stock XLDR leaves HSMMC1 initialized and the high-capacity moviNAND eMMC in
 * TRAN state (sector-addressed). We preserve card state and enable PIO status
 * bits in MMCHS_IE while keeping CPU IRQs masked (MMCHS_ISE = 0).
 */
#include "omap3_hw.h"
#include "../../../native-firmware/docs/azera_flash_layout.h"

#define MMC_POLL_TIMEOUT      500000U
#define MMC_MULTI_CHUNK_BLKS  256U /* 128 KiB per CMD18 burst */

static void hsmmc1_recover(void) {
    uint32_t t;
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_STAT, 0xFFFFFFFFU);
    uint32_t sysctl = mmio_read32(OMAP3_HSMMC1_BASE + MMCHS_SYSCTL);
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_SYSCTL, sysctl | MMCHS_SYSCTL_SRC | MMCHS_SYSCTL_SRD);
    for (t = 0; t < MMC_POLL_TIMEOUT; t++) {
        if ((mmio_read32(OMAP3_HSMMC1_BASE + MMCHS_SYSCTL) & (MMCHS_SYSCTL_SRC | MMCHS_SYSCTL_SRD)) == 0U) {
            break;
        }
    }
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_STAT, 0xFFFFFFFFU);
}

static int hsmmc1_wait_pstate_clear(uint32_t mask) {
    uint32_t t;
    for (t = 0; t < MMC_POLL_TIMEOUT; t++) {
        if ((mmio_read32(OMAP3_HSMMC1_BASE + MMCHS_PSTATE) & mask) == 0U) {
            return 0;
        }
    }
    return -1;
}

static int hsmmc1_wait_stat(uint32_t want_bit) {
    uint32_t t;
    for (t = 0; t < MMC_POLL_TIMEOUT; t++) {
        uint32_t st = mmio_read32(OMAP3_HSMMC1_BASE + MMCHS_STAT);
        if (st & MMCHS_STAT_ERR_MASK) {
            hsmmc1_recover();
            return -1;
        }
        if (st & want_bit) {
            return 0;
        }
    }
    hsmmc1_recover();
    return -2;
}

static int hsmmc1_send_cmd(uint32_t cmd_reg, uint32_t arg, int need_dat_idle) {
    uint32_t pmask = MMCHS_PSTATE_CMDI | (need_dat_idle ? MMCHS_PSTATE_DATI : 0U);
    if (hsmmc1_wait_pstate_clear(pmask) != 0) {
        hsmmc1_recover();
        return -1;
    }

    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_STAT, 0xFFFFFFFFU);
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_ARG, arg);
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_CMD, cmd_reg);

    if (hsmmc1_wait_stat(MMCHS_STAT_CC) != 0) {
        return -1;
    }
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_STAT, MMCHS_STAT_CC);
    return 0;
}

int hsmmc1_init(void) {
    uint32_t t;

    /* Apply EBOOT's critical PADCONF fix for HSMMC1 feedback clock & DAT7 */
    mmio_write16(OMAP3_PADCONF_SDMMC1_CLK, OMAP3_PADCONF_MMC1_ACTIVE);
    mmio_write16(OMAP3_PADCONF_SDMMC1_DAT7, OMAP3_PADCONF_MMC1_ACTIVE);

    /* Confirm HSMMC1 module is out of reset (XLDR already initialized it) */
    for (t = 0; t < MMC_POLL_TIMEOUT; t++) {
        if (mmio_read32(OMAP3_HSMMC1_BASE + MMCHS_SYSSTATUS) & MMCHS_SYSSTATUS_RESETDONE) {
            break;
        }
    }

    /* Enable PIO status flags in MMCHS_STAT while keeping CPU IRQs masked */
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_ISE, 0x00000000U);
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_IE, MMCHS_IE_PIO_ALL);
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_STAT, 0xFFFFFFFFU);
    return 0;
}

static void store_le32(uint8_t *p, uint32_t w) {
    p[0] = (uint8_t)(w & 0xFFU);
    p[1] = (uint8_t)((w >> 8) & 0xFFU);
    p[2] = (uint8_t)((w >> 16) & 0xFFU);
    p[3] = (uint8_t)((w >> 24) & 0xFFU);
}

static uint32_t load_le32(const uint8_t *p) {
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

int hsmmc1_read_sector(uint32_t lba, void *dst) {
    uint8_t *out = (uint8_t *)dst;
    uint32_t i;

    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_BLK, (1U << 16) | AZERA_SECTOR_SIZE);

    uint32_t cmd17 = MMCHS_CMD_INDX(17U)
                   | MMCHS_CMD_DP
                   | MMCHS_CMD_CICE
                   | MMCHS_CMD_CCCE
                   | MMCHS_CMD_RSP_48
                   | MMCHS_CMD_DDIR_READ;

    if (hsmmc1_send_cmd(cmd17, lba, 1) != 0) {
        return -1;
    }

    if (hsmmc1_wait_stat(MMCHS_STAT_BRR) != 0) {
        return -2;
    }
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_STAT, MMCHS_STAT_BRR);

    if (((uintptr_t)out & 3U) == 0U) {
        uint32_t *wout = (uint32_t *)dst;
        for (i = 0; i < (AZERA_SECTOR_SIZE / 4U); i++) {
            wout[i] = mmio_read32(OMAP3_HSMMC1_BASE + MMCHS_DATA);
        }
    } else {
        for (i = 0; i < (AZERA_SECTOR_SIZE / 4U); i++) {
            uint32_t w = mmio_read32(OMAP3_HSMMC1_BASE + MMCHS_DATA);
            store_le32(out + i * 4U, w);
        }
    }

    if (hsmmc1_wait_stat(MMCHS_STAT_TC) != 0) {
        return -3;
    }
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_STAT, MMCHS_STAT_TC);
    return 0;
}

int hsmmc1_read_sectors(uint32_t lba, uint32_t count, void *dst) {
    uint8_t *out = (uint8_t *)dst;
    uint32_t remaining = count;
    uint32_t cur_lba = lba;

    if (count == 0U) {
        return 0;
    }
    if (count == 1U) {
        return hsmmc1_read_sector(lba, dst);
    }

    while (remaining > 0U) {
        uint32_t n = (remaining > MMC_MULTI_CHUNK_BLKS) ? MMC_MULTI_CHUNK_BLKS : remaining;
        uint32_t b, i;

        /* Keep WDT2 disarmed during large image loads */
        wdt2_disarm();

        if (n == 1U) {
            if (hsmmc1_read_sector(cur_lba, out) != 0) {
                return -1;
            }
            out += AZERA_SECTOR_SIZE;
            cur_lba += 1U;
            remaining -= 1U;
            continue;
        }

        mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_BLK, (n << 16) | AZERA_SECTOR_SIZE);

        uint32_t cmd18 = MMCHS_CMD_INDX(18U)
                       | MMCHS_CMD_DP
                       | MMCHS_CMD_CICE
                       | MMCHS_CMD_CCCE
                       | MMCHS_CMD_RSP_48
                       | MMCHS_CMD_MSBS
                       | MMCHS_CMD_DDIR_READ
                       | MMCHS_CMD_BCE;

        if (hsmmc1_send_cmd(cmd18, cur_lba, 1) != 0) {
            return -1;
        }

        for (b = 0; b < n; b++) {
            if (hsmmc1_wait_stat(MMCHS_STAT_BRR) != 0) {
                return -2;
            }
            mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_STAT, MMCHS_STAT_BRR);

            if (((uintptr_t)out & 3U) == 0U) {
                uint32_t *wout = (uint32_t *)out;
                for (i = 0; i < (AZERA_SECTOR_SIZE / 4U); i++) {
                    wout[i] = mmio_read32(OMAP3_HSMMC1_BASE + MMCHS_DATA);
                }
            } else {
                for (i = 0; i < (AZERA_SECTOR_SIZE / 4U); i++) {
                    store_le32(out + i * 4U, mmio_read32(OMAP3_HSMMC1_BASE + MMCHS_DATA));
                }
            }
            out += AZERA_SECTOR_SIZE;
        }

        if (hsmmc1_wait_stat(MMCHS_STAT_TC) != 0) {
            return -3;
        }
        mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_STAT, MMCHS_STAT_TC);

        /* Explicit CMD12 STOP_TRANSMISSION to return moviNAND to TRAN state */
        uint32_t cmd12 = MMCHS_CMD_INDX(12U)
                       | MMCHS_CMD_CICE
                       | MMCHS_CMD_CCCE
                       | MMCHS_CMD_RSP_48_BUSY;
        if (hsmmc1_send_cmd(cmd12, 0U, 0) != 0) {
            return -4;
        }
        if (hsmmc1_wait_stat(MMCHS_STAT_TC) != 0) {
            return -5;
        }
        mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_STAT, MMCHS_STAT_TC);

        cur_lba += n;
        remaining -= n;
    }

    return 0;
}

int hsmmc1_write_sector(uint32_t lba, const void *src) {
    const uint8_t *in = (const uint8_t *)src;
    uint32_t i;

    /* HARD ZERO-BRICK WRITE GUARD:
     * Stage-2 may ONLY ever write the two redundant AZBC state sectors.
     * XLDR (0x0000..0x00FF), EBOOT (0x0100..0x02FF), LOGO, Golden EBOOT (0x0900..0x0AFF),
     * GFCB (0x0BFF), WinCE OS, and Linux slots are strictly read-only at boot time. */
    if (lba != AZERA_SEC_AZBC_PRIMARY && lba != AZERA_SEC_AZBC_MIRROR) {
        return -10;
    }

    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_BLK, (1U << 16) | AZERA_SECTOR_SIZE);

    uint32_t cmd24 = MMCHS_CMD_INDX(24U)
                   | MMCHS_CMD_DP
                   | MMCHS_CMD_CICE
                   | MMCHS_CMD_CCCE
                   | MMCHS_CMD_RSP_48;

    if (hsmmc1_send_cmd(cmd24, lba, 1) != 0) {
        return -1;
    }

    if (hsmmc1_wait_stat(MMCHS_STAT_BWR) != 0) {
        return -2;
    }
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_STAT, MMCHS_STAT_BWR);

    if (((uintptr_t)in & 3U) == 0U) {
        const uint32_t *win = (const uint32_t *)src;
        for (i = 0; i < (AZERA_SECTOR_SIZE / 4U); i++) {
            mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_DATA, win[i]);
        }
    } else {
        for (i = 0; i < (AZERA_SECTOR_SIZE / 4U); i++) {
            mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_DATA, load_le32(in + i * 4U));
        }
    }

    if (hsmmc1_wait_stat(MMCHS_STAT_TC) != 0) {
        return -3;
    }
    mmio_write32(OMAP3_HSMMC1_BASE + MMCHS_STAT, MMCHS_STAT_TC);
    return 0;
}
