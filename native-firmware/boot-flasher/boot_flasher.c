/* SPDX-License-Identifier: GPL-2.0-only
 *
 * boot_flasher.c — AzeraBootFlasher v1.2 (Zero-Brick Dual-OS & EBOOT->U-Boot Utility)
 * Target: 2013 Hyundai Azera HG (TI OMAP3530 Cortex-A8, WinCE 6.0 ARMv7)
 *
 * Strict Safety Invariants:
 *   1. BRAW tag is EXCLUDED from the binary; XLDR (sectors 0x0000..0x00FF) is
 *      hard-blocked in every code path.
 *   2. DMPW is restricted by a strict compile+runtime sector allowlist:
 *        - Golden Stock EBOOT Backup: [0x0900 .. 0x0B00) (256 KiB)
 *        - AZBC Primary / Mirror:     [0x0B00 .. 0x0B01), [0x0B08 .. 0x0B09)
 *        - Linux Slot A / Slot B:     [0x10000 .. 0x18000), [0x18000 .. 0x1E000)
 *        - Optional Full U-Boot:      [0x1E000 .. 0x1F000)
 *      DMPW can NEVER touch XLDR, EBOOT, LOGO, CONF (0xBFF), or WinCE OS (0xC00..0xFFFF).
 *   3. BIPO (EBOOT 0x0100..0x02FF, <= 0x3FE00) is ONLY invoked after:
 *        - moviDisk.dll SHA-256 Gate 1 passes,
 *        - Golden Stock EBOOT has been copied to USB AND moviNAND 0x0900 AND
 *          verified byte-for-byte via DMPR SHA-256,
 *        - Redundant AZBC Primary + Mirror (boot_target=WINCE, fallback=GOLDEN_EBOOT)
 *          have been written and verified.
 *   4. After BIPO write, DMPR verifies every byte of 0x0100; ANY mismatch
 *      triggers an automatic immediate rollback to Golden Stock EBOOT!
 */

#include <stdint.h>
#include "../docs/azera_flash_layout.h"
#include "../flasher/flasher_core.h"

/* ---- Distinct Error Codes for AzeraBootFlasher ---- */
typedef enum {
    BF_OK                        = 0,
    BF_ERR_ARGS                  = 1,
    BF_ERR_DRIVER_MISMATCH       = 11,
    BF_ERR_DISK_OPEN             = 50,
    BF_ERR_IO                    = 51,
    BF_ERR_FORBIDDEN_SECTOR      = 79,
    BF_ERR_UBOOT_OPEN            = 100,
    BF_ERR_UBOOT_INVALID         = 101,
    BF_ERR_EBOOT_READ_FAIL       = 102,
    BF_ERR_GOLDEN_BACKUP_FAIL    = 103,
    BF_ERR_AZBC_WRITE_FAIL       = 104,
    BF_ERR_UBOOT_VERIFY_ROLLBACK = 105,
    BF_ERR_ROLLBACK_CRITICAL     = 106,
    BF_ERR_RESTORE_NO_GOLDEN     = 107,
    BF_ERR_RESTORE_VERIFY_FAIL   = 108,
    BF_ERR_LINUX_OPEN            = 110,
    BF_ERR_LINUX_INVALID         = 111,
    BF_ERR_LINUX_VERIFY_FAIL     = 112
} BootFlashErr;

/* ---- Verified coredll.dll WinCE 6.0 Imports ---- */
extern H   CreateFileW(const W *name, U32 access, U32 share, void *sa, U32 disp, U32 attrs, H tmpl);
extern int ReadFile(H h, void *buf, U32 n, U32 *got, void *ovl);
extern int WriteFile(H h, const void *buf, U32 n, U32 *put, void *ovl);
extern int FlushFileBuffers(H h);
extern U32 GetFileSize(H h, U32 *hi);
extern U32 SetFilePointer(H h, int dist, int *hi, U32 method);
extern int CloseHandle(H h);
extern int CreateDirectoryW(const W *path, void *sa);
extern int DeviceIoControl(H h, U32 code, void *inb, U32 inl, void *outb, U32 outl, U32 *ret, void *ovl);
extern U32 GetLastError(void);
extern const W *GetCommandLineW(void);
extern void OutputDebugStringW(const W *s);
extern void ExitThread(U32 code);

#define BF_BAD_HANDLE      ((H)(uintptr_t)0xFFFFFFFFu)
#define BF_GENERIC_READ    0x80000000u
#define BF_GENERIC_WRITE   0x40000000u
#define BF_SHARE_RW        0x00000003u
#define BF_CREATE_ALWAYS   2u
#define BF_OPEN_EXISTING   3u
#define BF_OPEN_ALWAYS     4u
#define BF_ATTR_NORMAL     0x00000080u
#define BF_FILE_END        2u
#define BF_XFER_CHUNK      0x2000u /* 8 KiB = 16 sectors */

#define LIT(s) ((const W *)u##s)

/* Aligned static buffers (avoid large stack allocations on WinCE 6.0) */
static U8 g_eboot_buf[AZERA_EBOOT_SLOT_BYTES] __attribute__((aligned(32)));
static U8 g_uboot_buf[AZERA_EBOOT_SLOT_BYTES] __attribute__((aligned(32)));
static U8 g_xfer_a[BF_XFER_CHUNK]             __attribute__((aligned(32)));
static U8 g_xfer_b[BF_XFER_CHUNK]             __attribute__((aligned(32)));
static U8 g_sec_a[AZ_SECTOR_SIZE]             __attribute__((aligned(32)));
static U8 g_sec_b[AZ_SECTOR_SIZE]             __attribute__((aligned(32)));

static H g_log = BF_BAD_HANDLE;
static W g_arg_path[260];

/* Freestanding memcpy/memset + EABI aliases so LLVM never pulls compiler-rt */
void *memcpy(void *dst, const void *src, unsigned int n) {
    U8 *d = (U8 *)dst;
    const U8 *s = (const U8 *)src;
    while (n--) *d++ = *s++;
    return dst;
}
void *memset(void *dst, int c, unsigned int n) {
    U8 *d = (U8 *)dst;
    while (n--) *d++ = (U8)c;
    return dst;
}
void __aeabi_memcpy(void *d, const void *s, unsigned int n) { (void)memcpy(d, s, n); }
void __aeabi_memcpy4(void *d, const void *s, unsigned int n) { (void)memcpy(d, s, n); }
void __aeabi_memclr(void *d, unsigned int n) { (void)memset(d, 0, n); }
void __aeabi_memclr4(void *d, unsigned int n) { (void)memset(d, 0, n); }

/* ---- Freestanding Helpers & Logging ---- */
static void bf_log_raw(const char *s) {
    W wbuf[256];
    U32 n = 0u, put = 0u;
    while (s[n] && n < 255u) {
        wbuf[n] = (W)(U8)s[n];
        n++;
    }
    wbuf[n] = 0;
    OutputDebugStringW(wbuf);
    if (g_log != BF_BAD_HANDLE && n > 0u) {
        (void)WriteFile(g_log, s, n, &put, 0);
    }
}

static void bf_log_line(const char *s) {
    bf_log_raw(s);
    bf_log_raw("\r\n");
    if (g_log != BF_BAD_HANDLE) (void)FlushFileBuffers(g_log);
}

