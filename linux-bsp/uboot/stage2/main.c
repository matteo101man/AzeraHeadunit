/* SPDX-License-Identifier: GPL-2.0-only
 *
 * main.c — Zero-Brick Failsafe ARMv7 Stage-2 Bootloader for 2013 Hyundai Azera HG
 * (TI OMAP3530, loaded by untouched stock xldrinand @ PA 0x87E00000, <= 0x3FE00 B).
 *
 * Anti-Brick Failsafe Hierarchy:
 *   1. Immutable Stock XLDR (sec 0x0000..0x00FF) — never modified.
 *   2. A/B Redundant AZBC Boot Control (sec 0x0B00 & 0x0B08) + 3-Strike Auto-Rollback.
 *   3. Automatic Dual-Slot Linux (A -> B) -> Direct WinCE (GFCB) -> Golden Stock EBOOT
 *      (sec 0x0900 PIC bounce 0x87F00000 -> 0x87E00000) cascade.
 *   4. 1.5s Interactive UART3 Rescue Console (115200 8N1) + 30s WDT2 Linux watchdog.
 */
#include "omap3_hw.h"
#include "../../../native-firmware/docs/azera_flash_layout.h"

_Static_assert(sizeof(azera_azbc_t) == 512U, "azera_azbc_t must be 512 bytes");
_Static_assert(sizeof(azera_azln_t) == 512U, "azera_azln_t must be 512 bytes");
_Static_assert(sizeof(azera_gfcb_t) == 512U, "azera_gfcb_t must be 512 bytes");
_Static_assert(sizeof(azera_azub_t) == 512U, "azera_azub_t must be 512 bytes");

#define LINUX_ZIMAGE_MAGIC        0x016F2818U
#define LINUX_DTB_MAGIC_BE        0xD00DFEEDU
#define LINUX_ZIMAGE_MAX_BYTES    (AZERA_LINUX_DTB_PA - AZERA_LINUX_ZIMAGE_PA) /* ~15.96 MiB */
#define LINUX_DTB_MAX_BYTES       0x00100000U /* 1 MiB */

#define AZERA_REASON_WINCE        0x57494E43U /* "WINC" */
#define AZERA_REASON_LINUX_A      0x4C4E5841U /* "LNXA" */
#define AZERA_REASON_LINUX_B      0x4C4E5842U /* "LNXB" */
#define AZERA_REASON_GOLDEN       0x474F4C44U /* "GOLD" */
#define AZERA_REASON_UBOOT        0x55424F54U /* "UBOT" */
#define AZERA_REASON_BOOTLIMIT    0xB007FA11U

#define RESCUE_PROMPT_TICKS_1P5S  49152U      /* 1.5 s @ 32.768 kHz GPTIMER1 */
#define RESCUE_FALLBACK_POLLS     4096U       /* Bounded fallback if timer frozen */

extern void *memset(void *dst, int c, size_t n);
extern void *memcpy(void *dst, const void *src, size_t n);

static inline uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

static inline uint32_t rd_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24)
         | ((uint32_t)p[1] << 16)
         | ((uint32_t)p[2] << 8)
         | (uint32_t)p[3];
}

static inline void wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static inline void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
}

/* ---- A/B Redundant AZBC Management ---- */

static int azbc_validate(const azera_azbc_t *b) {
    if (b->magic != AZBC_MAGIC) {
        return 0;
    }
    if (b->magic_tail != (~AZBC_MAGIC)) {
        return 0;
    }
    if (b->version != AZBC_VERSION) {
        return 0;
    }
    if (crc32_ieee(b, 0x1F8U) != b->crc32_fields) {
        return 0;
    }
    return 1;
}

static void azbc_make_default(azera_azbc_t *b) {
    memset(b, 0, sizeof(*b));
    b->magic = AZBC_MAGIC;
    b->version = AZBC_VERSION;
    b->seq = 1U;
    b->boot_target = AZERA_TARGET_WINCE;
    b->fallback_target = AZERA_TARGET_WINCE;
    b->bootcount = 0U;
    b->bootlimit = AZBC_DEFAULT_BOOTLIMIT;
    b->flags = AZBC_FLAG_FALLBACK_WINCE;
    b->magic_tail = ~AZBC_MAGIC;
    b->crc32_fields = crc32_ieee(b, 0x1F8U);
}

