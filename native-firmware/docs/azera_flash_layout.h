/* SPDX-License-Identifier: GPL-2.0-only
 *
 * azera_flash_layout.h — Single Source of Truth for the 2013 Hyundai Azera HG
 * (TI OMAP3530 moviNAND) Dual-OS Zero-Brick Flash Layout.
 *
 * Every offset below is empirically verified against the real car dump
 * (Azera-firmware-backup/Run00000001/firmware-prefix.bin, 64 MiB):
 *   - XLDR  (0x000000..0x01FFFF, sec 0x0000..0x00FF): NEVER MODIFIED.
 *   - EBOOT (0x020000..0x05FFFF, sec 0x0100..0x02FF): EBOOT or Azera Failsafe U-Boot (<= 0x3FE00).
 *   - LOGO  (0x060000..0x11FFFF, sec 0x0300..0x08FF): 800x480 RGB565 BMP (<= 0x11FE00).
 *   - EMPTY GAP (0x120000..0x17FDFF, sec 0x0900..0x0BFE, 383.5 KiB verified 100% zeroed):
 *       * Golden Stock EBOOT Backup: 0x120000..0x15FFFF (sec 0x0900..0x0AFF, 256 KiB exact).
 *       * AZBC Primary State:        0x160000 (sec 0x0B00, 512 B).
 *       * AZBC Mirror State:         0x161000 (sec 0x0B08, 512 B).
 *   - GFCB  (0x17FE00..0x17FFFF, sec 0x0BFF, 512 B): WinCE OS config & checksum header.
 *   - WINCE (0x180000..0x16FFFFF, sec 0x0C00.., 22 MiB): Native WinCE 6.0 ROM (azera-os.nb0).
 *   - EMPTY RESERVED OS SPACE (0x1700000..0x3FFFC00, 23..64 MiB, 41 MiB verified 100% zeroed):
 *       * Linux Slot A: 0x2000000..0x2FFFFFF (sec 0x10000, 16 MiB) — AZLN header + zImage + DTB.
 *       * Linux Slot B: 0x3000000..0x3BFFFFF (sec 0x18000, 12 MiB) — A/B fallback Linux slot.
 *       * Full U-Boot:  0x3C00000..0x3DFFFFF (sec 0x1E000,  2 MiB) — optional mainline u-boot.bin.
 */
#ifndef AZERA_FLASH_LAYOUT_H
#define AZERA_FLASH_LAYOUT_H

#include <stdint.h>

#define AZERA_SECTOR_SIZE             512U

/* Verified immutable & stock regions */
#define AZERA_SEC_XLDR                0x0000U   /* 0x000000: 128 KiB — NEVER WRITE */
#define AZERA_SEC_EBOOT               0x0100U   /* 0x020000: 256 KiB (cap 0x3FE00) */
#define AZERA_EBOOT_MAX_BYTES         0x3FE00U  /* Verified WriteFlashEBOOT cap */
#define AZERA_EBOOT_SLOT_BYTES        0x40000U  /* 512 sectors (exact XLDR read size) */
#define AZERA_SEC_LOGO                0x0300U   /* 0x060000: 768 KiB RGB565 BMP */
#define AZERA_LOGO_MAX_BYTES          0x11FE00U

/* Zero-brick backup & A/B boot control inside verified 0x120000..0x17FDFF empty gap */
#define AZERA_SEC_GOLDEN_EBOOT        0x0900U   /* 0x120000: 256 KiB bit-exact stock EBOOT */
#define AZERA_SEC_AZBC_PRIMARY        0x0B00U   /* 0x160000: 512 B primary boot control */
#define AZERA_SEC_AZBC_MIRROR         0x0B08U   /* 0x161000: 512 B mirror boot control */

/* Stock WinCE OS regions */
#define AZERA_SEC_GFCB                0x0BFFU   /* 0x17FE00: 512 B WinCE GFCB header */
#define AZERA_SEC_WINCE_OS            0x0C00U   /* 0x180000: Native WinCE 6.0 azera-os.nb0 */

/* Dual-OS Linux & optional Full U-Boot slots inside verified 23..64 MiB empty space */
#define AZERA_SEC_LINUX_SLOT_A        0x10000U  /* 0x2000000 (32 MiB): 16 MiB Linux A */
#define AZERA_LINUX_SLOT_A_BYTES      0x1000000U
#define AZERA_SEC_LINUX_SLOT_B        0x18000U  /* 0x3000000 (48 MiB): 12 MiB Linux B */
#define AZERA_LINUX_SLOT_B_BYTES      0x0C00000U
#define AZERA_SEC_FULL_UBOOT          0x1E000U  /* 0x3C00000 (60 MiB): 2 MiB optional full U-Boot */
#define AZERA_FULL_UBOOT_MAX_BYTES    0x0200000U

