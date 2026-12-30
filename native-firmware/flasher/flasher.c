/* AzeraFlasher.exe — Brick-Resistant Native ARM WinCE 6.0 Firmware Flasher
 * & Stock-Restore Utility for 2013 Hyundai Azera HG (TI OMAP3530).
 *
 * Replaces the buggy factory Gen20_update_ver7.exe (which has the confirmed
 * inverted memcmp B000FF check).
 *
 * Modes:
 *   /verify                   Dry-run package validation + read-only DMPR probe (0 writes)
 *   /verify-sig <bundle.azfw> Offline Ed25519 signature + payload validation (0 disk opens, 0 writes)
 *   /flash                    Gated custom flash: KERN -> DMPR verify -> CONF -> DMPR verify (+ optional LOGO)
 *   /flash-bundle <b.azfw>    Ed25519-verified .azfw flash (verifies sig BEFORE opening DSK1:)
 *   /restore                  Stock restore from \DiskB\AZERA-RESTORE\original-{config.bin,os.nb0}
 *   /backup                   Read-only double-read DMPR stock backup to \DiskB\AZERA-RESTORE\
 *   /dir <path>               Override package folder (default: \DiskB\AZERA-FLASH)
 *   (no flags)                WinCE touchscreen GUI with big buttons & confirmation dialogs
 */
#include "flasher_core.h"
#include "ed25519_verify.h"
#include "azfw_pubkey.h"

#define BAD_HANDLE ((H)0xFFFFFFFFu)
#define EXPORT     __attribute__((used))
#define LIT(s)     ((const W *)L##s)

/* ---- WinCE coredll.dll Imports (100% verified against coredll-exports.json) ---- */
extern H    CreateFileW(const W*, U32, U32, void*, U32, U32, H);
extern int  ReadFile(H, void*, U32, U32*, void*);
extern int  WriteFile(H, const void*, U32, U32*, void*);
extern int  CloseHandle(H);
extern int  FlushFileBuffers(H);
extern U32  SetFilePointer(H, int, int*, U32);
extern U32  GetFileSize(H, U32*);
extern U32  GetFileAttributesW(const W*);
extern int  CreateDirectoryW(const W*, void*);
extern int  DeviceIoControl(H, U32, void*, U32, void*, U32, U32*, void*);
extern U32  GetLastError(void);
extern H    GetModuleHandleW(const W*);
extern const W *GetCommandLineW(void);
extern int  MessageBoxW(H, const W*, const W*, U32);
extern void ExitThread(U32);

typedef struct {
    U32   style;
    void *proc;
    int   cls;
    int   win;
    H     instance;
    H     icon;
    H     cursor;
    H     brush;
    const W *menu;
    const W *name;
} WNDCLASSW_CE;

typedef struct {
    H   hwnd;
    U32 msg;
    U32 wp;
    U32 lp;
    U32 time;
    int x;
    int y;
} MSG_CE;

extern U32  RegisterClassW(const WNDCLASSW_CE*);
extern H    CreateWindowExW(U32, const W*, const W*, U32, int, int, int, int, H, H, H, void*);
extern int  DefWindowProcW(H, U32, U32, U32);
extern int  ShowWindow(H, int);
extern int  DestroyWindow(H);
extern int  SetWindowTextW(H, const W*);
extern int  GetMessageW(MSG_CE*, H, U32, U32);
extern int  PeekMessageW(MSG_CE*, H, U32, U32, U32);
extern int  TranslateMessage(const MSG_CE*);
extern int  DispatchMessageW(const MSG_CE*);
extern void PostQuitMessage(int);
extern int  EnableWindow(H, int);

/* ---- Freestanding Compiler Runtime Helpers ---- */
void *memset(void *p, int c, U32 n) {
    U8 *q = (U8 *)p;
    while (n--) *q++ = (U8)c;
    return p;
}

void *memcpy(void *dst, const void *src, U32 n) {
    U8 *d = (U8 *)dst;
    const U8 *s = (const U8 *)src;
    while (n--) *d++ = *s++;
    return dst;
}

int memcmp(const void *a, const void *b, U32 n) {
    const U8 *p = (const U8 *)a;
    const U8 *q = (const U8 *)b;
    while (n--) {
        if (*p != *q) return (int)*p - (int)*q;
        p++; q++;
    }
    return 0;
}

/* ---- Constants & Static Aligned Buffers ---- */
#define GENERIC_READ_CE    0x80000000u
#define GENERIC_WRITE_CE   0x40000000u
#define FILE_SHARE_RW_CE   0x00000003u
#define CREATE_ALWAYS_CE   2u
#define OPEN_EXISTING_CE   3u
#define OPEN_ALWAYS_CE     4u
#define FILE_ATTR_NORMAL   0x00000080u
#define FILE_FLAG_WTHRU    0x80000080u
#define FILE_BEGIN_CE      0u
#define FILE_END_CE        2u
#define INVALID_ATTR_CE    0xFFFFFFFFu

#define MB_OK_CE           0x00000000u
#define MB_YESNO_CE        0x00000004u
#define MB_ICONWARN_CE     0x00000030u
#define IDYES_CE           6

#define ID_BTN_VERIFY      101u
#define ID_BTN_BACKUP      102u
#define ID_BTN_FLASH       103u
#define ID_BTN_RESTORE     104u
#define ID_BTN_EXIT        105u

static U8 g_xfer_buf[AZ_KERN_XFER_CHUNK] __attribute__((aligned(32)));
static U8 g_read_buf[AZ_KERN_XFER_CHUNK] __attribute__((aligned(32)));
static U8 g_cfg_buf[AZ_SECTOR_SIZE]      __attribute__((aligned(32)));
static U8 g_cur_cfg[AZ_SECTOR_SIZE]      __attribute__((aligned(32)));
static U8 g_cur_cfg2[AZ_SECTOR_SIZE]     __attribute__((aligned(32)));
static U8 g_bk_cfg_buf[AZ_SECTOR_SIZE]   __attribute__((aligned(32)));

static H   g_logh      = BAD_HANDLE;
static H   g_main_win  = 0;
static H   g_stat_win  = 0;
static H   g_btn_win[5];
static int g_gui_mode  = 0;
static int g_busy      = 0;
static W   g_pkg_dir[260];
static W   g_bundle_path[260];

/* ---- Wide String & Formatting Helpers ---- */
static U32 wlen(const W *s) {
    U32 n = 0;
    while (s[n]) n++;
    return n;
}