static int azbc_load(azera_azbc_t *out, int *had_valid) {
    azera_azbc_t pri, mir;
    int pri_ok = 0, mir_ok = 0;

    if (hsmmc1_read_sector(AZERA_SEC_AZBC_PRIMARY, &pri) == 0) {
        pri_ok = azbc_validate(&pri);
    }
    if (hsmmc1_read_sector(AZERA_SEC_AZBC_MIRROR, &mir) == 0) {
        mir_ok = azbc_validate(&mir);
    }

    if (pri_ok && mir_ok) {
        if ((int32_t)(pri.seq - mir.seq) >= 0) {
            memcpy(out, &pri, sizeof(*out));
            uart3_puts("[AZERA-UBOOT] AZBC primary valid (seq=");
        } else {
            memcpy(out, &mir, sizeof(*out));
            uart3_puts("[AZERA-UBOOT] AZBC mirror newer (seq=");
        }
        uart3_put_dec(out->seq);
        uart3_puts(")\n");
        *had_valid = 1;
        return 0;
    }
    if (pri_ok) {
        memcpy(out, &pri, sizeof(*out));
        uart3_puts("[AZERA-UBOOT] Mirror AZBC corrupt -> using primary (seq=");
        uart3_put_dec(out->seq);
        uart3_puts(")\n");
        *had_valid = 1;
        return 0;
    }
    if (mir_ok) {
        memcpy(out, &mir, sizeof(*out));
        uart3_puts("[AZERA-UBOOT] Primary AZBC corrupt -> recovered from mirror (seq=");
        uart3_put_dec(out->seq);
        uart3_puts(")\n");
        *had_valid = 1;
        return 0;
    }

    uart3_puts("[AZERA-UBOOT] Both AZBC sectors invalid -> defaulting to WinCE (GFCB)\n");
    azbc_make_default(out);
    *had_valid = 0;
    return -1;
}

static int azbc_persist(azera_azbc_t *b) {
    b->magic = AZBC_MAGIC;
    b->version = AZBC_VERSION;
    b->seq += 1U;
    b->magic_tail = ~AZBC_MAGIC;
    b->crc32_fields = crc32_ieee(b, 0x1F8U);

    int r1 = hsmmc1_write_sector(AZERA_SEC_AZBC_PRIMARY, b);
    int r2 = hsmmc1_write_sector(AZERA_SEC_AZBC_MIRROR, b);
    if (r1 != 0 || r2 != 0) {
        uart3_puts("[AZERA-UBOOT] WARN: AZBC persist error\n");
        return -1;
    }
    return 0;
}

/* ---- Loader 1: Direct Native Linux (AZLN Slot A / Slot B) ---- */