static void bf_log_hex32(U32 v) {
    static const char hex[] = "0123456789ABCDEF";
    char buf[11];
    int i;
    buf[0] = '0'; buf[1] = 'x';
    for (i = 0; i < 8; i++) buf[2 + i] = hex[(v >> (28 - i * 4)) & 0xFu];
    buf[10] = 0;
    bf_log_raw(buf);
}

static void bf_log_sha256(const U8 d[32]) {
    static const char hex[] = "0123456789abcdef";
    char buf[65];
    U32 i;
    for (i = 0; i < 32u; i++) {
        buf[i * 2u]      = hex[d[i] >> 4];
        buf[i * 2u + 1u] = hex[d[i] & 0xFu];
    }
    buf[64] = 0;
    bf_log_raw(buf);
}

static void bf_log_open(void) {
    g_log = CreateFileW(LIT("\\DiskB\\AzeraBootFlasher.log"),
                        BF_GENERIC_WRITE, BF_SHARE_RW, 0,
                        BF_OPEN_ALWAYS, BF_ATTR_NORMAL, 0);
    if (g_log != BF_BAD_HANDLE) {
        (void)SetFilePointer(g_log, 0, 0, BF_FILE_END);
    }
}

static void bf_log_close(void) {
    if (g_log != BF_BAD_HANDLE) {
        (void)FlushFileBuffers(g_log);
        (void)CloseHandle(g_log);
        g_log = BF_BAD_HANDLE;
    }
}

static void bf_wcopy(W *dst, const W *src, U32 cap) {
    U32 i = 0u;
    while (src && src[i] && i + 1u < cap) {
        dst[i] = src[i];
        i++;
    }
    if (cap) dst[i] = 0;
}

static int bf_wmatch_ci(const W *s, const char *lit) {
    U32 i = 0u;
    while (lit[i]) {
        W a = s[i];
        W b = (W)(U8)lit[i];
        if (a >= (W)'A' && a <= (W)'Z') a = (W)(a + 32);
        if (b >= (W)'A' && b <= (W)'Z') b = (W)(b + 32);
        if (a != b) return 0;
        i++;
    }
    return (s[i] == 0 || s[i] == (W)' ' || s[i] == (W)'\t' || s[i] == (W)'=');
}

/* ---- Strict Sector Allowlist & moviDisk IOCTL 0xBBD Wrappers ---- */
static int bf_dmpw_range_allowed(U32 start_sec, U32 n_sec) {
    U32 end_sec;
    if (n_sec == 0u || start_sec < AZERA_SEC_GOLDEN_EBOOT) return 0;
    if (start_sec > 0xFFFFFFFFu - n_sec) return 0;
    end_sec = start_sec + n_sec;

    /* Golden Stock EBOOT Slot: [0x0900 .. 0x0B00) */
    if (start_sec >= AZERA_SEC_GOLDEN_EBOOT && end_sec <= (AZERA_SEC_GOLDEN_EBOOT + 0x200u)) return 1;
    /* AZBC Primary: [0x0B00 .. 0x0B01) */
    if (start_sec == AZERA_SEC_AZBC_PRIMARY && n_sec == 1u) return 1;
    /* AZBC Mirror: [0x0B08 .. 0x0B09) */
    if (start_sec == AZERA_SEC_AZBC_MIRROR && n_sec == 1u) return 1;
    /* Linux Slot A: [0x10000 .. 0x18000) */
    if (start_sec >= AZERA_SEC_LINUX_SLOT_A && end_sec <= (AZERA_SEC_LINUX_SLOT_A + (AZERA_LINUX_SLOT_A_BYTES >> 9))) return 1;
    /* Linux Slot B: [0x18000 .. 0x1E000) */
    if (start_sec >= AZERA_SEC_LINUX_SLOT_B && end_sec <= (AZERA_SEC_LINUX_SLOT_B + (AZERA_LINUX_SLOT_B_BYTES >> 9))) return 1;
    /* Optional Full U-Boot Slot: [0x1E000 .. 0x1F000) */
    if (start_sec >= AZERA_SEC_FULL_UBOOT && end_sec <= (AZERA_SEC_FULL_UBOOT + (AZERA_FULL_UBOOT_MAX_BYTES >> 9))) return 1;

    return 0;
}

static BootFlashErr bf_bbd_raw(H disk, BbdReq *req) {
    U32 status = AZ_BBD_STATUS_SENTINEL;
    U32 ret = 0u;
    /* Hard guard: BRAW is NEVER allowed (XLDR sectors 0x0000..0x00FF immutable) */
    if (req->tag[0] == 'B' && req->tag[1] == 'R' && req->tag[2] == 'A' && req->tag[3] == 'W') {
        bf_log_line("[GUARD] REFUSED BRAW!");
        return BF_ERR_FORBIDDEN_SECTOR;
    }
    (void)DeviceIoControl(disk, AZ_IOCTL_BBD, req, (U32)sizeof(BbdReq), &status, 4u, &ret, 0);
    return (status == 0u) ? BF_OK : BF_ERR_IO;
}

static BootFlashErr bf_dmpr_read(H disk, U32 start_sec, U8 *dst, U32 byte_len) {
    BbdReq req;
    BootFlashErr rc;
    U32 off = 0u;

    bbd_init_dmpr(&req, start_sec, g_xfer_a);
    rc = bf_bbd_raw(disk, &req);
    if (rc != BF_OK) return rc;

    while (off < byte_len) {
        U32 rem = byte_len - off;
        U32 chunk = (rem > BF_XFER_CHUNK) ? BF_XFER_CHUNK : rem;
        U32 aligned = (chunk + 511u) & ~511u;
        bbd_xfer_read(&req, aligned, g_xfer_a);
        rc = bf_bbd_raw(disk, &req);
        if (rc != BF_OK) return rc;
        fl_copy(dst + off, g_xfer_a, chunk);
        off += chunk;
    }
    return BF_OK;
}

static BootFlashErr bf_dmpw_write(H disk, U32 start_sec, const U8 *src, U32 byte_len) {
    BbdReq req;
    BootFlashErr rc;
    U32 n_sec = (byte_len + 511u) >> 9;
    U32 off = 0u;

    if (!bf_dmpw_range_allowed(start_sec, n_sec)) {
        bf_log_raw("[GUARD] REFUSED DMPW out-of-allowlist sec=");
        bf_log_hex32(start_sec);
        bf_log_raw(" n=");
        bf_log_hex32(n_sec);
        bf_log_line("");
        return BF_ERR_FORBIDDEN_SECTOR;
    }

    fl_zero(&req, (U32)sizeof(req));
    req.mode = 1u;
    req.op = 2u;
    req.tag[0] = 'D'; req.tag[1] = 'M'; req.tag[2] = 'P'; req.tag[3] = 'W';
    req.flags10 = 0x08u;
    req.start_sector = start_sec;
    req.length = n_sec * AZ_SECTOR_SIZE;
    req.flags1c = 0x10u;
    req.buf_ptr = (U32)(uintptr_t)g_xfer_a;
    rc = bf_bbd_raw(disk, &req);
    if (rc != BF_OK) return rc;

    while (off < byte_len) {
        U32 rem = byte_len - off;
        U32 chunk = (rem > BF_XFER_CHUNK) ? BF_XFER_CHUNK : rem;
        U32 aligned = (chunk + 511u) & ~511u;
        fl_zero(g_xfer_a, aligned);
        fl_copy(g_xfer_a, src + off, chunk);
        req.op = 3u;
        req.length = aligned;
        req.buf_ptr = (U32)(uintptr_t)g_xfer_a;
        rc = bf_bbd_raw(disk, &req);
        if (rc != BF_OK) return rc;
        off += chunk;
    }
    return BF_OK;
}