static void wcopy(W *dst, const W *src, U32 cap) {
    U32 i = 0;
    if (!cap) return;
    while (src[i] && i + 1u < cap) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

static int wjoin(W *out, U32 cap, const W *dir, const W *leaf) {
    U32 nd = wlen(dir), nl = wlen(leaf), i, p = 0;
    int need_slash = (nd > 0 && dir[nd - 1u] != (W)'\\') ? 1 : 0;
    if (nd + (U32)need_slash + nl + 1u > cap) return 0;
    for (i = 0; i < nd; i++) out[p++] = dir[i];
    if (need_slash) out[p++] = (W)'\\';
    for (i = 0; i <= nl; i++) out[p++] = leaf[i];
    return 1;
}

static W wlower(W c) {
    return (c >= (W)'A' && c <= (W)'Z') ? (W)(c + 32u) : c;
}

static int wmatch_ci(const W *s, const char *tok) {
    U32 i = 0;
    while (tok[i]) {
        if (wlower(s[i]) != (W)tok[i]) return 0;
        i++;
    }
    return (s[i] == 0 || s[i] == (W)' ' || s[i] == (W)'\t' || s[i] == (W)'=');
}

/* ---- Persistent ASCII Log (\DiskB\AzeraFlasher.log) ---- */
static void log_open(void) {
    g_logh = CreateFileW(LIT("\\DiskB\\AzeraFlasher.log"),
                         GENERIC_WRITE_CE, FILE_SHARE_RW_CE, 0,
                         OPEN_ALWAYS_CE, FILE_FLAG_WTHRU, 0);
    if (g_logh != BAD_HANDLE) {
        SetFilePointer(g_logh, 0, 0, FILE_END_CE);
    }
}

static void log_close(void) {
    if (g_logh != BAD_HANDLE) {
        FlushFileBuffers(g_logh);
        CloseHandle(g_logh);
        g_logh = BAD_HANDLE;
    }
}

static void log_raw(const char *s) {
    U32 n = 0, written = 0;
    if (g_logh == BAD_HANDLE) return;
    while (s[n]) n++;
    if (n) WriteFile(g_logh, s, n, &written, 0);
}

static void log_wstr(const W *ws) {
    char tmp[64];
    U32 i = 0, k = 0;
    if (g_logh == BAD_HANDLE) return;
    while (ws[i]) {
        W c = ws[i++];
        tmp[k++] = (c >= 32u && c < 127u) ? (char)c : '?';
        if (k == sizeof(tmp) - 1u) {
            tmp[k] = 0;
            log_raw(tmp);
            k = 0;
        }
    }
    if (k) { tmp[k] = 0; log_raw(tmp); }
}

static void log_hex32(U32 v) {
    static const char d[16] = "0123456789ABCDEF";
    char buf[11];
    U32 i;
    buf[0] = '0'; buf[1] = 'x';
    for (i = 0; i < 8u; i++) {
        buf[2u + i] = d[(v >> (28u - i * 4u)) & 0xFu];
    }
    buf[10] = 0;
    log_raw(buf);
}

static void log_sha256(const U8 sha[32]) {
    static const char d[16] = "0123456789abcdef";
    char buf[65];
    U32 i;
    for (i = 0; i < 32u; i++) {
        buf[i * 2u]      = d[(sha[i] >> 4) & 0xFu];
        buf[i * 2u + 1u] = d[sha[i] & 0xFu];
    }
    buf[64] = 0;
    log_raw(buf);
}

static void log_nl(void) {
    log_raw("\r\n");
    if (g_logh != BAD_HANDLE) FlushFileBuffers(g_logh);
}

static void log_line(const char *s) {
    log_raw(s);
    log_nl();
}

static void ui_status(const W *text) {
    MSG_CE m;
    if (!g_gui_mode || !g_stat_win) return;
    SetWindowTextW(g_stat_win, text);
    while (PeekMessageW(&m, 0, 0, 0, 1u)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
}

/* ---- Gate 1: \Windows\moviDisk.dll Exact Size + SHA-256 Verification ---- */
static FlashErr verify_movidisk_driver(void) {
    H h;
    Sha256Ctx ctx;
    U8 sha[32];
    U32 total = 0, got = 0;

    h = CreateFileW(LIT("\\Windows\\moviDisk.dll"),
                    GENERIC_READ_CE, FILE_SHARE_RW_CE, 0,
                    OPEN_EXISTING_CE, FILE_ATTR_NORMAL, 0);
    if (h == BAD_HANDLE) {
        log_raw("[GATE1] FAIL: cannot open \\Windows\\moviDisk.dll err=");
        log_hex32(GetLastError()); log_nl();
        return FL_ERR_DRIVER_OPEN;
    }

    sha256_init(&ctx);
    for (;;) {
        got = 0;
        if (!ReadFile(h, g_xfer_buf, sizeof(g_xfer_buf), &got, 0)) {
            CloseHandle(h);
            log_line("[GATE1] FAIL: ReadFile on \\Windows\\moviDisk.dll failed");
            return FL_ERR_DRIVER_OPEN;
        }
        if (got == 0u) break;
        sha256_update(&ctx, g_xfer_buf, got);
        total += got;
        if (total > AZ_EXPECTED_MOVIDISK_SIZE + 1024u) break;
    }
    CloseHandle(h);
    sha256_final(&ctx, sha);

    log_raw("[GATE1] moviDisk.dll size="); log_hex32(total);
    log_raw(" sha256="); log_sha256(sha); log_nl();

    if (total != AZ_EXPECTED_MOVIDISK_SIZE ||
        !fl_bytes_eq(sha, AZ_EXPECTED_MOVIDISK_SHA256, 32u)) {
        log_line("[GATE1] REFUSED: moviDisk.dll does NOT match verified car driver!");
        return FL_ERR_DRIVER_MISMATCH;
    }
    log_line("[GATE1] PASS: moviDisk.dll exact size & SHA-256 verified.");
    return FL_OK;
}

/* ---- IOCTL 0xBBD Safe Dispatcher ---- */
static FlashErr bbd_call(H disk, BbdReq *req) {
    U32 out_status = AZ_BBD_STATUS_SENTINEL;
    U32 returned = 0;

    /* Hard compile+runtime invariant: NEVER allow DMPW, BIPO, or BRAW */
    if (!bbd_is_allowed_tag(req->tag)) {
        log_line("[BBD] REFUSED: forbidden IOCTL 0xBBD tag!");
        return FL_ERR_FORBIDDEN_TAG;
    }

    /* NOTE: Verified from moviDisk.dll DSK_IOControl (0x1000ed94..0x1000eca4):
     * DSK_IOControl always returns FALSE (0) for 0xBBD and writes 0 to *pOutBuf.
     * Pre-seeding out_status with 0xDEADBEEF guarantees the handler executed.
     */
    (void)DeviceIoControl(disk, AZ_IOCTL_BBD,
                          req, (U32)sizeof(BbdReq),
                          &out_status, 4u, &returned, 0);
    if (out_status != 0u) {
        log_raw("[BBD] FAIL op="); log_hex32(req->op);
        log_raw(" out_status="); log_hex32(out_status);
        log_raw(" gle="); log_hex32(GetLastError()); log_nl();
        return FL_ERR_DMPR_IO;
    }
    return FL_OK;
}

static FlashErr dmpr_read_one_sector(H disk, U32 sector, U8 dest[AZ_SECTOR_SIZE], U8 fill) {
    BbdReq req;
    FlashErr rc;

    memset(dest, fill, AZ_SECTOR_SIZE);
    bbd_init_dmpr(&req, sector, dest);
    rc = bbd_call(disk, &req);
    if (rc != FL_OK) return rc;

    bbd_xfer_read(&req, AZ_SECTOR_SIZE, dest);
    return bbd_call(disk, &req);
}

static FlashErr dmpr_probe_current(H disk, U8 cfg_out[AZ_SECTOR_SIZE]) {
    FlashErr rc;
    GfcbInfo cur;

    rc = dmpr_read_one_sector(disk, AZ_SEC_CONF, cfg_out, 0xA5);
    if (rc != FL_OK) return rc;
    rc = dmpr_read_one_sector(disk, AZ_SEC_CONF, g_cur_cfg2, 0x5A);
    if (rc != FL_OK) return rc;

    if (!fl_bytes_eq(cfg_out, g_cur_cfg2, AZ_SECTOR_SIZE)) {
        log_line("[PROBE] FAIL: double-read mismatch on CONF sector 0xBFF!");
        return FL_ERR_DMPR_UNSTABLE;
    }

    rc = gfcb_validate(cfg_out, &cur);
    log_raw("[PROBE] Current CONF(0xBFF) magic="); log_hex32(cur.magic);
    log_raw(" start="); log_hex32(cur.image_start);
    log_raw(" span="); log_hex32(cur.span);
    log_raw(" entry="); log_hex32(cur.entry);
    log_raw(" valid="); log_hex32((U32)(rc == FL_OK)); log_nl();

    /* Probe first sector of KERN (0xC00) to confirm DMPR access */
    rc = dmpr_read_one_sector(disk, AZ_SEC_KERN_START, g_cur_cfg2, 0xA5);
    if (rc != FL_OK) return rc;
    log_raw("[PROBE] Current KERN(0xC00) +0x40="); log_hex32(rd_le32(g_cur_cfg2 + 0x40u));
    log_raw(" +0x44="); log_hex32(rd_le32(g_cur_cfg2 + 0x44u));
    log_raw(" +0x48="); log_hex32(rd_le32(g_cur_cfg2 + 0x48u)); log_nl();
    return FL_OK;
}

/* ---- Gate 2: Full Offline Package Validator ---- */
typedef struct {
    W        cfg_path[260];
    W        os_path[260];
    W        logo_path[260];
    U8      *cfg_bytes;
    GfcbInfo gfcb;
    U32      cfg_crc32;
    U8       cfg_sha256[32];
    U32      os_offset;
    U32      os_size;
    U32      os_crc32;
    U8       os_sha256[32];
    int      has_logo;
    U32      logo_offset;
    U32      logo_size;
    U32      logo_crc32;
} FlashPackage;

static FlashErr read_exact_file(const W *path, U8 *dst, U32 expected_len) {
    H h;
    U32 sz, got = 0, total = 0;

    h = CreateFileW(path, GENERIC_READ_CE, FILE_SHARE_RW_CE, 0,
                    OPEN_EXISTING_CE, FILE_ATTR_NORMAL, 0);
    if (h == BAD_HANDLE) return FL_ERR_CFG_OPEN;
    sz = GetFileSize(h, 0);
    if (sz != expected_len) {
        CloseHandle(h);
        return FL_ERR_CFG_SIZE;
    }
    while (total < expected_len) {
        got = 0;
        if (!ReadFile(h, dst + total, expected_len - total, &got, 0) || got == 0u) {
            CloseHandle(h);
            return FL_ERR_CFG_SIZE;
        }
        total += got;
    }
    CloseHandle(h);
    return FL_OK;
}

static FlashErr validate_package(const W *dir,
                                 const W *cfg_name,
                                 const W *os_name,
                                 const W *logo_name,
                                 U8 cfg_storage[AZ_SECTOR_SIZE],
                                 FlashPackage *pkg) {
    H h;
    FlashErr rc;
    Sha256Ctx sctx;
    OsSumState sum_st;
    U32 calc_sums[3];
    U32 sz, remaining, to_read, got, crc;
    U8 hdr[0x80];

    fl_zero(pkg, (U32)sizeof(*pkg));
    pkg->cfg_bytes = cfg_storage;
    if (!wjoin(pkg->cfg_path, 260u, dir, cfg_name)) return FL_ERR_CFG_OPEN;
    if (!wjoin(pkg->os_path, 260u, dir, os_name))   return FL_ERR_OS_OPEN;
    if (logo_name && !wjoin(pkg->logo_path, 260u, dir, logo_name)) return FL_ERR_LOGO_OPEN;

    /* 1. Validate 512-byte GFCB config */
    rc = read_exact_file(pkg->cfg_path, cfg_storage, AZ_SECTOR_SIZE);
    if (rc != FL_OK) {
        log_raw("[PKG] FAIL config open/size path="); log_wstr(pkg->cfg_path);
        log_raw(" rc="); log_hex32((U32)rc); log_nl();
        return rc;
    }
    rc = gfcb_validate(cfg_storage, &pkg->gfcb);
    if (rc != FL_OK) {
        log_raw("[PKG] FAIL GFCB invalid rc="); log_hex32((U32)rc);
        log_raw(" magic="); log_hex32(pkg->gfcb.magic);
        log_raw(" start="); log_hex32(pkg->gfcb.image_start);
        log_raw(" span="); log_hex32(pkg->gfcb.span);
        log_raw(" entry="); log_hex32(pkg->gfcb.entry); log_nl();
        return rc;
    }
    pkg->cfg_crc32 = crc32_update(0xFFFFFFFFu, cfg_storage, AZ_SECTOR_SIZE) ^ 0xFFFFFFFFu;
    sha256_init(&sctx);
    sha256_update(&sctx, cfg_storage, AZ_SECTOR_SIZE);
    sha256_final(&sctx, pkg->cfg_sha256);

    /* 2. Validate OS image size, ECEC, ROMHDR, and 3-chunk 10M-byte word sums */
    h = CreateFileW(pkg->os_path, GENERIC_READ_CE, FILE_SHARE_RW_CE, 0,
                    OPEN_EXISTING_CE, FILE_ATTR_NORMAL, 0);
    if (h == BAD_HANDLE) {
        log_raw("[PKG] FAIL OS open path="); log_wstr(pkg->os_path); log_nl();
        return FL_ERR_OS_OPEN;
    }
    sz = GetFileSize(h, 0);
    if (sz == INVALID_ATTR_CE || sz != pkg->gfcb.span || sz == 0u || sz > AZ_MAX_OS_SPAN) {
        CloseHandle(h);
        log_raw("[PKG] FAIL OS size="); log_hex32(sz);
        log_raw(" expected_span="); log_hex32(pkg->gfcb.span); log_nl();
        return FL_ERR_OS_SIZE;
    }
    pkg->os_size = sz;

    os_sum_init(&sum_st);
    sha256_init(&sctx);
    crc = 0xFFFFFFFFu;
    remaining = sz;
    while (remaining > 0u) {
        to_read = (remaining > AZ_KERN_XFER_CHUNK) ? AZ_KERN_XFER_CHUNK : remaining;
        got = 0;
        if (!ReadFile(h, g_xfer_buf, to_read, &got, 0) || got == 0u) {
            CloseHandle(h);
            log_line("[PKG] FAIL OS ReadFile truncated");
            return FL_ERR_OS_READ;
        }
        if (remaining == sz) {
            if (got < 0x80u) {
                CloseHandle(h);
                return FL_ERR_OS_ECEC;
            }
            fl_copy(hdr, g_xfer_buf, 0x80u);
            rc = os_header_validate(hdr, sz);
            if (rc != FL_OK) {
                CloseHandle(h);
                log_raw("[PKG] FAIL OS header rc="); log_hex32((U32)rc);
                log_raw(" +0x40="); log_hex32(rd_le32(hdr + 0x40u));
                log_raw(" +0x44="); log_hex32(rd_le32(hdr + 0x44u));
                log_raw(" +0x48="); log_hex32(rd_le32(hdr + 0x48u)); log_nl();
                return rc;
            }
        }
        os_sum_update(&sum_st, g_xfer_buf, got);
        sha256_update(&sctx, g_xfer_buf, got);
        crc = crc32_update(crc, g_xfer_buf, got);
        remaining -= got;
    }
    CloseHandle(h);

    os_sum_finish(&sum_st, calc_sums);
    sha256_final(&sctx, pkg->os_sha256);
    pkg->os_crc32 = crc ^ 0xFFFFFFFFu;

    if (calc_sums[0] != pkg->gfcb.sum[0] ||
        calc_sums[1] != pkg->gfcb.sum[1] ||
        calc_sums[2] != pkg->gfcb.sum[2]) {
        log_raw("[PKG] FAIL OS 3-chunk sum mismatch calc=");
        log_hex32(calc_sums[0]); log_raw("/"); log_hex32(calc_sums[1]); log_raw("/"); log_hex32(calc_sums[2]);
        log_raw(" expected=");
        log_hex32(pkg->gfcb.sum[0]); log_raw("/"); log_hex32(pkg->gfcb.sum[1]); log_raw("/"); log_hex32(pkg->gfcb.sum[2]);
        log_nl();
        return FL_ERR_OS_SUM_MISMATCH;
    }

    log_raw("[PKG] PASS OS validated span="); log_hex32(pkg->os_size);
    log_raw(" crc32="); log_hex32(pkg->os_crc32);
    log_raw(" sha256="); log_sha256(pkg->os_sha256); log_nl();

    /* 3. Optional BMP boot logo validation */
    if (logo_name && GetFileAttributesW(pkg->logo_path) != INVALID_ATTR_CE) {
        U8 lhdr[14];
        h = CreateFileW(pkg->logo_path, GENERIC_READ_CE, FILE_SHARE_RW_CE, 0,
                        OPEN_EXISTING_CE, FILE_ATTR_NORMAL, 0);
        if (h == BAD_HANDLE) {
            log_line("[PKG] FAIL optional logo open failed");
            return FL_ERR_LOGO_OPEN;
        }
        sz = GetFileSize(h, 0);
        got = 0;
        if (sz == INVALID_ATTR_CE || !ReadFile(h, lhdr, 14u, &got, 0) || got != 14u) {
            CloseHandle(h);
            return FL_ERR_LOGO_INVALID;
        }
        rc = logo_header_validate(lhdr, sz);
        if (rc != FL_OK) {
            CloseHandle(h);
            log_raw("[PKG] FAIL logo invalid rc="); log_hex32((U32)rc);
            log_raw(" size="); log_hex32(sz); log_nl();
            return rc;
        }
        SetFilePointer(h, 0, 0, FILE_BEGIN_CE);
        crc = 0xFFFFFFFFu;
        remaining = sz;
        while (remaining > 0u) {
            to_read = (remaining > AZ_LOGO_XFER_CHUNK) ? AZ_LOGO_XFER_CHUNK : remaining;
            got = 0;
            if (!ReadFile(h, g_xfer_buf, to_read, &got, 0) || got == 0u) {
                CloseHandle(h);
                return FL_ERR_LOGO_INVALID;
            }
            crc = crc32_update(crc, g_xfer_buf, got);
            remaining -= got;
        }
        CloseHandle(h);
        pkg->has_logo = 1;
        pkg->logo_size = sz;
        pkg->logo_crc32 = crc ^ 0xFFFFFFFFu;
        log_raw("[PKG] PASS optional logo validated size="); log_hex32(sz);
        log_raw(" crc32="); log_hex32(pkg->logo_crc32); log_nl();
    }

    return FL_OK;
}

/* ---- Gate 3: Mandatory Stock Backup Gate ---- */
static int package_matches_verified_stock(const FlashPackage *bk) {
    /* Case A: Exact match to known verified 2013 Azera HG stock firmware SHA-256 */
    if (bk->os_size == AZ_STOCK_OS_SIZE &&
        fl_bytes_eq(bk->cfg_sha256, AZ_STOCK_CONFIG_SHA256, 32u) &&
        fl_bytes_eq(bk->os_sha256, AZ_STOCK_OS_SHA256, 32u)) {
        log_line("[BACKUP-GATE] PASS: matches verified known stock SHA-256.");
        return 1;
    }

    /* Case B: Freshly dumped + double-read CRC-verified backup sidecar */
    {
        BackupCheckRecord rec;
        if (read_exact_file(LIT("\\DiskB\\AZERA-RESTORE\\backup-verified.chk"),
                            (U8 *)&rec, (U32)sizeof(rec)) == FL_OK) {
            if (backup_record_valid(&rec, AZ_SECTOR_SIZE, bk->cfg_sha256,
                                    bk->os_size, bk->os_sha256)) {
                log_line("[BACKUP-GATE] PASS: matches verified double-read backup record.");
                return 1;
            }
        }
    }
    return 0;
}

static FlashErr verify_stock_backup_gate(FlashPackage *out_bk) {
    FlashPackage local_bk;
    FlashPackage *bk = out_bk ? out_bk : &local_bk;
    FlashErr rc;

    rc = validate_package(LIT("\\DiskB\\AZERA-RESTORE"),
                          LIT("original-config.bin"),
                          LIT("original-os.nb0"),
                          0,
                          g_bk_cfg_buf,
                          bk);
    if (rc != FL_OK) {
        log_raw("[BACKUP-GATE] REFUSED: missing or invalid stock backup in \\DiskB\\AZERA-RESTORE (rc=");
        log_hex32((U32)rc); log_raw(")"); log_nl();
        return FL_ERR_NO_STOCK_BACKUP;
    }
    if (!package_matches_verified_stock(bk)) {
        log_line("[BACKUP-GATE] REFUSED: backup files do not match known stock SHA-256 or verified dump record!");
        return FL_ERR_NO_STOCK_BACKUP;
    }
    return FL_OK;
}

/* ---- Atomic-Ordered Write + Mandatory Full Readback Verification ---- */
static FlashErr flash_package_atomic(H disk, const FlashPackage *pkg) {
    BbdReq req;
    H h;
    FlashErr rc;
    U32 remaining, to_read, got, offset, crc, i;

    /* ===== STEP 1: Write KERN (sectors 0xC00.., 0x2000-byte chunks) ===== */
    ui_status(LIT("Step 1/4: Writing OS image (KERN)..."));
    log_raw("[FLASH] STEP 1: KERN write init span="); log_hex32(pkg->os_size); log_nl();

    bbd_init_kern_write(&req, g_xfer_buf);
    rc = bbd_call(disk, &req);
    if (rc != FL_OK) return FL_ERR_KERN_WRITE_IO;

    h = CreateFileW(pkg->os_path, GENERIC_READ_CE, FILE_SHARE_RW_CE, 0,
                    OPEN_EXISTING_CE, FILE_ATTR_NORMAL, 0);
    if (h == BAD_HANDLE) return FL_ERR_OS_OPEN;
    if (pkg->os_offset > 0u) {
        if (SetFilePointer(h, (int)pkg->os_offset, 0, FILE_BEGIN_CE) != pkg->os_offset) {
            CloseHandle(h);
            return FL_ERR_OS_READ;
        }
    }

    remaining = pkg->os_size;
    offset = 0;
    while (remaining > 0u) {
        to_read = (remaining > AZ_KERN_XFER_CHUNK) ? AZ_KERN_XFER_CHUNK : remaining;
        fl_zero(g_xfer_buf, AZ_KERN_XFER_CHUNK);
        got = 0;
        while (got < to_read) {
            U32 chunk = 0;
            if (!ReadFile(h, g_xfer_buf + got, to_read - got, &chunk, 0) || chunk == 0u) {
                CloseHandle(h);
                return FL_ERR_OS_READ;
            }
            got += chunk;
        }
        /* Match Gen20_update_ver7.exe (0x14270..0x142f0): fixed 0x2000-byte chunks (16 sectors) */
        bbd_xfer_kern_write(&req, AZ_KERN_XFER_CHUNK, g_xfer_buf);
        rc = bbd_call(disk, &req);
        if (rc != FL_OK) {
            CloseHandle(h);
            log_raw("[FLASH] FAIL KERN write IO at offset="); log_hex32(offset); log_nl();
            return FL_ERR_KERN_WRITE_IO;
        }
        offset += to_read;
        remaining -= to_read;
    }
    log_line("[FLASH] STEP 1 DONE: KERN write transfers finished.");

    /* ===== STEP 2: MANDATORY FULL KERN READBACK VIA DMPR (BEFORE CONF!) ===== */
    ui_status(LIT("Step 2/4: Reading back and verifying OS image (DMPR)..."));
    log_line("[FLASH] STEP 2: Full KERN DMPR readback starting at sector 0xC00...");

    bbd_init_dmpr(&req, AZ_SEC_KERN_START, g_read_buf);
    rc = bbd_call(disk, &req);
    if (rc != FL_OK) {
        CloseHandle(h);
        return FL_ERR_KERN_VERIFY_FAIL;
    }

    if (SetFilePointer(h, (int)pkg->os_offset, 0, FILE_BEGIN_CE) != pkg->os_offset) {
        CloseHandle(h);
        return FL_ERR_OS_READ;
    }
    remaining = pkg->os_size;
    offset = 0;
    crc = 0xFFFFFFFFu;
    while (remaining > 0u) {
        to_read = (remaining > AZ_KERN_XFER_CHUNK) ? AZ_KERN_XFER_CHUNK : remaining;
        memset(g_read_buf, 0xA5, AZ_KERN_XFER_CHUNK);
        bbd_xfer_read(&req, AZ_KERN_XFER_CHUNK, g_read_buf);
        rc = bbd_call(disk, &req);
        if (rc != FL_OK) {
            CloseHandle(h);
            log_raw("[FLASH] FAIL KERN readback IO at offset="); log_hex32(offset); log_nl();
            return FL_ERR_KERN_VERIFY_FAIL;
        }

        got = 0;
        while (got < to_read) {
            U32 chunk = 0;
            if (!ReadFile(h, g_xfer_buf + got, to_read - got, &chunk, 0) || chunk == 0u) {
                CloseHandle(h);
                return FL_ERR_OS_READ;
            }
            got += chunk;
        }

        for (i = 0; i < to_read; i++) {
            if (g_read_buf[i] != g_xfer_buf[i]) {
                CloseHandle(h);
                log_raw("[FLASH] CRITICAL KERN READBACK MISMATCH at offset=");
                log_hex32(offset + i);
                log_raw(" expected="); log_hex32(g_xfer_buf[i]);
                log_raw(" actual="); log_hex32(g_read_buf[i]); log_nl();
                log_line("[FLASH] ABORTED BEFORE CONF WRITE! Do NOT reboot before retry or /restore.");
                return FL_ERR_KERN_VERIFY_FAIL;
            }
        }
        crc = crc32_update(crc, g_read_buf, to_read);
        offset += to_read;
        remaining -= to_read;
    }
    CloseHandle(h);
    crc ^= 0xFFFFFFFFu;
    if (crc != pkg->os_crc32) {
        log_raw("[FLASH] CRITICAL KERN CRC32 MISMATCH got="); log_hex32(crc);
        log_raw(" expected="); log_hex32(pkg->os_crc32); log_nl();
        log_line("[FLASH] ABORTED BEFORE CONF WRITE!");
        return FL_ERR_KERN_VERIFY_FAIL;
    }
    log_raw("[FLASH] STEP 2 PASS: Full KERN readback bit-exact! crc32="); log_hex32(crc); log_nl();

    /* ===== STEP 3: Write CONF (sector 0xBFF) ONLY AFTER KERN VERIFIED ===== */
    ui_status(LIT("Step 3/4: Writing GFCB config sector (CONF)..."));
    log_line("[FLASH] STEP 3: Writing CONF sector 0xBFF (512 bytes)...");

    bbd_init_conf_write(&req, pkg->cfg_bytes);
    rc = bbd_call(disk, &req);
    if (rc != FL_OK) return FL_ERR_CONF_WRITE_IO;

    bbd_xfer_conf_write(&req, pkg->cfg_bytes);
    rc = bbd_call(disk, &req);
    if (rc != FL_OK) return FL_ERR_CONF_WRITE_IO;

    /* ===== STEP 4: MANDATORY CONF READBACK VIA DMPR ===== */
    ui_status(LIT("Step 4/4: Verifying GFCB config sector (DMPR)..."));
    rc = dmpr_read_one_sector(disk, AZ_SEC_CONF, g_read_buf, 0x5A);
    if (rc != FL_OK) return FL_ERR_CONF_VERIFY_FAIL;
    if (!fl_bytes_eq(g_read_buf, pkg->cfg_bytes, AZ_SECTOR_SIZE)) {
        log_line("[FLASH] CRITICAL CONF READBACK MISMATCH at sector 0xBFF!");
        return FL_ERR_CONF_VERIFY_FAIL;
    }
    log_line("[FLASH] STEP 4 PASS: CONF sector 0xBFF verified byte-for-byte!");

    /* ===== STEP 5 (OPTIONAL): Write LOGO (0x300..<=0xBFE) + Full DMPR Verify ===== */
    if (pkg->has_logo) {
        U32 sec_written = 0, xfer_len;
        ui_status(LIT("Optional: Writing and verifying boot logo (LOGO)..."));
        log_raw("[FLASH] STEP 5: LOGO write size="); log_hex32(pkg->logo_size); log_nl();

        if (pkg->logo_size > AZ_LOGO_MAX_BYTES) return FL_ERR_LOGO_TOO_LARGE;

        bbd_init_logo_write(&req, g_xfer_buf);
        rc = bbd_call(disk, &req);
        if (rc != FL_OK) return FL_ERR_LOGO_WRITE_IO;

        h = CreateFileW(pkg->logo_path, GENERIC_READ_CE, FILE_SHARE_RW_CE, 0,
                        OPEN_EXISTING_CE, FILE_ATTR_NORMAL, 0);
        if (h == BAD_HANDLE) return FL_ERR_LOGO_OPEN;
        if (pkg->logo_offset > 0u) {
            if (SetFilePointer(h, (int)pkg->logo_offset, 0, FILE_BEGIN_CE) != pkg->logo_offset) {
                CloseHandle(h);
                return FL_ERR_LOGO_WRITE_IO;
            }
        }

        remaining = pkg->logo_size;
        while (remaining > 0u) {
            to_read = (remaining > AZ_LOGO_XFER_CHUNK) ? AZ_LOGO_XFER_CHUNK : remaining;
            xfer_len = (to_read + (AZ_SECTOR_SIZE - 1u)) & ~(AZ_SECTOR_SIZE - 1u);
            /* Hard sector clamp: NEVER reach CONF at 0xBFF! */
            if (sec_written + (xfer_len >> 9) > AZ_LOGO_MAX_SECTORS) {
                CloseHandle(h);
                log_line("[FLASH] REFUSED: LOGO transfer would reach CONF sector 0xBFF!");
                return FL_ERR_LOGO_TOO_LARGE;
            }
            fl_zero(g_xfer_buf, xfer_len);
            got = 0;
            while (got < to_read) {
                U32 chunk = 0;
                if (!ReadFile(h, g_xfer_buf + got, to_read - got, &chunk, 0) || chunk == 0u) {
                    CloseHandle(h);
                    return FL_ERR_LOGO_WRITE_IO;
                }
                got += chunk;
            }
            bbd_xfer_logo_write(&req, xfer_len, g_xfer_buf);
            rc = bbd_call(disk, &req);
            if (rc != FL_OK) {
                CloseHandle(h);
                return FL_ERR_LOGO_WRITE_IO;
            }
            sec_written += (xfer_len >> 9);
            remaining -= to_read;
        }

        /* Full LOGO DMPR readback */
        bbd_init_dmpr(&req, AZ_SEC_LOGO_START, g_read_buf);
        rc = bbd_call(disk, &req);
        if (rc != FL_OK) { CloseHandle(h); return FL_ERR_LOGO_VERIFY_FAIL; }

        if (SetFilePointer(h, (int)pkg->logo_offset, 0, FILE_BEGIN_CE) != pkg->logo_offset) {
            CloseHandle(h);
            return FL_ERR_LOGO_VERIFY_FAIL;
        }
        remaining = pkg->logo_size;
        crc = 0xFFFFFFFFu;
        while (remaining > 0u) {
            to_read = (remaining > AZ_LOGO_XFER_CHUNK) ? AZ_LOGO_XFER_CHUNK : remaining;
            xfer_len = (to_read + (AZ_SECTOR_SIZE - 1u)) & ~(AZ_SECTOR_SIZE - 1u);
            memset(g_read_buf, 0xA5, xfer_len);
            bbd_xfer_read(&req, xfer_len, g_read_buf);
            rc = bbd_call(disk, &req);
            if (rc != FL_OK) { CloseHandle(h); return FL_ERR_LOGO_VERIFY_FAIL; }
            got = 0;
            while (got < to_read) {
                U32 chunk = 0;
                if (!ReadFile(h, g_xfer_buf + got, to_read - got, &chunk, 0) || chunk == 0u) {
                    CloseHandle(h);
                    return FL_ERR_LOGO_VERIFY_FAIL;
                }
                got += chunk;
            }
            if (!fl_bytes_eq(g_read_buf, g_xfer_buf, to_read)) {
                CloseHandle(h);
                log_line("[FLASH] FAIL LOGO DMPR readback mismatch!");
                return FL_ERR_LOGO_VERIFY_FAIL;
            }
            crc = crc32_update(crc, g_read_buf, to_read);
            remaining -= to_read;
        }
        CloseHandle(h);
        if ((crc ^ 0xFFFFFFFFu) != pkg->logo_crc32) return FL_ERR_LOGO_VERIFY_FAIL;

        /* Post-check CONF sector 0xBFF untouched */
        rc = dmpr_read_one_sector(disk, AZ_SEC_CONF, g_read_buf, 0x5A);
        if (rc != FL_OK || !fl_bytes_eq(g_read_buf, pkg->cfg_bytes, AZ_SECTOR_SIZE)) {
            log_line("[FLASH] CRITICAL: CONF post-check after LOGO failed!");
            return FL_ERR_CONF_VERIFY_FAIL;
        }
        log_raw("[FLASH] STEP 5 PASS: LOGO verified crc32="); log_hex32(pkg->logo_crc32); log_nl();
    }

    return FL_OK;
}

/* ---- Mode 1: /verify (Dry-Run Validation + Read-Only DMPR Probe, 0 Writes) ---- */
static FlashErr run_verify(const W *pkg_dir) {
    FlashPackage pkg;
    H disk;
    FlashErr rc;

    log_line("=== MODE: /verify (DRY-RUN, ZERO WRITES) ===");
    ui_status(LIT("Verifying moviDisk.dll driver & package..."));

    rc = verify_movidisk_driver();
    if (rc != FL_OK) return rc;

    rc = validate_package(pkg_dir,
                          LIT("azera-config.bin"),
                          LIT("azera-os.nb0"),
                          LIT("azera-boot-logo.bmp"),
                          g_cfg_buf,
                          &pkg);
    if (rc != FL_OK) return rc;

    /* Read-only handle to DSK1: */
    disk = CreateFileW(LIT("DSK1:"), GENERIC_READ_CE, FILE_SHARE_RW_CE, 0,
                       OPEN_EXISTING_CE, 0, 0);
    if (disk == BAD_HANDLE) {
        log_raw("[VERIFY] FAIL cannot open DSK1: read-only err=");
        log_hex32(GetLastError()); log_nl();
        return FL_ERR_DISK_OPEN;
    }

    rc = dmpr_probe_current(disk, g_cur_cfg);
    CloseHandle(disk);
    if (rc != FL_OK) return rc;

    log_line("[VERIFY] PASS: package valid & DSK1: DMPR probe succeeded (0 writes).");
    return FL_OK;
}

/* ---- Mode 2: /backup (Read-Only Double-Read DMPR Dump to \DiskB\AZERA-RESTORE) ---- */
static FlashErr run_backup(void) {
    H disk = BAD_HANDLE, out_cfg = BAD_HANDLE, out_os = BAD_HANDLE, out_chk = BAD_HANDLE;
    FlashErr rc;
    GfcbInfo cur;
    BbdReq req;
    Sha256Ctx os_sha_ctx, cfg_sha_ctx;
    OsSumState sum_st;
    BackupCheckRecord rec;
    U32 remaining, to_save, sector, written, os_crc, calc_sums[3];

    log_line("=== MODE: /backup (READ-ONLY DOUBLE-READ DMPR BACKUP) ===");
    ui_status(LIT("Backing up current OS & config to \\DiskB\\AZERA-RESTORE..."));

    rc = verify_movidisk_driver();
    if (rc != FL_OK) return rc;

    disk = CreateFileW(LIT("DSK1:"), GENERIC_READ_CE, FILE_SHARE_RW_CE, 0,
                       OPEN_EXISTING_CE, 0, 0);
    if (disk == BAD_HANDLE) return FL_ERR_DISK_OPEN;

    rc = dmpr_probe_current(disk, g_cur_cfg);
    if (rc != FL_OK) { CloseHandle(disk); return rc; }

    rc = gfcb_validate(g_cur_cfg, &cur);
    if (rc != FL_OK) { CloseHandle(disk); return rc; }

    CreateDirectoryW(LIT("\\DiskB\\AZERA-RESTORE"), 0);

    out_cfg = CreateFileW(LIT("\\DiskB\\AZERA-RESTORE\\original-config.bin"),
                          GENERIC_WRITE_CE, 1u, 0, CREATE_ALWAYS_CE, FILE_FLAG_WTHRU, 0);
    if (out_cfg == BAD_HANDLE) { CloseHandle(disk); return FL_ERR_BACKUP_WRITE; }
    written = 0;
    if (!WriteFile(out_cfg, g_cur_cfg, AZ_SECTOR_SIZE, &written, 0) || written != AZ_SECTOR_SIZE) {
        CloseHandle(out_cfg); CloseHandle(disk); return FL_ERR_BACKUP_WRITE;
    }
    FlushFileBuffers(out_cfg);
    CloseHandle(out_cfg);

    out_os = CreateFileW(LIT("\\DiskB\\AZERA-RESTORE\\original-os.nb0"),
                         GENERIC_WRITE_CE, 1u, 0, CREATE_ALWAYS_CE, FILE_FLAG_WTHRU, 0);
    if (out_os == BAD_HANDLE) { CloseHandle(disk); return FL_ERR_BACKUP_WRITE; }

    sha256_init(&os_sha_ctx);
    os_sum_init(&sum_st);
    os_crc = 0xFFFFFFFFu;
    remaining = cur.span;
    sector = AZ_SEC_KERN_START;

    while (remaining > 0u) {
        to_save = (remaining > AZ_KERN_XFER_CHUNK) ? AZ_KERN_XFER_CHUNK : remaining;

        /* Read 1 */
        memset(g_xfer_buf, 0xA5, AZ_KERN_XFER_CHUNK);
        bbd_init_dmpr(&req, sector, g_xfer_buf);
        rc = bbd_call(disk, &req);
        if (rc == FL_OK) {
            bbd_xfer_read(&req, AZ_KERN_XFER_CHUNK, g_xfer_buf);
            rc = bbd_call(disk, &req);
        }
        if (rc != FL_OK) { CloseHandle(out_os); CloseHandle(disk); return rc; }

        /* Read 2 */
        memset(g_read_buf, 0x5A, AZ_KERN_XFER_CHUNK);
        bbd_init_dmpr(&req, sector, g_read_buf);
        rc = bbd_call(disk, &req);
        if (rc == FL_OK) {
            bbd_xfer_read(&req, AZ_KERN_XFER_CHUNK, g_read_buf);
            rc = bbd_call(disk, &req);
        }
        if (rc != FL_OK) { CloseHandle(out_os); CloseHandle(disk); return rc; }

        if (!fl_bytes_eq(g_xfer_buf, g_read_buf, to_save)) {
            CloseHandle(out_os); CloseHandle(disk);
            log_raw("[BACKUP] FAIL double-read mismatch at sector="); log_hex32(sector); log_nl();
            return FL_ERR_DMPR_UNSTABLE;
        }

        written = 0;
        if (!WriteFile(out_os, g_xfer_buf, to_save, &written, 0) || written != to_save) {
            CloseHandle(out_os); CloseHandle(disk);
            return FL_ERR_BACKUP_WRITE;
        }
        sha256_update(&os_sha_ctx, g_xfer_buf, to_save);
        os_sum_update(&sum_st, g_xfer_buf, to_save);
        os_crc = crc32_update(os_crc, g_xfer_buf, to_save);
        remaining -= to_save;
        sector += (AZ_KERN_XFER_CHUNK >> 9);
    }

    FlushFileBuffers(out_os);
    CloseHandle(out_os);
    CloseHandle(disk);

    os_sum_finish(&sum_st, calc_sums);
    if (calc_sums[0] != cur.sum[0] || calc_sums[1] != cur.sum[1] || calc_sums[2] != cur.sum[2]) {
        log_line("[BACKUP] FAIL dumped OS 3-chunk sums do not match GFCB!");
        return FL_ERR_OS_SUM_MISMATCH;
    }

    fl_zero(&rec, (U32)sizeof(rec));
    rec.magic = AZ_BACKUP_CHK_MAGIC;
    rec.version = 1u;
    rec.cfg_size = AZ_SECTOR_SIZE;
    rec.os_size = cur.span;
    rec.cfg_crc32 = crc32_update(0xFFFFFFFFu, g_cur_cfg, AZ_SECTOR_SIZE) ^ 0xFFFFFFFFu;
    rec.os_crc32 = os_crc ^ 0xFFFFFFFFu;
    sha256_init(&cfg_sha_ctx);
    sha256_update(&cfg_sha_ctx, g_cur_cfg, AZ_SECTOR_SIZE);
    sha256_final(&cfg_sha_ctx, rec.cfg_sha256);
    sha256_final(&os_sha_ctx, rec.os_sha256);
    rec.record_crc32 = backup_record_compute_crc(&rec);

    out_chk = CreateFileW(LIT("\\DiskB\\AZERA-RESTORE\\backup-verified.chk"),
                          GENERIC_WRITE_CE, 1u, 0, CREATE_ALWAYS_CE, FILE_FLAG_WTHRU, 0);
    if (out_chk == BAD_HANDLE) return FL_ERR_BACKUP_WRITE;
    written = 0;
    if (!WriteFile(out_chk, &rec, (U32)sizeof(rec), &written, 0) || written != (U32)sizeof(rec)) {
        CloseHandle(out_chk);
        return FL_ERR_BACKUP_WRITE;
    }
    FlushFileBuffers(out_chk);
    CloseHandle(out_chk);

    log_raw("[BACKUP] PASS double-read backup saved! os_crc32="); log_hex32(rec.os_crc32); log_nl();
    return FL_OK;
}

/* ---- Mode 3: /flash (Full Gated Custom Flash) ---- */
static FlashErr run_flash(const W *pkg_dir) {
    FlashPackage pkg;
    H disk;
    FlashErr rc;

    log_line("=== MODE: /flash (GATED ATOMIC CUSTOM FLASH) ===");
    ui_status(LIT("Checking driver, package, and mandatory stock backup..."));

    /* Gate 1: moviDisk.dll exact SHA-256 */
    rc = verify_movidisk_driver();
    if (rc != FL_OK) return rc;

    /* Gate 2: Full offline validation of custom package */
    rc = validate_package(pkg_dir,
                          LIT("azera-config.bin"),
                          LIT("azera-os.nb0"),
                          LIT("azera-boot-logo.bmp"),
                          g_cfg_buf,
                          &pkg);
    if (rc != FL_OK) return rc;

    /* Gate 3A: Mandatory Stock Backup Gate BEFORE opening DSK1: for write */
    rc = verify_stock_backup_gate(0);
    if (rc != FL_OK) return rc;

    /* Gate 3B: Open DSK1: and DMPR probe current CONF/KERN */
    disk = CreateFileW(LIT("DSK1:"), GENERIC_READ_CE | GENERIC_WRITE_CE,
                       FILE_SHARE_RW_CE, 0, OPEN_EXISTING_CE, 0, 0);
    if (disk == BAD_HANDLE) {
        log_raw("[FLASH] FAIL cannot open DSK1: RW err=");
        log_hex32(GetLastError()); log_nl();
        return FL_ERR_DISK_OPEN;
    }

    rc = dmpr_probe_current(disk, g_cur_cfg);
    if (rc != FL_OK) {
        CloseHandle(disk);
        return rc;
    }

    /* Phase 4: Atomic-ordered KERN -> DMPR verify -> CONF -> DMPR verify (+ optional LOGO) */
    rc = flash_package_atomic(disk, &pkg);
    CloseHandle(disk);
    if (rc == FL_OK) {
        log_line("[FLASH] COMPLETE: Custom firmware flashed and verified!");
    }
    return rc;
}

/* ---- Mode 4: /restore (Stock Restore from \DiskB\AZERA-RESTORE) ---- */
static FlashErr run_restore(void) {
    FlashPackage bk;
    H disk;
    FlashErr rc;

    log_line("=== MODE: /restore (STOCK FIRMWARE RESTORE) ===");
    ui_status(LIT("Verifying driver and stock backup before restore..."));

    rc = verify_movidisk_driver();
    if (rc != FL_OK) return rc;

    rc = verify_stock_backup_gate(&bk);
    if (rc != FL_OK) return rc;

    disk = CreateFileW(LIT("DSK1:"), GENERIC_READ_CE | GENERIC_WRITE_CE,
                       FILE_SHARE_RW_CE, 0, OPEN_EXISTING_CE, 0, 0);
    if (disk == BAD_HANDLE) {
        log_raw("[RESTORE] FAIL cannot open DSK1: RW err=");
        log_hex32(GetLastError()); log_nl();
        return FL_ERR_DISK_OPEN;
    }

    rc = dmpr_probe_current(disk, g_cur_cfg);
    if (rc != FL_OK) {
        CloseHandle(disk);
        return rc;
    }

    rc = flash_package_atomic(disk, &bk);
    CloseHandle(disk);
    if (rc == FL_OK) {
        log_line("[RESTORE] COMPLETE: Stock firmware restored and verified!");
    }
    return rc;
}

/* ---- Signed .azfw Bundle Verification (Ed25519 + Payload Validation) ---- */
static FlashErr read_exact_stream(H h, U8 *dst, U32 len) {
    U32 total = 0u, got = 0u;
    while (total < len) {
        got = 0u;
        if (!ReadFile(h, dst + total, len - total, &got, 0) || got == 0u) {
            return FL_ERR_BUNDLE_READ;
        }
        total += got;
    }
    return FL_OK;
}

static FlashErr verify_and_load_bundle(const W *bundle_path,
                                       U8 cfg_storage[AZ_SECTOR_SIZE],
                                       FlashPackage *pkg) {
    H h;
    FlashErr rc;
    AzfwHeader ah;
    Sha256Ctx bundle_sha, cfg_sha, os_sha, pk_sha;
    OsSumState sum_st;
    U8 hdr_raw[AZFW_HEADER_SIZE];
    U8 os_hdr[0x80];
    U8 logo_hdr[14];
    U8 sig[AZFW_SIG_SIZE];
    U8 extra = 0u;
    U8 bundle_digest[32];
    U8 pk_fp[32];
    U32 calc_sums[3];
    U32 fsize, fsize_hi = 0u, remaining, to_read, got, os_crc, logo_crc;

    fl_zero(pkg, (U32)sizeof(*pkg));
    if (!bundle_path || !bundle_path[0]) {
        log_line("[BUNDLE] FAIL: missing bundle file path.");
        return FL_ERR_ARGS;
    }

    h = CreateFileW(bundle_path, GENERIC_READ_CE, FILE_SHARE_RW_CE, 0,
                    OPEN_EXISTING_CE, FILE_ATTR_NORMAL, 0);
    if (h == BAD_HANDLE) {
        log_raw("[BUNDLE] FAIL: cannot open bundle path="); log_wstr(bundle_path);
        log_raw(" gle="); log_hex32(GetLastError()); log_nl();
        return FL_ERR_BUNDLE_OPEN;
    }

    fsize = GetFileSize(h, &fsize_hi);
    if (fsize == INVALID_ATTR_CE || fsize_hi != 0u ||
        fsize < AZFW_HEADER_SIZE + AZ_SECTOR_SIZE + AZFW_SIG_SIZE) {
        CloseHandle(h);
        log_raw("[BUNDLE] FAIL: invalid bundle size="); log_hex32(fsize); log_nl();
        return FL_ERR_BUNDLE_HEADER;
    }

    if (read_exact_stream(h, hdr_raw, AZFW_HEADER_SIZE) != FL_OK) {
        CloseHandle(h);
        log_line("[BUNDLE] FAIL: truncated bundle header.");
        return FL_ERR_BUNDLE_READ;
    }

    rc = azfw_header_parse(hdr_raw, fsize, &ah);
    if (rc != FL_OK) {
        CloseHandle(h);
        log_raw("[BUNDLE] FAIL: malformed .azfw header rc="); log_hex32((U32)rc); log_nl();
        return rc;
    }

    /* Check key fingerprint against embedded signing public key BEFORE signature math */
    sha256_init(&pk_sha);
    sha256_update(&pk_sha, AZFW_SIGNING_PUBKEY, 32u);
    sha256_final(&pk_sha, pk_fp);
    if (!fl_bytes_eq(pk_fp, AZFW_SIGNING_KEY_FP, 32u) ||
        !fl_bytes_eq(ah.key_fp, pk_fp, 32u)) {
        CloseHandle(h);
        log_raw("[BUNDLE] REFUSED: signing key fingerprint mismatch! bundle=");
        log_sha256(ah.key_fp);
        log_raw(" expected=");
        log_sha256(pk_fp);
        log_nl();
        return FL_ERR_BUNDLE_KEY_MISMATCH;
    }

    /* Stream-hash header + config + OS + optional logo */
    sha256_init(&bundle_sha);
    sha256_update(&bundle_sha, hdr_raw, AZFW_HEADER_SIZE);

    if (read_exact_stream(h, cfg_storage, AZ_SECTOR_SIZE) != FL_OK) {
        CloseHandle(h);
        return FL_ERR_BUNDLE_READ;
    }
    sha256_update(&bundle_sha, cfg_storage, AZ_SECTOR_SIZE);

    os_sum_init(&sum_st);
    sha256_init(&os_sha);
    os_crc = 0xFFFFFFFFu;
    fl_zero(os_hdr, (U32)sizeof(os_hdr));
    remaining = ah.os_size;
    while (remaining > 0u) {
        to_read = (remaining > AZ_KERN_XFER_CHUNK) ? AZ_KERN_XFER_CHUNK : remaining;
        if (read_exact_stream(h, g_xfer_buf, to_read) != FL_OK) {
            CloseHandle(h);
            return FL_ERR_BUNDLE_READ;
        }
        if (remaining == ah.os_size) {
            U32 hdr_n = (to_read < (U32)sizeof(os_hdr)) ? to_read : (U32)sizeof(os_hdr);
            fl_copy(os_hdr, g_xfer_buf, hdr_n);
        }
        sha256_update(&bundle_sha, g_xfer_buf, to_read);
        sha256_update(&os_sha, g_xfer_buf, to_read);
        os_sum_update(&sum_st, g_xfer_buf, to_read);
        os_crc = crc32_update(os_crc, g_xfer_buf, to_read);
        remaining -= to_read;
    }

    logo_crc = 0xFFFFFFFFu;
    fl_zero(logo_hdr, (U32)sizeof(logo_hdr));
    if (ah.logo_size > 0u) {
        remaining = ah.logo_size;
        while (remaining > 0u) {
            to_read = (remaining > AZ_LOGO_XFER_CHUNK) ? AZ_LOGO_XFER_CHUNK : remaining;
            if (read_exact_stream(h, g_xfer_buf, to_read) != FL_OK) {
                CloseHandle(h);
                return FL_ERR_BUNDLE_READ;
            }
            if (remaining == ah.logo_size) {
                U32 lhdr_n = (to_read < (U32)sizeof(logo_hdr)) ? to_read : (U32)sizeof(logo_hdr);
                fl_copy(logo_hdr, g_xfer_buf, lhdr_n);
            }
            sha256_update(&bundle_sha, g_xfer_buf, to_read);
            logo_crc = crc32_update(logo_crc, g_xfer_buf, to_read);
            remaining -= to_read;
        }
    }

    if (read_exact_stream(h, sig, AZFW_SIG_SIZE) != FL_OK) {
        CloseHandle(h);
        return FL_ERR_BUNDLE_READ;
    }
    got = 0u;
    if (ReadFile(h, &extra, 1u, &got, 0) && got != 0u) {
        CloseHandle(h);
        log_line("[BUNDLE] FAIL: unexpected trailing bytes after signature.");
        return FL_ERR_BUNDLE_HEADER;
    }
    CloseHandle(h);

    sha256_final(&bundle_sha, bundle_digest);
    log_raw("[BUNDLE] body_sha256="); log_sha256(bundle_digest); log_nl();

    /* Cryptographic gate FIRST: reject any tampered payload or invalid signature */
    if (!ed25519_verify(sig, bundle_digest, 32u, AZFW_SIGNING_PUBKEY)) {
        log_line("[BUNDLE] REFUSED: Ed25519 signature verification FAILED!");
        return FL_ERR_BUNDLE_SIG_INVALID;
    }
    log_line("[BUNDLE] PASS: Ed25519 signature verified.");

    /* Now run all standard GFCB, OS, and optional logo structural checks */
    rc = gfcb_validate(cfg_storage, &pkg->gfcb);
    if (rc != FL_OK) {
        log_raw("[BUNDLE] FAIL: GFCB invalid rc="); log_hex32((U32)rc); log_nl();
        return rc;
    }
    if (ah.os_size != pkg->gfcb.span) {
        log_raw("[BUNDLE] FAIL: OS size="); log_hex32(ah.os_size);
        log_raw(" != GFCB span="); log_hex32(pkg->gfcb.span); log_nl();
        return FL_ERR_OS_SIZE;
    }
    if (ah.os_size < 0x80u) return FL_ERR_OS_ECEC;
    rc = os_header_validate(os_hdr, ah.os_size);
    if (rc != FL_OK) {
        log_raw("[BUNDLE] FAIL: OS header invalid rc="); log_hex32((U32)rc); log_nl();
        return rc;
    }

    os_sum_finish(&sum_st, calc_sums);
    if (calc_sums[0] != pkg->gfcb.sum[0] ||
        calc_sums[1] != pkg->gfcb.sum[1] ||
        calc_sums[2] != pkg->gfcb.sum[2]) {
        log_line("[BUNDLE] FAIL: OS 3-chunk additive sum mismatch!");
        return FL_ERR_OS_SUM_MISMATCH;
    }

    pkg->cfg_bytes = cfg_storage;
    pkg->cfg_crc32 = crc32_update(0xFFFFFFFFu, cfg_storage, AZ_SECTOR_SIZE) ^ 0xFFFFFFFFu;
    sha256_init(&cfg_sha);
    sha256_update(&cfg_sha, cfg_storage, AZ_SECTOR_SIZE);
    sha256_final(&cfg_sha, pkg->cfg_sha256);

    wcopy(pkg->os_path, bundle_path, 260u);
    pkg->os_offset = ah.os_offset;
    pkg->os_size   = ah.os_size;
    pkg->os_crc32  = os_crc ^ 0xFFFFFFFFu;
    sha256_final(&os_sha, pkg->os_sha256);

    if (ah.logo_size > 0u) {
        rc = logo_header_validate(logo_hdr, ah.logo_size);
        if (rc != FL_OK) {
            log_raw("[BUNDLE] FAIL: logo BMP invalid rc="); log_hex32((U32)rc); log_nl();
            return rc;
        }
        wcopy(pkg->logo_path, bundle_path, 260u);
        pkg->has_logo    = 1;
        pkg->logo_offset = ah.logo_offset;
        pkg->logo_size   = ah.logo_size;
        pkg->logo_crc32  = logo_crc ^ 0xFFFFFFFFu;
    }

    log_raw("[BUNDLE] PASS: payload validated os_size="); log_hex32(pkg->os_size);
    log_raw(" os_crc32="); log_hex32(pkg->os_crc32);
    log_raw(" logo_size="); log_hex32(pkg->logo_size); log_nl();
    return FL_OK;
}

/* ---- Mode 5: /verify-sig <bundle.azfw> (Offline Ed25519 + Payload Check, 0 Disk Opens) ---- */
static FlashErr run_verify_sig(const W *bundle_path) {
    FlashPackage pkg;
    FlashErr rc;

    log_line("=== MODE: /verify-sig (ED25519 SIGNATURE VERIFY, ZERO DISK OPENS) ===");
    ui_status(LIT("Verifying .azfw Ed25519 signature..."));

    rc = verify_and_load_bundle(bundle_path, g_cfg_buf, &pkg);
    if (rc != FL_OK) return rc;

    log_line("[VERIFY-SIG] PASS: .azfw signature & payload valid (0 disk opens, 0 writes).");
    return FL_OK;
}

/* ---- Mode 6: /flash-bundle <bundle.azfw> (Ed25519 Verify BEFORE Opening DSK1:) ---- */
static FlashErr run_flash_bundle(const W *bundle_path) {
    FlashPackage pkg;
    H disk;
    FlashErr rc;

    log_line("=== MODE: /flash-bundle (ED25519-VERIFIED ATOMIC BUNDLE FLASH) ===");
    ui_status(LIT("Verifying .azfw Ed25519 signature before accessing flash..."));

    /* Gate 0 (BEFORE opening DSK1:): Cryptographic Ed25519 + payload verification */
    rc = verify_and_load_bundle(bundle_path, g_cfg_buf, &pkg);
    if (rc != FL_OK) return rc;

    /* Gate 1: moviDisk.dll exact SHA-256 */
    rc = verify_movidisk_driver();
    if (rc != FL_OK) return rc;

    /* Gate 3A: Mandatory Stock Backup Gate BEFORE opening DSK1: for write */
    rc = verify_stock_backup_gate(0);
    if (rc != FL_OK) return rc;

    /* Gate 3B: Open DSK1: RW and DMPR probe current CONF/KERN */
    disk = CreateFileW(LIT("DSK1:"), GENERIC_READ_CE | GENERIC_WRITE_CE,
                       FILE_SHARE_RW_CE, 0, OPEN_EXISTING_CE, 0, 0);
    if (disk == BAD_HANDLE) {
        log_raw("[FLASH-BUNDLE] FAIL cannot open DSK1: RW err=");
        log_hex32(GetLastError()); log_nl();
        return FL_ERR_DISK_OPEN;
    }

    rc = dmpr_probe_current(disk, g_cur_cfg);
    if (rc != FL_OK) {
        CloseHandle(disk);
        return rc;
    }

    /* Phase 4: Atomic-ordered KERN -> DMPR verify -> CONF -> DMPR verify (+ optional LOGO) */
    rc = flash_package_atomic(disk, &pkg);
    CloseHandle(disk);
    if (rc == FL_OK) {
        log_line("[FLASH-BUNDLE] COMPLETE: Signed .azfw bundle flashed and verified!");
    }
    return rc;
}

/* ---- WinCE Touch GUI (800x480 Friendly, Big Buttons + Confirmation) ---- */
static void gui_enable_buttons(int enable) {
    U32 i;
    for (i = 0; i < 5u; i++) {
        if (g_btn_win[i]) EnableWindow(g_btn_win[i], enable);
    }
}

static const W *err_to_wstr(FlashErr rc) {
    switch (rc) {
        case FL_OK:                   return LIT("SUCCESS (0). See \\DiskB\\AzeraFlasher.log.");
        case FL_ERR_DRIVER_OPEN:      return LIT("ERROR: Cannot open \\Windows\\moviDisk.dll.");
        case FL_ERR_DRIVER_MISMATCH:  return LIT("REFUSED: moviDisk.dll SHA-256 mismatch!");
        case FL_ERR_CFG_MAGIC:        return LIT("REFUSED: Invalid GFCB magic.");
        case FL_ERR_CFG_CHECKSUM:     return LIT("REFUSED: Invalid GFCB checksum.");
        case FL_ERR_CFG_SPAN:         return LIT("REFUSED: Invalid or oversized OS span (>26 MiB).");
        case FL_ERR_OS_ECEC:          return LIT("REFUSED: Missing ECEC ROM signature.");
        case FL_ERR_OS_SUM_MISMATCH:  return LIT("REFUSED: OS 3-chunk checksum mismatch.");
        case FL_ERR_NO_STOCK_BACKUP:  return LIT("REFUSED: Verified stock backup missing in \\DiskB\\AZERA-RESTORE!");
        case FL_ERR_KERN_VERIFY_FAIL:    return LIT("CRITICAL: KERN readback mismatch! CONF NOT written.");
        case FL_ERR_CONF_VERIFY_FAIL:    return LIT("CRITICAL: CONF readback mismatch!");
        case FL_ERR_BUNDLE_OPEN:         return LIT("ERROR: Cannot open .azfw bundle file.");
        case FL_ERR_BUNDLE_HEADER:       return LIT("REFUSED: Malformed .azfw bundle header.");
        case FL_ERR_BUNDLE_KEY_MISMATCH: return LIT("REFUSED: .azfw signing key fingerprint mismatch!");
        case FL_ERR_BUNDLE_SIG_INVALID:  return LIT("REFUSED: .azfw Ed25519 signature INVALID!");
        default:                         return LIT("FAILED. Check \\DiskB\\AzeraFlasher.log for details.");
    }
}

static int gui_wnd_proc(H hwnd, U32 msg, U32 wp, U32 lp) {
    if (msg == 0x0010u /* WM_CLOSE */) {
        if (!g_busy) {
            DestroyWindow(hwnd);
            PostQuitMessage(0);
        }
        return 0;
    }
    if (msg == 0x0002u /* WM_DESTROY */) {
        PostQuitMessage(0);
        return 0;
    }
    if (msg == 0x0111u /* WM_COMMAND */ && !g_busy) {
        U32 id = wp & 0xFFFFu;
        FlashErr rc = FL_OK;
        if (id == ID_BTN_EXIT) {
            DestroyWindow(hwnd);
            PostQuitMessage(0);
            return 0;
        }
        if (id == ID_BTN_FLASH) {
            if (MessageBoxW(hwnd,
                    LIT("Flash custom OS from \\DiskB\\AZERA-FLASH?\r\nDo NOT turn off ignition during flashing!"),
                    LIT("Confirm Custom Flash"), MB_YESNO_CE | MB_ICONWARN_CE) != IDYES_CE) {
                return 0;
            }
        } else if (id == ID_BTN_RESTORE) {
            if (MessageBoxW(hwnd,
                    LIT("Restore STOCK OS from \\DiskB\\AZERA-RESTORE?\r\nDo NOT turn off ignition during restore!"),
                    LIT("Confirm Stock Restore"), MB_YESNO_CE | MB_ICONWARN_CE) != IDYES_CE) {
                return 0;
            }
        }
        g_busy = 1;
        gui_enable_buttons(0);
        if (id == ID_BTN_VERIFY)       rc = run_verify(g_pkg_dir);
        else if (id == ID_BTN_BACKUP)  rc = run_backup();
        else if (id == ID_BTN_FLASH)   rc = run_flash(g_pkg_dir);
        else if (id == ID_BTN_RESTORE) rc = run_restore();
        ui_status(err_to_wstr(rc));
        MessageBoxW(hwnd, err_to_wstr(rc), LIT("AzeraFlasher"), MB_OK_CE);
        gui_enable_buttons(1);
        g_busy = 0;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static FlashErr run_gui(H hInst) {
    WNDCLASSW_CE wc;
    MSG_CE msg;

    g_gui_mode = 1;
    fl_zero(&wc, (U32)sizeof(wc));
    wc.proc = (void *)gui_wnd_proc;
    wc.instance = hInst;
    wc.brush = (H)6;
    wc.name = LIT("AzeraFlasherTouchUI");
    if (!RegisterClassW(&wc)) return FL_ERR_ARGS;

    g_main_win = CreateWindowExW(0, wc.name, LIT("AzeraFlasher - Safe OMAP3530 Firmware Utility"),
                                 0x10C00000u, 20, 15, 760, 445, 0, 0, hInst, 0);
    if (!g_main_win) return FL_ERR_ARGS;

    g_stat_win = CreateWindowExW(0, LIT("STATIC"),
                                 LIT("Ready. Select an action. Log: \\DiskB\\AzeraFlasher.log"),
                                 0x50000000u, 20, 15, 710, 75, g_main_win, 0, hInst, 0);

    g_btn_win[0] = CreateWindowExW(0, LIT("BUTTON"), LIT("VERIFY PACKAGE (DRY RUN)"),
                                   0x50000000u, 20, 105, 345, 95, g_main_win, (H)ID_BTN_VERIFY, hInst, 0);
    g_btn_win[1] = CreateWindowExW(0, LIT("BUTTON"), LIT("BACKUP STOCK TO USB"),
                                   0x50000000u, 385, 105, 345, 95, g_main_win, (H)ID_BTN_BACKUP, hInst, 0);
    g_btn_win[2] = CreateWindowExW(0, LIT("BUTTON"), LIT("FLASH CUSTOM FIRMWARE"),
                                   0x50000000u, 20, 220, 345, 95, g_main_win, (H)ID_BTN_FLASH, hInst, 0);
    g_btn_win[3] = CreateWindowExW(0, LIT("BUTTON"), LIT("RESTORE STOCK FIRMWARE"),
                                   0x50000000u, 385, 220, 345, 95, g_main_win, (H)ID_BTN_RESTORE, hInst, 0);
    g_btn_win[4] = CreateWindowExW(0, LIT("BUTTON"), LIT("EXIT"),
                                   0x50000000u, 230, 335, 290, 65, g_main_win, (H)ID_BTN_EXIT, hInst, 0);

    ShowWindow(g_main_win, 5);
    while (GetMessageW(&msg, 0, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return FL_OK;
}

/* ---- Command-Line Parser & Entry Point ---- */
enum {
    MODE_GUI          = 0,
    MODE_VERIFY       = 1,
    MODE_FLASH        = 2,
    MODE_RESTORE      = 3,
    MODE_BACKUP       = 4,
    MODE_VERIFY_SIG   = 5,
    MODE_FLASH_BUNDLE = 6,
    MODE_AUTO         = 7
};

static U32 parse_path_arg(const W *cmd, U32 start, W *dst, U32 cap) {
    U32 p = start, k = 0u;
    if (cmd[p] == (W)'=') p++;
    else { while (cmd[p] == (W)' ' || cmd[p] == (W)'\t') p++; }
    if (cmd[p] == (W)'"') {
        p++;
        while (cmd[p] && cmd[p] != (W)'"' && k + 1u < cap) dst[k++] = cmd[p++];
        if (cmd[p] == (W)'"') p++;
    } else {
        while (cmd[p] && cmd[p] != (W)' ' && cmd[p] != (W)'\t' && k + 1u < cap) {
            dst[k++] = cmd[p++];
        }
    }
    dst[k] = 0;
    return p;
}

static int parse_cmdline(const W *cmd) {
    int mode = MODE_GUI;
    U32 i = 0;

    wcopy(g_pkg_dir, LIT("\\DiskB\\AZERA-FLASH"), 260u);
    g_bundle_path[0] = 0;
    if (!cmd) return mode;

    while (cmd[i]) {
        while (cmd[i] == (W)' ' || cmd[i] == (W)'\t') i++;
        if (!cmd[i]) break;

        if (cmd[i] == (W)'/' || cmd[i] == (W)'-') {
            const W *tok = &cmd[i + 1u];
            if (wmatch_ci(tok, "verify-sig")) {
                mode = MODE_VERIFY_SIG;
                i = parse_path_arg(cmd, i + 11u, g_bundle_path, 260u);
                continue;
            } else if (wmatch_ci(tok, "flash-bundle")) {
                mode = MODE_FLASH_BUNDLE;
                i = parse_path_arg(cmd, i + 13u, g_bundle_path, 260u);
                continue;
            } else if (wmatch_ci(tok, "verify"))  mode = MODE_VERIFY;
            else if (wmatch_ci(tok, "flash"))     mode = MODE_FLASH;
            else if (wmatch_ci(tok, "restore"))   mode = MODE_RESTORE;
            else if (wmatch_ci(tok, "backup"))    mode = MODE_BACKUP;
            else if (wmatch_ci(tok, "auto"))      mode = MODE_AUTO;
            else if (wmatch_ci(tok, "dir")) {
                i = parse_path_arg(cmd, i + 4u, g_pkg_dir, 260u);
                continue;
            }
        }
        while (cmd[i] && cmd[i] != (W)' ' && cmd[i] != (W)'\t') i++;
    }
    return mode;
}

EXPORT void AzeraFlasherEntry(H hInst, H hPrev, const W *lpCmdLine, int nCmdShow) {
    const W *cmd;
    int mode;
    FlashErr rc;
    (void)hPrev;
    (void)nCmdShow;

    crc32_init_table();
    log_open();
    log_line("------------------------------------------------------------");
    log_line("AzeraFlasher v1.1 (Cortex-A8 ARMv7 CE, IOCTL 0xBBD + Ed25519)");

    cmd = (lpCmdLine && lpCmdLine[0]) ? lpCmdLine : GetCommandLineW();
    mode = parse_cmdline(cmd);

    log_raw("[INIT] mode="); log_hex32((U32)mode);
    if (mode == MODE_VERIFY_SIG || mode == MODE_FLASH_BUNDLE) {
        log_raw(" bundle="); log_wstr(g_bundle_path); log_nl();
    } else {
        log_raw(" pkg_dir="); log_wstr(g_pkg_dir); log_nl();
    }

    if (mode == MODE_VERIFY)            rc = run_verify(g_pkg_dir);
    else if (mode == MODE_FLASH)        rc = run_flash(g_pkg_dir);
    else if (mode == MODE_RESTORE)      rc = run_restore();
    else if (mode == MODE_BACKUP)       rc = run_backup();
    else if (mode == MODE_VERIFY_SIG)   rc = run_verify_sig(g_bundle_path);
    else if (mode == MODE_FLASH_BUNDLE) rc = run_flash_bundle(g_bundle_path);
    else if (mode == MODE_AUTO) {
        W auto_bundle[260];
        wjoin(auto_bundle, 260u, g_pkg_dir, LIT("update.azfw"));
        if (GetFileAttributesW(auto_bundle) != 0xFFFFFFFFu) {
            rc = run_flash_bundle(auto_bundle);
        } else {
            rc = run_flash(g_pkg_dir);
        }
    }
    else                                rc = run_gui(hInst ? hInst : GetModuleHandleW(0));

    log_raw("[EXIT] rc="); log_hex32((U32)rc); log_nl();
    log_close();
    ExitThread((U32)rc);
}