static int boot_linux_slot(uint32_t slot_sec, uint32_t slot_max_bytes,
                           const char *slot_name, azera_azbc_t *azbc,
                           uint32_t reason_code, int persist_bootcount) {
    azera_azln_t hdr;

    uart3_puts("[AZERA-UBOOT] Checking Linux ");
    uart3_puts(slot_name);
    uart3_puts(" @ sec ");
    uart3_put_hex32(slot_sec);
    uart3_puts("\n");

    if (hsmmc1_read_sector(slot_sec, &hdr) != 0) {
        uart3_puts("[AZERA-UBOOT] ERR: Failed reading AZLN header\n");
        return -1;
    }
    if (hdr.magic != AZLN_MAGIC || hdr.magic_tail != (~AZLN_MAGIC) || hdr.version != AZLN_VERSION) {
        uart3_puts("[AZERA-UBOOT] ERR: Bad AZLN magic/version\n");
        return -2;
    }
    if (crc32_ieee(&hdr, 0x1F8U) != hdr.header_crc32) {
        uart3_puts("[AZERA-UBOOT] ERR: AZLN header CRC32 mismatch\n");
        return -3;
    }
    if (hdr.zimage_offset < AZERA_SECTOR_SIZE || (hdr.zimage_offset & (AZERA_SECTOR_SIZE - 1U)) != 0U ||
        hdr.zimage_size < 0x30U || hdr.zimage_size > LINUX_ZIMAGE_MAX_BYTES ||
        hdr.zimage_offset > slot_max_bytes || hdr.zimage_size > (slot_max_bytes - hdr.zimage_offset)) {
        uart3_puts("[AZERA-UBOOT] ERR: Invalid zImage bounds\n");
        return -4;
    }
    if (hdr.dtb_offset < AZERA_SECTOR_SIZE || (hdr.dtb_offset & (AZERA_SECTOR_SIZE - 1U)) != 0U ||
        hdr.dtb_size < 40U || hdr.dtb_size > LINUX_DTB_MAX_BYTES ||
        hdr.dtb_offset > slot_max_bytes || hdr.dtb_size > (slot_max_bytes - hdr.dtb_offset)) {
        uart3_puts("[AZERA-UBOOT] ERR: Invalid DTB bounds\n");
        return -5;
    }

    uint32_t z_sec = slot_sec + (hdr.zimage_offset >> 9);
    uint32_t z_cnt = (hdr.zimage_size + AZERA_SECTOR_SIZE - 1U) >> 9;
    if (hsmmc1_read_sectors(z_sec, z_cnt, (void *)AZERA_LINUX_ZIMAGE_PA) != 0) {
        uart3_puts("[AZERA-UBOOT] ERR: Failed reading zImage\n");
        return -6;
    }

    uint32_t z_magic = rd_le32((const uint8_t *)(AZERA_LINUX_ZIMAGE_PA + 0x24U));
    if (z_magic != LINUX_ZIMAGE_MAGIC) {
        uart3_puts("[AZERA-UBOOT] ERR: Bad ARM zImage magic ");
        uart3_put_hex32(z_magic);
        uart3_puts("\n");
        return -7;
    }
    if (crc32_ieee((const void *)AZERA_LINUX_ZIMAGE_PA, hdr.zimage_size) != hdr.zimage_crc32) {
        uart3_puts("[AZERA-UBOOT] ERR: zImage CRC32 mismatch\n");
        return -8;
    }

    uint32_t d_sec = slot_sec + (hdr.dtb_offset >> 9);
    uint32_t d_cnt = (hdr.dtb_size + AZERA_SECTOR_SIZE - 1U) >> 9;
    if (hsmmc1_read_sectors(d_sec, d_cnt, (void *)AZERA_LINUX_DTB_PA) != 0) {
        uart3_puts("[AZERA-UBOOT] ERR: Failed reading DTB\n");
        return -9;
    }

    uint32_t dtb_magic = rd_be32((const uint8_t *)AZERA_LINUX_DTB_PA);
    if (dtb_magic != LINUX_DTB_MAGIC_BE) {
        uart3_puts("[AZERA-UBOOT] ERR: Bad DTB magic ");
        uart3_put_hex32(dtb_magic);
        uart3_puts("\n");
        return -10;
    }
    if (crc32_ieee((const void *)AZERA_LINUX_DTB_PA, hdr.dtb_size) != hdr.dtb_crc32) {
        uart3_puts("[AZERA-UBOOT] ERR: DTB CRC32 mismatch\n");
        return -11;
    }

    /* Persist incremented bootcount BEFORE jumping to Linux! */
    if (persist_bootcount) {
        azbc->bootcount += 1U;
        azbc->last_boot_reason = reason_code;
        azbc_persist(azbc);
        uart3_puts("[AZERA-UBOOT] Persisted AZBC bootcount=");
        uart3_put_dec(azbc->bootcount);
        uart3_puts("/");
        uart3_put_dec(azbc->bootlimit ? azbc->bootlimit : AZBC_DEFAULT_BOOTLIMIT);
        uart3_puts("\n");
    }

    /* Arm 30-second hardware watchdog so a hung kernel auto-reboots into failsafe */
    wdt2_arm_seconds(30U);

    uart3_puts("[AZERA-UBOOT] Booting Linux ");
    uart3_puts(slot_name);
    uart3_puts(" zImage=");
    uart3_put_hex32(AZERA_LINUX_ZIMAGE_PA);
    uart3_puts(" DTB=");
    uart3_put_hex32(AZERA_LINUX_DTB_PA);
    uart3_puts("\n");
    uart3_flush_tx();

    azera_jump_linux(AZERA_LINUX_ZIMAGE_PA, AZERA_LINUX_DTB_PA);
}