static BootFlashErr bf_bipo_write_eboot(H disk, const U8 *src, U32 byte_len) {
    BbdReq req;
    BootFlashErr rc;
    U32 off = 0u;
    U32 aligned_total = (byte_len + 511u) & ~511u;

    if (byte_len < 1024u || aligned_total > AZERA_EBOOT_MAX_BYTES) {
        bf_log_line("[GUARD] REFUSED BIPO size out of bounds (<= 0x3FE00)");
        return BF_ERR_UBOOT_INVALID;
    }

    fl_zero(&req, (U32)sizeof(req));
    req.mode = 1u;
    req.op = 2u;
    req.tag[0] = 'B'; req.tag[1] = 'I'; req.tag[2] = 'P'; req.tag[3] = 'O';
    req.flags10 = 0x08u;
    req.start_sector = 0u;
    req.length = aligned_total;
    req.flags1c = 0x10u;
    req.buf_ptr = (U32)(uintptr_t)g_xfer_a;
    rc = bf_bbd_raw(disk, &req);
    if (rc != BF_OK) return rc;

    while (off < aligned_total) {
        U32 rem = aligned_total - off;
        U32 chunk = (rem > 0x1000u) ? 0x1000u : rem;
        fl_zero(g_xfer_a, chunk);
        if (off < byte_len) {
            U32 copy_n = (byte_len - off < chunk) ? (byte_len - off) : chunk;
            fl_copy(g_xfer_a, src + off, copy_n);
        }
        req.op = 3u;
        req.length = chunk;
        req.buf_ptr = (U32)(uintptr_t)g_xfer_a;
        rc = bf_bbd_raw(disk, &req);
        if (rc != BF_OK) return rc;
        off += chunk;
    }
    return BF_OK;
}

/* ---- Gate 1: Verify \Windows\moviDisk.dll Exact SHA-256 ---- */
static BootFlashErr bf_verify_movidisk(void) {
    H h;
    U32 sz, rem, got;
    Sha256Ctx sha;
    U8 digest[32];

    h = CreateFileW(LIT("\\Windows\\moviDisk.dll"), BF_GENERIC_READ, BF_SHARE_RW,
                    0, BF_OPEN_EXISTING, BF_ATTR_NORMAL, 0);
    if (h == BF_BAD_HANDLE) {
        bf_log_line("[GATE1] FAIL: cannot open \\Windows\\moviDisk.dll");
        return BF_ERR_DRIVER_MISMATCH;
    }
    sz = GetFileSize(h, 0);
    if (sz != AZ_EXPECTED_MOVIDISK_SIZE) {
        CloseHandle(h);
        bf_log_line("[GATE1] FAIL: moviDisk.dll size mismatch");
        return BF_ERR_DRIVER_MISMATCH;
    }
    sha256_init(&sha);
    rem = sz;
    while (rem > 0u) {
        U32 n = (rem > BF_XFER_CHUNK) ? BF_XFER_CHUNK : rem;
        got = 0u;
        if (!ReadFile(h, g_xfer_a, n, &got, 0) || got != n) {
            CloseHandle(h);
            return BF_ERR_DRIVER_MISMATCH;
        }
        sha256_update(&sha, g_xfer_a, n);
        rem -= n;
    }
    CloseHandle(h);
    sha256_final(&sha, digest);
    if (!fl_bytes_eq(digest, AZ_EXPECTED_MOVIDISK_SHA256, 32u)) {
        bf_log_line("[GATE1] FAIL: moviDisk.dll SHA-256 mismatch");
        return BF_ERR_DRIVER_MISMATCH;
    }
    bf_log_line("[GATE1] PASS: moviDisk.dll SHA-256 verified");
    return BF_OK;
}

/* ---- AZBC Redundant Boot Control Block Helpers ---- */
static U32 bf_azbc_crc(const azera_azbc_t *b) {
    return crc32_update(0xFFFFFFFFu, (const U8 *)b, 0x1F8u) ^ 0xFFFFFFFFu;
}

static int bf_azbc_valid(const U8 raw[512], azera_azbc_t *out) {
    azera_azbc_t tmp;
    fl_copy(&tmp, raw, 512u);
    if (tmp.magic != AZBC_MAGIC || tmp.magic_tail != ~AZBC_MAGIC) return 0;
    if (tmp.version != AZBC_VERSION) return 0;
    if (bf_azbc_crc(&tmp) != tmp.crc32_fields) return 0;
    if (out) *out = tmp;
    return 1;
}

static void bf_azbc_seal(azera_azbc_t *b) {
    b->magic = AZBC_MAGIC;
    b->version = AZBC_VERSION;
    b->crc32_fields = bf_azbc_crc(b);
    b->magic_tail = ~AZBC_MAGIC;
}

static int bf_azbc_load(H disk, azera_azbc_t *out) {
    azera_azbc_t a, b;
    int va = 0, vb = 0;
    if (bf_dmpr_read(disk, AZERA_SEC_AZBC_PRIMARY, g_sec_a, 512u) == BF_OK) {
        va = bf_azbc_valid(g_sec_a, &a);
    }
    if (bf_dmpr_read(disk, AZERA_SEC_AZBC_MIRROR, g_sec_b, 512u) == BF_OK) {
        vb = bf_azbc_valid(g_sec_b, &b);
    }
    if (va && vb) {
        *out = (a.seq >= b.seq) ? a : b;
        return 1;
    }
    if (va) { *out = a; return 1; }
    if (vb) { *out = b; return 1; }
    return 0;
}

static BootFlashErr bf_azbc_store_verified(H disk, azera_azbc_t *b) {
    U8 raw[512];
    BootFlashErr rc;
    bf_azbc_seal(b);
    fl_copy(raw, b, 512u);

    rc = bf_dmpw_write(disk, AZERA_SEC_AZBC_PRIMARY, raw, 512u);
    if (rc != BF_OK) return BF_ERR_AZBC_WRITE_FAIL;
    rc = bf_dmpr_read(disk, AZERA_SEC_AZBC_PRIMARY, g_sec_a, 512u);
    if (rc != BF_OK || !fl_bytes_eq(raw, g_sec_a, 512u)) return BF_ERR_AZBC_WRITE_FAIL;

    rc = bf_dmpw_write(disk, AZERA_SEC_AZBC_MIRROR, raw, 512u);
    if (rc != BF_OK) return BF_ERR_AZBC_WRITE_FAIL;
    rc = bf_dmpr_read(disk, AZERA_SEC_AZBC_MIRROR, g_sec_b, 512u);
    if (rc != BF_OK || !fl_bytes_eq(raw, g_sec_b, 512u)) return BF_ERR_AZBC_WRITE_FAIL;

    return BF_OK;
}

static void bf_sha256_buf(const U8 *buf, U32 len, U8 out[32]) {
    Sha256Ctx ctx;
    sha256_init(&ctx);
    sha256_update(&ctx, buf, len);
    sha256_final(&ctx, out);
}

static int bf_is_arm_branch(const U8 *buf, U32 len) {
    if (len < 4u) return 0;
    U32 w0 = rd_le32(buf);
    /* ARM unconditional branch (0xEA......) or ldr pc,[pc,...] (0xE59FF...) */
    return ((w0 & 0xFF000000u) == 0xEA000000u) || ((w0 & 0xFFFFF000u) == 0xE59FF000u);
}