/* Physical SDRAM addresses (TI OMAP3530, 256 MiB @ 0x80000000..0x90000000) */
#define AZERA_SDRAM_BASE              0x80000000U
#define AZERA_BSP_ARGS_PA             0x80000000U
#define AZERA_WINCE_LOAD_PA           0x80001000U
#define AZERA_WINCE_ENTRY_PA          0x8000AADCU
#define AZERA_LINUX_ZIMAGE_PA         0x80008000U
#define AZERA_LINUX_DTB_PA            0x86000000U /* 96 MiB offset: clear of 23 MiB decompressed Image, VRAM & U-Boot */
#define AZERA_EBOOT_LOAD_PA           0x87E00000U
#define AZERA_RELOC_SCRATCH_PA        0x87F00000U /* 256 KiB scratch for Golden EBOOT bounce */

/* Boot targets */
#define AZERA_TARGET_WINCE            0U /* Direct GFCB WinCE boot (fastest & safest default) */
#define AZERA_TARGET_LINUX_A          1U /* Direct Linux Slot A (0x2000000) */
#define AZERA_TARGET_LINUX_B          2U /* Direct Linux Slot B (0x3000000) */
#define AZERA_TARGET_GOLDEN_EBOOT     3U /* Chainload preserved Golden Stock EBOOT (0x120000) */
#define AZERA_TARGET_FULL_UBOOT       4U /* Chainload optional full mainline U-Boot (0x3C00000) */

#define AZBC_MAGIC                    0x43425A41U /* "AZBC" LE */
#define AZBC_VERSION                  1U
#define AZBC_DEFAULT_BOOTLIMIT        3U

#define AZBC_FLAG_GOLDEN_VALID        (1U << 0)
#define AZBC_FLAG_LINUX_A_VALID       (1U << 1)
#define AZBC_FLAG_LINUX_B_VALID       (1U << 2)
#define AZBC_FLAG_FALLBACK_WINCE      (1U << 3)
#define AZBC_FLAG_FALLBACK_GOLDEN     (1U << 4)
#define AZBC_FLAG_BOOT_CONFIRMED      (1U << 5)

/* 512-byte A/B redundant Azera Boot Control Block (at sec 0x0B00 & 0x0B08) */
typedef struct {
    uint32_t magic;                 /* +0x00: AZBC_MAGIC ("AZBC") */
    uint32_t version;               /* +0x04: AZBC_VERSION (1) */
    uint32_t seq;                   /* +0x08: monotonic generation counter (higher wins) */
    uint32_t boot_target;           /* +0x0C: AZERA_TARGET_* */
    uint32_t fallback_target;       /* +0x10: target when bootcount >= bootlimit */
    uint32_t bootcount;             /* +0x14: incremented on Linux attempt, cleared on healthy boot */
    uint32_t bootlimit;             /* +0x18: max consecutive failed boots before auto-fallback (3) */
    uint32_t flags;                 /* +0x1C: AZBC_FLAG_* */
    uint32_t golden_eboot_bytes;    /* +0x20: exact byte size of Golden Stock EBOOT */
    uint32_t uboot_stage2_bytes;    /* +0x24: exact byte size of active U-Boot stage-2 */
    uint8_t  golden_eboot_sha256[32]; /* +0x28: SHA-256 of stock EBOOT in Golden Slot */
    uint8_t  uboot_stage2_sha256[32]; /* +0x48: SHA-256 of active U-Boot stage-2 */
    uint32_t last_boot_reason;      /* +0x68: diagnostic code written by bootloader */
    uint8_t  reserved[396];         /* +0x6C..0x1F7 */
    uint32_t crc32_fields;          /* +0x1F8: IEEE 802.3 CRC32 of bytes [0x00..0x1F7] */
    uint32_t magic_tail;            /* +0x1FC: ~AZBC_MAGIC (0xBCBDA5BE) */
} azera_azbc_t;

#define AZLN_MAGIC                    0x4E4C5A41U /* "AZLN" LE */
#define AZLN_VERSION                  1U

/* 512-byte Azera Linux Boot Slot Header (at start of Slot A 0x10000 / Slot B 0x18000).
 * Followed immediately by sector-aligned zImage (at +512) and sector-aligned DTB. */
typedef struct {
    uint32_t magic;                 /* +0x00: AZLN_MAGIC ("AZLN") */
    uint32_t version;               /* +0x04: AZLN_VERSION (1) */
    uint32_t zimage_offset;         /* +0x08: byte offset from slot start (512, 512B aligned) */
    uint32_t zimage_size;           /* +0x0C: exact zImage byte size */
    uint32_t dtb_offset;            /* +0x10: byte offset from slot start (512B aligned) */
    uint32_t dtb_size;              /* +0x14: exact DTB byte size */
    uint32_t zimage_crc32;          /* +0x18: IEEE CRC32 of zImage bytes */
    uint32_t dtb_crc32;             /* +0x1C: IEEE CRC32 of DTB bytes */
    uint8_t  zimage_sha256[32];     /* +0x20: SHA-256 of zImage */
    uint8_t  dtb_sha256[32];        /* +0x40: SHA-256 of DTB */
    char     label[64];             /* +0x60: human-readable kernel build label */
    uint8_t  reserved[344];         /* +0xA0..0x1F7 */
    uint32_t header_crc32;          /* +0x1F8: IEEE CRC32 of bytes [0x00..0x1F7] */
    uint32_t magic_tail;            /* +0x1FC: ~AZLN_MAGIC */
} azera_azln_t;

#endif /* AZERA_FLASH_LAYOUT_H */