/* ---- Loader 2: Direct Native WinCE 6.0 (GFCB @ sec 0x0BFF) ---- */

static void populate_wince_bsp_args(const azera_gfcb_t *gfcb) {
    uint8_t *args = (uint8_t *)AZERA_BSP_ARGS_PA;
    memset(args, 0, 0x1000U);

    wr_le32(args + 0x00U, AZERA_BSP_ARGS_MAGIC); /* 'ARGS' (0x53475241) */
    wr_le16(args + 0x04U, 1U);                   /* oalVersion = 1 */
    wr_le16(args + 0x06U, 1U);                   /* bspVersion = 1 */
    wr_le32(args + 0x1CU, 0U);                   /* coldBoot = 0 */
    wr_le32(args + 0x20U, 1U);                   /* updateMode / bootFlags = 1 */
    wr_le32(args + 0x24U, gfcb->device_id);
    wr_le32(args + 0x2CU, gfcb->kitl_flags);
    memcpy(args + 0x30U, gfcb->kitl_dev_loc, sizeof(gfcb->kitl_dev_loc));
    wr_le32(args + 0x4CU, gfcb->ip_address ? gfcb->ip_address : 0x0300A8C0U);
    wr_le32(args + 0x50U, gfcb->ip_mask ? gfcb->ip_mask : 0x00FFFFFFU);
    wr_le32(args + 0x54U, gfcb->ip_route);
}

static int boot_wince_gfcb(void) {
    azera_gfcb_t gfcb;
    uint32_t i, sum = 0U;

    uart3_puts("[AZERA-UBOOT] Loading WinCE GFCB @ sec 0x0BFF\n");
    if (hsmmc1_read_sector(AZERA_SEC_GFCB, &gfcb) != 0) {
        uart3_puts("[AZERA-UBOOT] ERR: Failed reading GFCB sector\n");
        return -1;
    }

    if (gfcb.signature != AZERA_GFCB_MAGIC || gfcb.version != 1U) {
        uart3_puts("[AZERA-UBOOT] ERR: Invalid GFCB magic/version\n");
        return -2;
    }

    const uint8_t *raw = (const uint8_t *)&gfcb;
    for (i = 0; i < 128U; i++) {
        sum += rd_le32(raw + i * 4U);
    }
    if (sum != 0U) {
        uart3_puts("[AZERA-UBOOT] ERR: GFCB header checksum failed\n");
        return -3;
    }

    if (gfcb.nk_image_start != AZERA_WINCE_LOAD_PA) {
        uart3_puts("[AZERA-UBOOT] ERR: Unexpected WinCE load PA ");
        uart3_put_hex32(gfcb.nk_image_start);
        uart3_puts("\n");
        return -4;
    }
    if (gfcb.nk_image_length < 0x100U || gfcb.nk_image_length > AZERA_WINCE_MAX_SPAN) {
        uart3_puts("[AZERA-UBOOT] ERR: Invalid WinCE image span\n");
        return -5;
    }
    uint32_t entry_pa = gfcb.nk_entry_pa ? gfcb.nk_entry_pa : gfcb.nk_image_start;
    if (entry_pa < gfcb.nk_image_start || (entry_pa - gfcb.nk_image_start) >= gfcb.nk_image_length) {
        uart3_puts("[AZERA-UBOOT] ERR: WinCE entry PA out of bounds\n");
        return -6;
    }

    uint32_t nsec = (gfcb.nk_image_length + AZERA_SECTOR_SIZE - 1U) >> 9;
    uart3_puts("[AZERA-UBOOT] Reading WinCE OS (");
    uart3_put_dec(gfcb.nk_image_length);
    uart3_puts(" B) -> ");
    uart3_put_hex32(gfcb.nk_image_start);
    uart3_puts("\n");

    if (hsmmc1_read_sectors(AZERA_SEC_WINCE_OS, nsec, (void *)gfcb.nk_image_start) != 0) {
        uart3_puts("[AZERA-UBOOT] ERR: Failed reading WinCE OS sectors\n");
        return -7;
    }

    uint32_t ecec = rd_le32((const uint8_t *)(gfcb.nk_image_start + 0x40U));
    if (ecec != AZERA_ECEC_MAGIC) {
        uart3_puts("[AZERA-UBOOT] ERR: Missing ECEC signature\n");
        return -8;
    }

    uint32_t sums[3];
    wince_chunk_sums((const uint8_t *)gfcb.nk_image_start, gfcb.nk_image_length, sums);
    if (sums[0] != gfcb.nk_cksum_chunk0 ||
        sums[1] != gfcb.nk_cksum_chunk1 ||
        sums[2] != gfcb.nk_cksum_chunk2) {
        uart3_puts("[AZERA-UBOOT] ERR: WinCE 3-chunk checksum mismatch\n");
        return -9;
    }

    populate_wince_bsp_args(&gfcb);

    /* Match stock EBOOT: drive GPIO_42 (gpmc_a9) HIGH for normal flash boot */
    mmio_write32(OMAP3_GPIO2_BASE + GPIO_SETDATAOUT, GPIO_42_BIT);

    wdt2_disarm();

    uart3_puts("[AZERA-UBOOT] Launching WinCE @ ");
    uart3_put_hex32(entry_pa);
    uart3_puts("\n");
    uart3_flush_tx();

    azera_jump_wince(entry_pa);
}