static BootFlashErr bf_write_usb_file(const W *path, const U8 *buf, U32 len) {
    H h;
    U32 off = 0u, put = 0u;
    (void)CreateDirectoryW(LIT("\\DiskB\\AZERA-RESTORE"), 0);
    h = CreateFileW(path, BF_GENERIC_WRITE, BF_SHARE_RW, 0, BF_CREATE_ALWAYS, BF_ATTR_NORMAL, 0);
    if (h == BF_BAD_HANDLE) return BF_ERR_GOLDEN_BACKUP_FAIL;
    while (off < len) {
        U32 n = (len - off > BF_XFER_CHUNK) ? BF_XFER_CHUNK : (len - off);
        put = 0u;
        if (!WriteFile(h, buf + off, n, &put, 0) || put != n) {
            CloseHandle(h);
            return BF_ERR_GOLDEN_BACKUP_FAIL;
        }
        off += n;
    }
    (void)FlushFileBuffers(h);
    CloseHandle(h);
    return BF_OK;
}

/* ---- Mode 1: /flash-uboot <path> (5-Step Atomic Zero-Brick EBOOT Replacement) ---- */
static BootFlashErr run_flash_uboot(const W *uboot_path) {
    H hf, disk;
    U32 uboot_sz, off, got;
    U8 uboot_sha[32], golden_sha[32], verify_sha[32];
    azera_azbc_t azbc;
    BootFlashErr rc;

    bf_log_line("=== MODE: /flash-uboot (ZERO-BRICK ATOMIC EBOOT->UBOOT) ===");
    rc = bf_verify_movidisk();
    if (rc != BF_OK) return rc;

    /* Step 1: Load & validate U-Boot binary */
    hf = CreateFileW(uboot_path, BF_GENERIC_READ, BF_SHARE_RW, 0, BF_OPEN_EXISTING, BF_ATTR_NORMAL, 0);
    if (hf == BF_BAD_HANDLE) {
        bf_log_line("[UBOOT] FAIL: cannot open U-Boot binary");
        return BF_ERR_UBOOT_OPEN;
    }
    uboot_sz = GetFileSize(hf, 0);
    if (uboot_sz < 1024u || uboot_sz > AZERA_EBOOT_MAX_BYTES) {
        CloseHandle(hf);
        bf_log_raw("[UBOOT] FAIL: invalid size="); bf_log_hex32(uboot_sz); bf_log_line("");
        return BF_ERR_UBOOT_INVALID;
    }
    fl_zero(g_uboot_buf, AZERA_EBOOT_SLOT_BYTES);
    off = 0u;
    while (off < uboot_sz) {
        U32 n = (uboot_sz - off > BF_XFER_CHUNK) ? BF_XFER_CHUNK : (uboot_sz - off);
        got = 0u;
        if (!ReadFile(hf, g_uboot_buf + off, n, &got, 0) || got != n) {
            CloseHandle(hf);
            return BF_ERR_UBOOT_OPEN;
        }
        off += n;
    }
    CloseHandle(hf);

    if (!bf_is_arm_branch(g_uboot_buf, uboot_sz)) {
        bf_log_line("[UBOOT] FAIL: missing ARM entry branch vector at +0x00");
        return BF_ERR_UBOOT_INVALID;
    }
    U32 aligned_uboot = (uboot_sz + 511u) & ~511u;
    bf_sha256_buf(g_uboot_buf, aligned_uboot, uboot_sha);
    bf_log_raw("[UBOOT] Validated size="); bf_log_hex32(uboot_sz);
    bf_log_raw(" sha256="); bf_log_sha256(uboot_sha); bf_log_line("");

    /* Step 2: Open DSK1: RW and preserve current stock EBOOT into Golden Slot (0x0900) + USB */
    disk = CreateFileW(LIT("DSK1:"), BF_GENERIC_READ | BF_GENERIC_WRITE,
                       BF_SHARE_RW, 0, BF_OPEN_EXISTING, 0, 0);
    if (disk == BF_BAD_HANDLE) return BF_ERR_DISK_OPEN;

    /* Check if Golden Slot already has a verified stock EBOOT (re-flashing U-Boot over U-Boot!) */
    int has_existing_azbc = bf_azbc_load(disk, &azbc);
    int golden_already_ok = 0;
    if (has_existing_azbc && (azbc.flags & AZBC_FLAG_GOLDEN_VALID)) {
        if (bf_dmpr_read(disk, AZERA_SEC_GOLDEN_EBOOT, g_eboot_buf, AZERA_EBOOT_SLOT_BYTES) == BF_OK) {
            bf_sha256_buf(g_eboot_buf, AZERA_EBOOT_SLOT_BYTES, golden_sha);
            if (fl_bytes_eq(golden_sha, azbc.golden_eboot_sha256, 32u) && bf_is_arm_branch(g_eboot_buf, AZERA_EBOOT_SLOT_BYTES)) {
                golden_already_ok = 1;
                bf_log_line("[GOLDEN] Existing verified Golden Stock EBOOT preserved in sec 0x0900");
            }
        }
    }

    if (!golden_already_ok) {
        /* Read live stock EBOOT from sec 0x0100 */
        rc = bf_dmpr_read(disk, AZERA_SEC_EBOOT, g_eboot_buf, AZERA_EBOOT_SLOT_BYTES);
        if (rc != BF_OK || !bf_is_arm_branch(g_eboot_buf, AZERA_EBOOT_SLOT_BYTES)) {
            CloseHandle(disk);
            bf_log_line("[GOLDEN] FAIL: cannot read valid stock EBOOT from sec 0x0100");
            return BF_ERR_EBOOT_READ_FAIL;
        }
        bf_sha256_buf(g_eboot_buf, AZERA_EBOOT_SLOT_BYTES, golden_sha);
        bf_log_raw("[GOLDEN] Stock EBOOT sha256="); bf_log_sha256(golden_sha); bf_log_line("");

        /* Backup copy 1: USB \DiskB\AZERA-RESTORE\original-eboot.bin */
        rc = bf_write_usb_file(LIT("\\DiskB\\AZERA-RESTORE\\original-eboot.bin"),
                               g_eboot_buf, AZERA_EBOOT_SLOT_BYTES);
        if (rc != BF_OK) {
            CloseHandle(disk);
            bf_log_line("[GOLDEN] FAIL: cannot write USB original-eboot.bin backup (aborting BEFORE touching EBOOT)");
            return rc;
        }

        /* Backup copy 2: moviNAND Golden Slot (sec 0x0900..0x0AFF) + full SHA-256 readback verify! */
        rc = bf_dmpw_write(disk, AZERA_SEC_GOLDEN_EBOOT, g_eboot_buf, AZERA_EBOOT_SLOT_BYTES);
        if (rc != BF_OK) {
            CloseHandle(disk);
            bf_log_line("[GOLDEN] FAIL: DMPW to Golden Slot 0x0900 failed");
            return BF_ERR_GOLDEN_BACKUP_FAIL;
        }
        rc = bf_dmpr_read(disk, AZERA_SEC_GOLDEN_EBOOT, g_xfer_b, BF_XFER_CHUNK);
        if (rc != BF_OK) {
            CloseHandle(disk);
            return BF_ERR_GOLDEN_BACKUP_FAIL;
        }
        /* Full 256 KiB SHA-256 read-back verification of Golden Slot */
        {
            Sha256Ctx vctx;
            U32 voff = 0u;
            BbdReq rreq;
            sha256_init(&vctx);
            bbd_init_dmpr(&rreq, AZERA_SEC_GOLDEN_EBOOT, g_xfer_b);
            if (bf_bbd_raw(disk, &rreq) != BF_OK) { CloseHandle(disk); return BF_ERR_GOLDEN_BACKUP_FAIL; }
            while (voff < AZERA_EBOOT_SLOT_BYTES) {
                bbd_xfer_read(&rreq, BF_XFER_CHUNK, g_xfer_b);
                if (bf_bbd_raw(disk, &rreq) != BF_OK) { CloseHandle(disk); return BF_ERR_GOLDEN_BACKUP_FAIL; }
                sha256_update(&vctx, g_xfer_b, BF_XFER_CHUNK);
                voff += BF_XFER_CHUNK;
            }
            sha256_final(&vctx, verify_sha);
        }
        if (!fl_bytes_eq(verify_sha, golden_sha, 32u)) {
            CloseHandle(disk);
            bf_log_line("[GOLDEN] FAIL: Golden Slot 0x0900 readback SHA-256 mismatch! EBOOT untouched.");
            return BF_ERR_GOLDEN_BACKUP_FAIL;
        }
        bf_log_line("[GOLDEN] PASS: Stock EBOOT backed up to USB + moviNAND 0x0900 & SHA-256 verified");
    }

    /* Step 3: Write & verify redundant A/B AZBC control sectors (0x0B00 + 0x0B08) BEFORE touching 0x0100 */
    if (!has_existing_azbc) {
        fl_zero(&azbc, (U32)sizeof(azbc));
        azbc.seq = 1u;
        azbc.boot_target = AZERA_TARGET_WINCE;
        azbc.fallback_target = AZERA_TARGET_GOLDEN_EBOOT;
        azbc.bootlimit = AZBC_DEFAULT_BOOTLIMIT;
        azbc.flags = AZBC_FLAG_GOLDEN_VALID | AZBC_FLAG_FALLBACK_WINCE | AZBC_FLAG_FALLBACK_GOLDEN;
        azbc.golden_eboot_bytes = AZERA_EBOOT_SLOT_BYTES;
        fl_copy(azbc.golden_eboot_sha256, golden_sha, 32u);
    } else {
        azbc.seq += 1u;
        azbc.bootcount = 0u;
        azbc.flags |= AZBC_FLAG_GOLDEN_VALID | AZBC_FLAG_FALLBACK_WINCE | AZBC_FLAG_FALLBACK_GOLDEN;
        if (!golden_already_ok) {
            azbc.golden_eboot_bytes = AZERA_EBOOT_SLOT_BYTES;
            fl_copy(azbc.golden_eboot_sha256, golden_sha, 32u);
        }
    }
    azbc.uboot_stage2_bytes = aligned_uboot;
    fl_copy(azbc.uboot_stage2_sha256, uboot_sha, 32u);

    rc = bf_azbc_store_verified(disk, &azbc);
    if (rc != BF_OK) {
        CloseHandle(disk);
        bf_log_line("[AZBC] FAIL: redundant AZBC write/verify failed! EBOOT untouched.");
        return rc;
    }
    bf_log_line("[AZBC] PASS: Primary (0x0B00) + Mirror (0x0B08) verified");

    /* Step 4: Write U-Boot to sec 0x0100 via BIPO + full DMPR SHA-256 readback */
    rc = bf_bipo_write_eboot(disk, g_uboot_buf, aligned_uboot);
    if (rc == BF_OK) {
        Sha256Ctx vctx;
        U32 voff = 0u;
        BbdReq rreq;
        sha256_init(&vctx);
        bbd_init_dmpr(&rreq, AZERA_SEC_EBOOT, g_xfer_b);
        rc = bf_bbd_raw(disk, &rreq);
        while (rc == BF_OK && voff < aligned_uboot) {
            U32 chunk = (aligned_uboot - voff > BF_XFER_CHUNK) ? BF_XFER_CHUNK : (aligned_uboot - voff);
            bbd_xfer_read(&rreq, chunk, g_xfer_b);
            rc = bf_bbd_raw(disk, &rreq);
            if (rc == BF_OK) sha256_update(&vctx, g_xfer_b, chunk);
            voff += chunk;
        }
        if (rc == BF_OK) {
            sha256_final(&vctx, verify_sha);
            if (fl_bytes_eq(verify_sha, uboot_sha, 32u)) {
                CloseHandle(disk);
                bf_log_line("[UBOOT] PASS: U-Boot flashed to sec 0x0100 & SHA-256 readback verified!");
                return BF_OK;
            }
        }
    }

    /* Step 5: AUTOMATIC ZERO-BRICK ROLLBACK on any BIPO write or readback mismatch! */
    bf_log_line("[ROLLBACK] EBOOT readback mismatch detected -> restoring Golden Stock EBOOT!");
    rc = bf_bipo_write_eboot(disk, g_eboot_buf, AZERA_EBOOT_MAX_BYTES);
    if (rc == BF_OK) {
        Sha256Ctx rctx;
        U32 roff = 0u;
        BbdReq rreq;
        U8 rb_expected[32], rb_actual[32];
        bf_sha256_buf(g_eboot_buf, AZERA_EBOOT_MAX_BYTES, rb_expected);
        sha256_init(&rctx);
        bbd_init_dmpr(&rreq, AZERA_SEC_EBOOT, g_xfer_b);
        rc = bf_bbd_raw(disk, &rreq);
        while (rc == BF_OK && roff < AZERA_EBOOT_MAX_BYTES) {
            U32 chunk = (AZERA_EBOOT_MAX_BYTES - roff > BF_XFER_CHUNK) ? BF_XFER_CHUNK : (AZERA_EBOOT_MAX_BYTES - roff);
            bbd_xfer_read(&rreq, chunk, g_xfer_b);
            rc = bf_bbd_raw(disk, &rreq);
            if (rc == BF_OK) sha256_update(&rctx, g_xfer_b, chunk);
            roff += chunk;
        }
        if (rc == BF_OK) {
            sha256_final(&rctx, rb_actual);
            if (fl_bytes_eq(rb_actual, rb_expected, 32u)) {
                CloseHandle(disk);
                bf_log_line("[ROLLBACK] PASS: Golden Stock EBOOT cleanly restored & verified!");
                return BF_ERR_UBOOT_VERIFY_ROLLBACK;
            }
        }
    }

    CloseHandle(disk);
    bf_log_line("[ROLLBACK] CRITICAL: rollback verification failed!");
    return BF_ERR_ROLLBACK_CRITICAL;
}