/* ---- Loader 3: Golden Stock EBOOT Failsafe Bounce (sec 0x0900) ---- */

static int boot_golden_eboot(void) {
    uint32_t nsec = AZERA_EBOOT_SLOT_BYTES >> 9; /* 512 sectors = 256 KiB */

    uart3_puts("[AZERA-UBOOT] Loading Golden Stock EBOOT @ sec 0x0900 -> ");
    uart3_put_hex32(AZERA_GOLDEN_STAGE_PA);
    uart3_puts("\n");

    if (hsmmc1_read_sectors(AZERA_SEC_GOLDEN_EBOOT, nsec, (void *)AZERA_GOLDEN_STAGE_PA) != 0) {
        uart3_puts("[AZERA-UBOOT] ERR: Failed reading Golden Stock EBOOT\n");
        return -1;
    }

    uint32_t vec0 = rd_le32((const uint8_t *)AZERA_GOLDEN_STAGE_PA);
    if ((vec0 & 0xFF000000U) != 0xEA000000U) {
        uart3_puts("[AZERA-UBOOT] ERR: Invalid Golden EBOOT ARM vector ");
        uart3_put_hex32(vec0);
        uart3_puts("\n");
        return -2;
    }

    uint32_t stub_len = (uint32_t)(azera_golden_bounce_stub_end - azera_golden_bounce_stub);
    memcpy((void *)AZERA_RELOC_SCRATCH_PA, azera_golden_bounce_stub, stub_len);

    wdt2_disarm();

    uart3_puts("[AZERA-UBOOT] Bouncing via 0x87F00000 -> Golden Stock EBOOT @ 0x87E00000\n");
    uart3_flush_tx();

    typedef void (*bounce_fn_t)(uint32_t dst, uint32_t src, uint32_t len) __attribute__((noreturn));
    bounce_fn_t bounce = (bounce_fn_t)AZERA_RELOC_SCRATCH_PA;
    bounce(AZERA_EBOOT_LOAD_PA, AZERA_GOLDEN_STAGE_PA, AZERA_EBOOT_SLOT_BYTES);
}

/* ---- Loader 4: Optional Full Mainline U-Boot Chainloader (sec 0x1E000) ---- */

static int boot_full_uboot(void) {
    azera_azub_t hdr;

    uart3_puts("[AZERA-UBOOT] Checking Full Mainline U-Boot @ sec 0x1E000\n");
    if (hsmmc1_read_sector(AZERA_SEC_FULL_UBOOT, &hdr) != 0) {
        uart3_puts("[AZERA-UBOOT] ERR: Failed reading AZUB header\n");
        return -1;
    }
    if (hdr.magic != AZUB_MAGIC || hdr.magic_tail != (~AZUB_MAGIC) || hdr.version != AZUB_VERSION) {
        uart3_puts("[AZERA-UBOOT] ERR: No valid AZUB header in Full U-Boot slot\n");
        return -2;
    }
    if (crc32_ieee(&hdr, 0x1F8U) != hdr.header_crc32) {
        uart3_puts("[AZERA-UBOOT] ERR: AZUB header CRC32 mismatch\n");
        return -3;
    }
    if (hdr.image_offset < AZERA_SECTOR_SIZE || (hdr.image_offset & (AZERA_SECTOR_SIZE - 1U)) != 0U ||
        hdr.image_size == 0U || hdr.image_offset > AZERA_FULL_UBOOT_MAX_BYTES ||
        hdr.image_size > (AZERA_FULL_UBOOT_MAX_BYTES - hdr.image_offset)) {
        uart3_puts("[AZERA-UBOOT] ERR: Invalid Full U-Boot image bounds\n");
        return -4;
    }
    if (hdr.load_pa < AZERA_LINUX_ZIMAGE_PA ||
        hdr.load_pa >= AZERA_EBOOT_LOAD_PA ||
        hdr.image_size > (AZERA_EBOOT_LOAD_PA - hdr.load_pa)) {
        uart3_puts("[AZERA-UBOOT] ERR: Invalid Full U-Boot load PA\n");
        return -5;
    }

    uint32_t sec = AZERA_SEC_FULL_UBOOT + (hdr.image_offset >> 9);
    uint32_t cnt = (hdr.image_size + AZERA_SECTOR_SIZE - 1U) >> 9;
    if (hsmmc1_read_sectors(sec, cnt, (void *)hdr.load_pa) != 0) {
        uart3_puts("[AZERA-UBOOT] ERR: Failed reading Full U-Boot payload\n");
        return -6;
    }
    if (crc32_ieee((const void *)hdr.load_pa, hdr.image_size) != hdr.image_crc32) {
        uart3_puts("[AZERA-UBOOT] ERR: Full U-Boot payload CRC32 mismatch\n");
        return -7;
    }

    wdt2_disarm();
    uart3_puts("[AZERA-UBOOT] Chainloading Full U-Boot @ ");
    uart3_put_hex32(hdr.load_pa);
    uart3_puts("\n");
    uart3_flush_tx();

    azera_jump_raw(hdr.load_pa);
}

/* ---- 1.5s Interactive UART3 Rescue Prompt ---- */

static int poll_rescue_key(void) {
    /* Ensure GPTIMER1 free-running counter is enabled (32.768 kHz) */
    uint32_t tclr = mmio_read32(OMAP3_GPTIMER1_BASE + GPT_TCLR);
    if ((tclr & 1U) == 0U) {
        mmio_write32(OMAP3_GPTIMER1_BASE + GPT_TLDR, 0U);
        mmio_write32(OMAP3_GPTIMER1_BASE + GPT_TCLR, 0x03U); /* AR | ST */
    }

    uint32_t start = mmio_read32(OMAP3_GPTIMER1_BASE + GPT_TCRR);
    uint32_t last = start;
    uint32_t static_polls = 0U;

    for (;;) {
        int ch = uart3_try_getc();
        if (ch >= 0) {
            return ch;
        }
        uint32_t now = mmio_read32(OMAP3_GPTIMER1_BASE + GPT_TCRR);
        if ((now - start) >= RESCUE_PROMPT_TICKS_1P5S) {
            return -1;
        }
        if (now == last) {
            static_polls++;
            if (static_polls >= RESCUE_FALLBACK_POLLS) {
                return -1;
            }
        } else {
            last = now;
            static_polls = 0U;
        }
    }
}