/* ---- Mode 2: /restore-eboot (Restore Verified Golden Stock EBOOT -> sec 0x0100) ---- */
static BootFlashErr run_restore_eboot(void) {
    H disk, hf;
    azera_azbc_t azbc;
    U8 actual_sha[32], expect_sha[32], rb_sha[32];
    int loaded = 0;
    BootFlashErr rc;

    bf_log_line("=== MODE: /restore-eboot (RESTORE GOLDEN STOCK EBOOT) ===");
    rc = bf_verify_movidisk();
    if (rc != BF_OK) return rc;

    disk = CreateFileW(LIT("DSK1:"), BF_GENERIC_READ | BF_GENERIC_WRITE,
                       BF_SHARE_RW, 0, BF_OPEN_EXISTING, 0, 0);
    if (disk == BF_BAD_HANDLE) return BF_ERR_DISK_OPEN;

    /* Prefer verified moviNAND Golden Slot (0x0900) */
    if (bf_azbc_load(disk, &azbc) && (azbc.flags & AZBC_FLAG_GOLDEN_VALID)) {
        if (bf_dmpr_read(disk, AZERA_SEC_GOLDEN_EBOOT, g_eboot_buf, AZERA_EBOOT_SLOT_BYTES) == BF_OK) {
            bf_sha256_buf(g_eboot_buf, AZERA_EBOOT_SLOT_BYTES, actual_sha);
            if (fl_bytes_eq(actual_sha, azbc.golden_eboot_sha256, 32u) &&
                bf_is_arm_branch(g_eboot_buf, AZERA_EBOOT_SLOT_BYTES)) {
                loaded = 1;
                bf_log_line("[RESTORE-EBOOT] Loaded Golden Stock EBOOT from moviNAND 0x0900 (SHA-256 verified)");
            }
        }
    }

    /* Fallback: USB \DiskB\AZERA-RESTORE\original-eboot.bin */
    if (!loaded) {
        hf = CreateFileW(LIT("\\DiskB\\AZERA-RESTORE\\original-eboot.bin"),
                         BF_GENERIC_READ, BF_SHARE_RW, 0, BF_OPEN_EXISTING, BF_ATTR_NORMAL, 0);
        if (hf != BF_BAD_HANDLE) {
            U32 sz = GetFileSize(hf, 0);
            if (sz >= 1024u && sz <= AZERA_EBOOT_SLOT_BYTES) {
                U32 off = 0u, got = 0u;
                fl_zero(g_eboot_buf, AZERA_EBOOT_SLOT_BYTES);
                while (off < sz) {
                    U32 n = (sz - off > BF_XFER_CHUNK) ? BF_XFER_CHUNK : (sz - off);
                    if (!ReadFile(hf, g_eboot_buf + off, n, &got, 0) || got != n) break;
                    off += n;
                }
                if (off == sz && bf_is_arm_branch(g_eboot_buf, sz)) {
                    loaded = 1;
                    bf_log_line("[RESTORE-EBOOT] Loaded stock EBOOT from USB original-eboot.bin");
                }
            }
            CloseHandle(hf);
        }
    }

    if (!loaded) {
        CloseHandle(disk);
        bf_log_line("[RESTORE-EBOOT] FAIL: no valid stock EBOOT backup found");
        return BF_ERR_RESTORE_NO_GOLDEN;
    }

    bf_sha256_buf(g_eboot_buf, AZERA_EBOOT_MAX_BYTES, expect_sha);
    rc = bf_bipo_write_eboot(disk, g_eboot_buf, AZERA_EBOOT_MAX_BYTES);
    if (rc != BF_OK) {
        CloseHandle(disk);
        return BF_ERR_RESTORE_VERIFY_FAIL;
    }

    /* Verify exact SHA-256 readback of sec 0x0100 */
    {
        Sha256Ctx vctx;
        U32 voff = 0u;
        BbdReq rreq;
        sha256_init(&vctx);
        bbd_init_dmpr(&rreq, AZERA_SEC_EBOOT, g_xfer_b);
        rc = bf_bbd_raw(disk, &rreq);
        while (rc == BF_OK && voff < AZERA_EBOOT_MAX_BYTES) {
            U32 chunk = (AZERA_EBOOT_MAX_BYTES - voff > BF_XFER_CHUNK) ? BF_XFER_CHUNK : (AZERA_EBOOT_MAX_BYTES - voff);
            bbd_xfer_read(&rreq, chunk, g_xfer_b);
            rc = bf_bbd_raw(disk, &rreq);
            if (rc == BF_OK) sha256_update(&vctx, g_xfer_b, chunk);
            voff += chunk;
        }
        sha256_final(&vctx, rb_sha);
    }
    CloseHandle(disk);

    if (rc != BF_OK || !fl_bytes_eq(rb_sha, expect_sha, 32u)) {
        bf_log_line("[RESTORE-EBOOT] FAIL: readback SHA-256 mismatch");
        return BF_ERR_RESTORE_VERIFY_FAIL;
    }
    bf_log_line("[RESTORE-EBOOT] PASS: Stock EBOOT restored to sec 0x0100 & verified!");
    return BF_OK;
}

/* ---- Mode 3: /flash-linux / /flash-linux-b <azera-linux-slot.bin> ---- */
static BootFlashErr run_flash_linux(const W *slot_path, int use_slot_b) {
    H hf, disk;
    U32 fsize, slot_sec, slot_max, got, rem, off;
    azera_azln_t hdr;
    Sha256Ctx file_sha, rb_sha;
    U8 expect_sha[32], actual_sha[32];
    U32 z_crc = 0xFFFFFFFFu, d_crc = 0xFFFFFFFFu;
    azera_azbc_t azbc;
    BootFlashErr rc;
    BbdReq req;

    slot_sec = use_slot_b ? AZERA_SEC_LINUX_SLOT_B : AZERA_SEC_LINUX_SLOT_A;
    slot_max = use_slot_b ? AZERA_LINUX_SLOT_B_BYTES : AZERA_LINUX_SLOT_A_BYTES;
    bf_log_line(use_slot_b ? "=== MODE: /flash-linux-b (SLOT B 0x18000) ==="
                           : "=== MODE: /flash-linux (SLOT A 0x10000) ===");

    rc = bf_verify_movidisk();
    if (rc != BF_OK) return rc;

    hf = CreateFileW(slot_path, BF_GENERIC_READ, BF_SHARE_RW, 0, BF_OPEN_EXISTING, BF_ATTR_NORMAL, 0);
    if (hf == BF_BAD_HANDLE) return BF_ERR_LINUX_OPEN;
    fsize = GetFileSize(hf, 0);
    if (fsize < 1024u || fsize > slot_max || (fsize & 511u) != 0u) {
        CloseHandle(hf);
        return BF_ERR_LINUX_INVALID;
    }

    got = 0u;
    if (!ReadFile(hf, &hdr, 512u, &got, 0) || got != 512u) {
        CloseHandle(hf);
        return BF_ERR_LINUX_INVALID;
    }
    if (hdr.magic != AZLN_MAGIC || hdr.magic_tail != ~AZLN_MAGIC || hdr.version != AZLN_VERSION) {
        CloseHandle(hf);
        bf_log_line("[LINUX] FAIL: bad AZLN header magic");
        return BF_ERR_LINUX_INVALID;
    }
    if ((crc32_update(0xFFFFFFFFu, (const U8 *)&hdr, 0x1F8u) ^ 0xFFFFFFFFu) != hdr.header_crc32) {
        CloseHandle(hf);
        bf_log_line("[LINUX] FAIL: bad AZLN header CRC32");
        return BF_ERR_LINUX_INVALID;
    }
    if (hdr.zimage_offset != 512u || hdr.zimage_size < 0x30u || hdr.dtb_size < 40u ||
        hdr.zimage_offset + hdr.zimage_size > hdr.dtb_offset ||
        hdr.dtb_offset + hdr.dtb_size > fsize) {
        CloseHandle(hf);
        bf_log_line("[LINUX] FAIL: invalid AZLN offsets/sizes");
        return BF_ERR_LINUX_INVALID;
    }

    /* Offline pass: verify zImage magic + CRC32 and DTB magic + CRC32 BEFORE opening DSK1: */
    sha256_init(&file_sha);
    sha256_update(&file_sha, (const U8 *)&hdr, 512u);
    off = 512u;
    while (off < fsize) {
        U32 n = (fsize - off > BF_XFER_CHUNK) ? BF_XFER_CHUNK : (fsize - off);
        got = 0u;
        if (!ReadFile(hf, g_xfer_a, n, &got, 0) || got != n) {
            CloseHandle(hf);
            return BF_ERR_LINUX_INVALID;
        }
        sha256_update(&file_sha, g_xfer_a, n);
        /* Check zImage magic @ zimage_offset + 0x24 */
        if (off == hdr.zimage_offset && rd_le32(g_xfer_a + 0x24u) != 0x016F2818u) {
            CloseHandle(hf);
            bf_log_line("[LINUX] FAIL: bad ARM zImage magic (expected 0x016F2818)");
            return BF_ERR_LINUX_INVALID;
        }
        /* Accumulate zImage CRC32 */
        if (off < hdr.zimage_offset + hdr.zimage_size) {
            U32 z_rem = (hdr.zimage_offset + hdr.zimage_size) - off;
            U32 z_n = (z_rem < n) ? z_rem : n;
            z_crc = crc32_update(z_crc, g_xfer_a, z_n);
        }
        /* Check DTB magic & accumulate DTB CRC32 */
        if (off + n > hdr.dtb_offset && off < hdr.dtb_offset + hdr.dtb_size) {
            U32 d_start = (off < hdr.dtb_offset) ? (hdr.dtb_offset - off) : 0u;
            U32 d_abs = off + d_start;
            U32 d_rem = (hdr.dtb_offset + hdr.dtb_size) - d_abs;
            U32 d_avail = n - d_start;
            U32 d_n = (d_rem < d_avail) ? d_rem : d_avail;
            if (d_abs == hdr.dtb_offset && rd_be32(g_xfer_a + d_start) != 0xD00DFEEDu) {
                CloseHandle(hf);
                bf_log_line("[LINUX] FAIL: bad FDT magic (expected 0xD00DFEED)");
                return BF_ERR_LINUX_INVALID;
            }
            d_crc = crc32_update(d_crc, g_xfer_a + d_start, d_n);
        }
        off += n;
    }
    sha256_final(&file_sha, expect_sha);
    if ((z_crc ^ 0xFFFFFFFFu) != hdr.zimage_crc32 || (d_crc ^ 0xFFFFFFFFu) != hdr.dtb_crc32) {
        CloseHandle(hf);
        bf_log_line("[LINUX] FAIL: zImage or DTB CRC32 mismatch");
        return BF_ERR_LINUX_INVALID;
    }
    bf_log_line("[LINUX] PASS: offline AZLN/zImage/DTB CRC32 + magic verified");

    /* Stream write to moviNAND via allowlisted DMPW */
    disk = CreateFileW(LIT("DSK1:"), BF_GENERIC_READ | BF_GENERIC_WRITE,
                       BF_SHARE_RW, 0, BF_OPEN_EXISTING, 0, 0);
    if (disk == BF_BAD_HANDLE) { CloseHandle(hf); return BF_ERR_DISK_OPEN; }

    if (!bf_dmpw_range_allowed(slot_sec, fsize >> 9)) {
        CloseHandle(disk); CloseHandle(hf);
        return BF_ERR_FORBIDDEN_SECTOR;
    }

    (void)SetFilePointer(hf, 0, 0, 0u /* FILE_BEGIN */);
    fl_zero(&req, (U32)sizeof(req));
    req.mode = 1u; req.op = 2u;
    req.tag[0] = 'D'; req.tag[1] = 'M'; req.tag[2] = 'P'; req.tag[3] = 'W';
    req.flags10 = 0x08u; req.start_sector = slot_sec; req.length = fsize;
    req.flags1c = 0x10u; req.buf_ptr = (U32)(uintptr_t)g_xfer_a;
    rc = bf_bbd_raw(disk, &req);

    rem = fsize;
    while (rc == BF_OK && rem > 0u) {
        U32 n = (rem > BF_XFER_CHUNK) ? BF_XFER_CHUNK : rem;
        got = 0u;
        if (!ReadFile(hf, g_xfer_a, n, &got, 0) || got != n) { rc = BF_ERR_IO; break; }
        req.op = 3u; req.length = n; req.buf_ptr = (U32)(uintptr_t)g_xfer_a;
        rc = bf_bbd_raw(disk, &req);
        rem -= n;
    }
    CloseHandle(hf);

    /* Read-back full SHA-256 verification */
    if (rc == BF_OK) {
        sha256_init(&rb_sha);
        bbd_init_dmpr(&req, slot_sec, g_xfer_b);
        rc = bf_bbd_raw(disk, &req);
        rem = fsize;
        while (rc == BF_OK && rem > 0u) {
            U32 n = (rem > BF_XFER_CHUNK) ? BF_XFER_CHUNK : rem;
            bbd_xfer_read(&req, n, g_xfer_b);
            rc = bf_bbd_raw(disk, &req);
            if (rc == BF_OK) sha256_update(&rb_sha, g_xfer_b, n);
            rem -= n;
        }
        if (rc == BF_OK) {
            sha256_final(&rb_sha, actual_sha);
            if (!fl_bytes_eq(actual_sha, expect_sha, 32u)) rc = BF_ERR_LINUX_VERIFY_FAIL;
        }
    }
    if (rc != BF_OK) {
        CloseHandle(disk);
        bf_log_line("[LINUX] FAIL: moviNAND readback SHA-256 mismatch");
        return BF_ERR_LINUX_VERIFY_FAIL;
    }

    /* Update AZBC slot-valid flag */
    if (!bf_azbc_load(disk, &azbc)) {
        fl_zero(&azbc, (U32)sizeof(azbc));
        azbc.boot_target = AZERA_TARGET_WINCE;
        azbc.fallback_target = AZERA_TARGET_GOLDEN_EBOOT;
        azbc.bootlimit = AZBC_DEFAULT_BOOTLIMIT;
    }
    azbc.seq += 1u;
    azbc.flags |= (use_slot_b ? AZBC_FLAG_LINUX_B_VALID : AZBC_FLAG_LINUX_A_VALID);
    rc = bf_azbc_store_verified(disk, &azbc);
    CloseHandle(disk);
    if (rc == BF_OK) bf_log_line("[LINUX] PASS: Linux slot flashed & verified!");
    return rc;
}