static int normalize_key(int ch) {
    if (ch >= 'A' && ch <= 'Z') {
        return ch + ('a' - 'A');
    }
    return ch;
}

static void execute_target_with_failsafe(uint32_t target, azera_azbc_t *azbc, int manual_override) {
    uint32_t limit = azbc->bootlimit ? azbc->bootlimit : AZBC_DEFAULT_BOOTLIMIT;

    if (!manual_override && (target == AZERA_TARGET_LINUX_A || target == AZERA_TARGET_LINUX_B)) {
        if (azbc->bootcount >= limit) {
            uart3_puts("[AZERA-UBOOT] BOOTLIMIT REACHED (");
            uart3_put_dec(azbc->bootcount);
            uart3_puts(" >= ");
            uart3_put_dec(limit);
            uart3_puts(") -> AUTO-FALLBACK\n");

            uint32_t fb = azbc->fallback_target;
            if (fb == AZERA_TARGET_LINUX_A || fb == AZERA_TARGET_LINUX_B || fb > AZERA_TARGET_FULL_UBOOT) {
                fb = AZERA_TARGET_WINCE;
            }
            azbc->last_boot_reason = AZERA_REASON_BOOTLIMIT;
            azbc_persist(azbc);
            target = fb;
        }
    }

    if (target == AZERA_TARGET_LINUX_A) {
        boot_linux_slot(AZERA_SEC_LINUX_SLOT_A, AZERA_LINUX_SLOT_A_BYTES, "Slot-A",
                        azbc, AZERA_REASON_LINUX_A, 1);
        uart3_puts("[AZERA-UBOOT] Linux Slot-A failed -> trying Linux Slot-B\n");
        boot_linux_slot(AZERA_SEC_LINUX_SLOT_B, AZERA_LINUX_SLOT_B_BYTES, "Slot-B",
                        azbc, AZERA_REASON_LINUX_B, 1);
        uart3_puts("[AZERA-UBOOT] Both Linux slots failed -> AUTO-FALLBACK to WinCE\n");
        target = AZERA_TARGET_WINCE;
    } else if (target == AZERA_TARGET_LINUX_B) {
        boot_linux_slot(AZERA_SEC_LINUX_SLOT_B, AZERA_LINUX_SLOT_B_BYTES, "Slot-B",
                        azbc, AZERA_REASON_LINUX_B, 1);
        uart3_puts("[AZERA-UBOOT] Linux Slot-B failed -> trying Linux Slot-A\n");
        boot_linux_slot(AZERA_SEC_LINUX_SLOT_A, AZERA_LINUX_SLOT_A_BYTES, "Slot-A",
                        azbc, AZERA_REASON_LINUX_A, 1);
        uart3_puts("[AZERA-UBOOT] Both Linux slots failed -> AUTO-FALLBACK to WinCE\n");
        target = AZERA_TARGET_WINCE;
    } else if (target == AZERA_TARGET_FULL_UBOOT) {
        boot_full_uboot();
        uart3_puts("[AZERA-UBOOT] Full U-Boot failed -> AUTO-FALLBACK to WinCE\n");
        target = AZERA_TARGET_WINCE;
    }

    if (target == AZERA_TARGET_WINCE) {
        boot_wince_gfcb();
        uart3_puts("[AZERA-UBOOT] WinCE GFCB failed -> AUTO-FALLBACK to Golden Stock EBOOT\n");
        target = AZERA_TARGET_GOLDEN_EBOOT;
    }

    if (target == AZERA_TARGET_GOLDEN_EBOOT) {
        boot_golden_eboot();
    }
}