/* ---- Mode 4: /set-boot-* (Atomic Boot Target Switcher) ---- */
static BootFlashErr run_set_boot(U32 target) {
    H disk;
    azera_azbc_t azbc;
    BootFlashErr rc;

    bf_log_raw("=== MODE: /set-boot target="); bf_log_hex32(target); bf_log_line(" ===");
    rc = bf_verify_movidisk();
    if (rc != BF_OK) return rc;

    disk = CreateFileW(LIT("DSK1:"), BF_GENERIC_READ | BF_GENERIC_WRITE,
                       BF_SHARE_RW, 0, BF_OPEN_EXISTING, 0, 0);
    if (disk == BF_BAD_HANDLE) return BF_ERR_DISK_OPEN;

    if (!bf_azbc_load(disk, &azbc)) {
        fl_zero(&azbc, (U32)sizeof(azbc));
        azbc.fallback_target = AZERA_TARGET_WINCE;
        azbc.bootlimit = AZBC_DEFAULT_BOOTLIMIT;
        azbc.flags = AZBC_FLAG_FALLBACK_WINCE;
    }
    azbc.seq += 1u;
    azbc.boot_target = target;
    azbc.bootcount = 0u;
    rc = bf_azbc_store_verified(disk, &azbc);
    CloseHandle(disk);
    if (rc == BF_OK) bf_log_line("[SET-BOOT] PASS: AZBC Primary + Mirror updated");
    return rc;
}