void stage2_main(void) {
    azera_azbc_t azbc;
    int had_valid = 0;

    /* 1. Disarm WDT2 immediately */
    wdt2_disarm();

    /* 2. Bring up UART3 debug console (115200 8N1) */
    uart3_init();
    uart3_puts("\n[AZERA-UBOOT] Hyundai Azera HG (OMAP3530) Failsafe Stage-2 v1.0\n");

    /* 3. Prepare HSMMC1 moviNAND PIO controller */
    hsmmc1_init();

    /* 4. Load redundant A/B AZBC boot state */
    azbc_load(&azbc, &had_valid);

    uart3_puts("[AZERA-UBOOT] Target=");
    uart3_put_dec(azbc.boot_target);
    uart3_puts(" Fallback=");
    uart3_put_dec(azbc.fallback_target);
    uart3_puts(" Bootcount=");
    uart3_put_dec(azbc.bootcount);
    uart3_puts("/");
    uart3_put_dec(azbc.bootlimit ? azbc.bootlimit : AZBC_DEFAULT_BOOTLIMIT);
    uart3_puts("\n");

    /* 5. 1.5s interactive rescue prompt */
    uint32_t target = azbc.boot_target;
    int manual_override = 0;

    for (;;) {
        uart3_puts("[AZERA-UBOOT] Rescue: [w]=WinCE [l]=Linux-A [b]=Linux-B [e]=Golden Stock EBOOT [u]=Full U-Boot [r]=Reset bootcount\n");
        int key = normalize_key(poll_rescue_key());
        if (key == 'w') {
            uart3_puts("[AZERA-UBOOT] Key 'w' -> Direct WinCE (GFCB)\n");
            target = AZERA_TARGET_WINCE;
            manual_override = 1;
            break;
        } else if (key == 'l') {
            uart3_puts("[AZERA-UBOOT] Key 'l' -> Linux Slot-A\n");
            target = AZERA_TARGET_LINUX_A;
            manual_override = 1;
            break;
        } else if (key == 'b') {
            uart3_puts("[AZERA-UBOOT] Key 'b' -> Linux Slot-B\n");
            target = AZERA_TARGET_LINUX_B;
            manual_override = 1;
            break;
        } else if (key == 'e') {
            uart3_puts("[AZERA-UBOOT] Key 'e' -> Golden Stock EBOOT\n");
            target = AZERA_TARGET_GOLDEN_EBOOT;
            manual_override = 1;
            break;
        } else if (key == 'u') {
            uart3_puts("[AZERA-UBOOT] Key 'u' -> Full Mainline U-Boot\n");
            target = AZERA_TARGET_FULL_UBOOT;
            manual_override = 1;
            break;
        } else if (key == 'r') {
            azbc.bootcount = 0U;
            azbc.flags |= AZBC_FLAG_BOOT_CONFIRMED;
            azbc_persist(&azbc);
            uart3_puts("[AZERA-UBOOT] Key 'r' -> Bootcount reset to 0\n");
            continue;
        } else {
            break;
        }
    }

    /* 6. Execute chosen target with full zero-brick failsafe cascade */
    execute_target_with_failsafe(target, &azbc, manual_override);

    /* 7. Last-resort interactive rescue loop if ALL slots + Golden EBOOT failed */
    uart3_puts("[AZERA-UBOOT] CRITICAL: All boot paths exhausted! Entering UART3 rescue loop.\n");
    for (;;) {
        int ch = normalize_key(uart3_try_getc());
        if (ch == 'w') {
            boot_wince_gfcb();
        } else if (ch == 'l') {
            boot_linux_slot(AZERA_SEC_LINUX_SLOT_A, AZERA_LINUX_SLOT_A_BYTES, "Slot-A",
                            &azbc, AZERA_REASON_LINUX_A, 0);
        } else if (ch == 'b') {
            boot_linux_slot(AZERA_SEC_LINUX_SLOT_B, AZERA_LINUX_SLOT_B_BYTES, "Slot-B",
                            &azbc, AZERA_REASON_LINUX_B, 0);
        } else if (ch == 'e') {
            boot_golden_eboot();
        } else if (ch == 'u') {
            boot_full_uboot();
        } else if (ch == 'r') {
            azbc.bootcount = 0U;
            azbc_persist(&azbc);
            uart3_puts("[AZERA-UBOOT] Bootcount reset to 0\n");
        }
    }
}