/* ---- Mode 5: /status (Read-Only Telemetry) ---- */
static BootFlashErr run_status(void) {
    H disk;
    azera_azbc_t azbc;
    BootFlashErr rc = bf_verify_movidisk();
    if (rc != BF_OK) return rc;

    disk = CreateFileW(LIT("DSK1:"), BF_GENERIC_READ, BF_SHARE_RW, 0, BF_OPEN_EXISTING, 0, 0);
    if (disk == BF_BAD_HANDLE) return BF_ERR_DISK_OPEN;
    if (bf_azbc_load(disk, &azbc)) {
        bf_log_raw("[STATUS] AZBC valid seq="); bf_log_hex32(azbc.seq);
        bf_log_raw(" target="); bf_log_hex32(azbc.boot_target);
        bf_log_raw(" bootcount="); bf_log_hex32(azbc.bootcount);
        bf_log_raw(" flags="); bf_log_hex32(azbc.flags); bf_log_line("");
    } else {
        bf_log_line("[STATUS] AZBC not initialized (stock EBOOT layout)");
    }
    CloseHandle(disk);
    return BF_OK;
}

/* ---- Entry Point & CLI Dispatch ---- */
enum {
    BMODE_STATUS = 0,
    BMODE_FLASH_UBOOT = 1,
    BMODE_RESTORE_EBOOT = 2,
    BMODE_FLASH_LINUX_A = 3,
    BMODE_FLASH_LINUX_B = 4,
    BMODE_SET_WINCE = 5,
    BMODE_SET_LINUX_A = 6,
    BMODE_SET_LINUX_B = 7,
    BMODE_SET_EBOOT = 8
};

static U32 bf_parse_path(const W *cmd, U32 pos, W *dst, U32 cap) {
    U32 k = 0u;
    if (cmd[pos] == (W)'=') pos++;
    else while (cmd[pos] == (W)' ' || cmd[pos] == (W)'\t') pos++;
    if (cmd[pos] == (W)'"') {
        pos++;
        while (cmd[pos] && cmd[pos] != (W)'"' && k + 1u < cap) dst[k++] = cmd[pos++];
        if (cmd[pos] == (W)'"') pos++;
    } else {
        while (cmd[pos] && cmd[pos] != (W)' ' && cmd[pos] != (W)'\t' && k + 1u < cap) dst[k++] = cmd[pos++];
    }
    dst[k] = 0;
    return pos;
}

void AzeraBootFlasherEntry(H hInst, H hPrev, const W *lpCmdLine, int nCmdShow) {
    const W *cmd;
    int mode = BMODE_STATUS;
    U32 i = 0u;
    BootFlashErr rc;
    (void)hInst; (void)hPrev; (void)nCmdShow;

    crc32_init_table();
    bf_log_open();
    bf_log_line("------------------------------------------------------------");
    bf_log_line("AzeraBootFlasher v1.2 (Zero-Brick EBOOT->U-Boot & Linux Slot Utility)");

    g_arg_path[0] = 0;
    cmd = (lpCmdLine && lpCmdLine[0]) ? lpCmdLine : GetCommandLineW();
    while (cmd && cmd[i]) {
        while (cmd[i] == (W)' ' || cmd[i] == (W)'\t') i++;
        if (!cmd[i]) break;
        if (cmd[i] == (W)'/' || cmd[i] == (W)'-') {
            const W *tok = &cmd[i + 1u];
            if (bf_wmatch_ci(tok, "flash-uboot")) {
                mode = BMODE_FLASH_UBOOT;
                i = bf_parse_path(cmd, i + 12u, g_arg_path, 260u);
                continue;
            } else if (bf_wmatch_ci(tok, "restore-eboot")) {
                mode = BMODE_RESTORE_EBOOT;
            } else if (bf_wmatch_ci(tok, "flash-linux-b")) {
                mode = BMODE_FLASH_LINUX_B;
                i = bf_parse_path(cmd, i + 14u, g_arg_path, 260u);
                continue;
            } else if (bf_wmatch_ci(tok, "flash-linux")) {
                mode = BMODE_FLASH_LINUX_A;
                i = bf_parse_path(cmd, i + 12u, g_arg_path, 260u);
                continue;
            } else if (bf_wmatch_ci(tok, "set-boot-wince")) {
                mode = BMODE_SET_WINCE;
            } else if (bf_wmatch_ci(tok, "set-boot-linux-b")) {
                mode = BMODE_SET_LINUX_B;
            } else if (bf_wmatch_ci(tok, "set-boot-linux")) {
                mode = BMODE_SET_LINUX_A;
            } else if (bf_wmatch_ci(tok, "set-boot-eboot")) {
                mode = BMODE_SET_EBOOT;
            } else if (bf_wmatch_ci(tok, "status")) {
                mode = BMODE_STATUS;
            }
        }
        while (cmd[i] && cmd[i] != (W)' ' && cmd[i] != (W)'\t') i++;
    }

    if (mode == BMODE_FLASH_UBOOT) {
        if (!g_arg_path[0]) bf_wcopy(g_arg_path, LIT("\\DiskB\\AZERA-UBOOT\\azera-uboot-eboot.bin"), 260u);
        rc = run_flash_uboot(g_arg_path);
    } else if (mode == BMODE_RESTORE_EBOOT) {
        rc = run_restore_eboot();
    } else if (mode == BMODE_FLASH_LINUX_A) {
        if (!g_arg_path[0]) bf_wcopy(g_arg_path, LIT("\\DiskB\\AZERA-LINUX\\azera-linux-slot.bin"), 260u);
        rc = run_flash_linux(g_arg_path, 0);
    } else if (mode == BMODE_FLASH_LINUX_B) {
        if (!g_arg_path[0]) bf_wcopy(g_arg_path, LIT("\\DiskB\\AZERA-LINUX\\azera-linux-slot.bin"), 260u);
        rc = run_flash_linux(g_arg_path, 1);
    } else if (mode == BMODE_SET_WINCE) {
        rc = run_set_boot(AZERA_TARGET_WINCE);
    } else if (mode == BMODE_SET_LINUX_A) {
        rc = run_set_boot(AZERA_TARGET_LINUX_A);
    } else if (mode == BMODE_SET_LINUX_B) {
        rc = run_set_boot(AZERA_TARGET_LINUX_B);
    } else if (mode == BMODE_SET_EBOOT) {
        rc = run_set_boot(AZERA_TARGET_GOLDEN_EBOOT);
    } else {
        rc = run_status();
    }

    bf_log_raw("[EXIT] rc="); bf_log_hex32((U32)rc); bf_log_line("");
    bf_log_close();
    ExitThread((U32)rc);
}
