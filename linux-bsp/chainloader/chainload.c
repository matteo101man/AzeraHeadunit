/* SPDX-License-Identifier: GPL-2.0-only
 *
 * chainload.c — HaRET-style WinCE 6.0 -> ARMv7 Linux Chainloader
 * Target: 2013 Hyundai Azera HG (TI OMAP3530, 256 MiB SDRAM @ 0x80000000..0x90000000)
 *
 * Loads:
 *   1. \DiskB\AZERA-LINUX\zImage                    (fallback: \DiskA3\AZERA-LINUX\zImage)
 *   2. \DiskB\AZERA-LINUX\omap3-hyundai-azera-hg.dtb (fallback: \DiskA3\AZERA-LINUX\omap3-hyundai-azera-hg.dtb)
 *
 * Validates ARM zImage magic (0x016F2818 @ +0x24), FDT magic (0xD00DFEED BE @ +0x00),
 * DTB totalsize, and SDRAM placement before invoking the ARMv7 physical-mode
 * trampoline in boot_stub.S (which never touches EBOOT or moviNAND boot blocks).
 */

#include <stdint.h>

/* ---- Verified Azera OMAP3530 SDRAM & Linux ARM Boot ABI Constants ---- */
#define AZERA_SDRAM_BASE         0x80000000U
#define AZERA_SDRAM_SIZE         0x10000000U /* 256 MiB verified OEMAddressTable */
#define AZERA_SDRAM_END          (AZERA_SDRAM_BASE + AZERA_SDRAM_SIZE)

#define AZERA_ZIMAGE_LOAD_PA     0x85000000U /* 80 MiB offset: zero overlap with 23 MiB Image (0x80008000), VRAM (0x84000000), DTB (0x86000000) & WinCE AllocPhysMem */
#define AZERA_DTB_LOAD_PA        0x86000000U /* 96 MiB offset: clear of 23 MiB decompressed Image, VRAM & U-Boot */
#define AZERA_ARM_DT_MACH_TYPE   0xFFFFFFFFU /* Device Tree boot ABI */

#define AZERA_ZIMAGE_MAGIC_OFF   0x24U
#define AZERA_ZIMAGE_MAGIC       0x016F2818U /* Little-endian ARM zImage magic */
#define AZERA_ZIMAGE_MIN_SIZE    0x30U
#define AZERA_ZIMAGE_MAX_SIZE    0x00C00000U /* 12 MiB max (fits below 0x81000000) */

#define AZERA_FDT_MAGIC_BE       0xD00DFEEDU /* Big-endian Flattened Device Tree magic */
#define AZERA_DTB_MIN_SIZE       40U         /* sizeof(struct fdt_header) */
#define AZERA_DTB_MAX_SIZE       0x00200000U /* 2 MiB max */

/* Error codes */
#define ERR_OK                   0
#define ERR_ZIMAGE_MISSING       1
#define ERR_ZIMAGE_SIZE          2
#define ERR_ZIMAGE_MAGIC         3
#define ERR_DTB_MISSING          4
#define ERR_DTB_SIZE             5
#define ERR_DTB_MAGIC            6
#define ERR_DTB_TOTALSIZE        7
#define ERR_LAYOUT_INVALID       8
#define ERR_ALLOC_FAILED         9
#define ERR_READ_FAILED          10
#define ERR_STUB_FAILED          11

/* WinCE constants */
#define INVALID_HANDLE_VALUE     ((void *)(uintptr_t)0xFFFFFFFFU)
#define INVALID_FILE_SIZE        0xFFFFFFFFU
#define GENERIC_READ             0x80000000U
#define GENERIC_WRITE            0x40000000U
#define FILE_SHARE_READ          0x00000001U
#define FILE_SHARE_WRITE         0x00000002U
#define OPEN_EXISTING            3U
#define OPEN_ALWAYS              4U
#define FILE_ATTRIBUTE_NORMAL    0x00000080U
#define FILE_FLAG_WRITE_THROUGH  0x80000000U
#define FILE_END                 2U

#define MEM_RESERVE              0x00002000U
#define MEM_RELEASE              0x00008000U
#define PAGE_NOACCESS            0x00000001U
#define PAGE_READWRITE           0x00000004U
#define PAGE_EXECUTE_READWRITE   0x00000040U
#define PAGE_NOCACHE             0x00000200U
#define PAGE_PHYSICAL            0x00000400U
#define CACHE_SYNC_ALL           0x00000007U

/* ---- 100% coredll-exports.json-verified WinCE API imports ---- */
extern void    *CreateFileW(const uint16_t *name, uint32_t access, uint32_t share,
                            void *sa, uint32_t disp, uint32_t flags, void *tmpl);
extern uint32_t GetFileSize(void *handle, uint32_t *high);
extern int32_t  ReadFile(void *handle, void *buf, uint32_t nbytes,
                         uint32_t *nread, void *ovl);
extern int32_t  WriteFile(void *handle, const void *buf, uint32_t nbytes,
                          uint32_t *nwritten, void *ovl);
extern int32_t  FlushFileBuffers(void *handle);
extern uint32_t SetFilePointer(void *handle, int32_t dist, int32_t *dist_hi, uint32_t method);
extern int32_t  CloseHandle(void *handle);
extern uint32_t GetLastError(void);
extern void    *AllocPhysMem(uint32_t cbSize, uint32_t fdwProtect,
                             uint32_t dwAlignmentMask, uint32_t dwFlags,
                             uint32_t *pPhysicalAddress);
extern int32_t  FreePhysMem(void *lpvAddress);
extern void    *VirtualAlloc(void *lpAddress, uint32_t dwSize,
                             uint32_t flAllocationType, uint32_t flProtect);
extern int32_t  VirtualCopy(void *lpvDest, void *lpvSrc, uint32_t cbSize,
                            uint32_t fdwProtect);
extern int32_t  VirtualFree(void *lpAddress, uint32_t dwSize, uint32_t dwFreeType);
extern void     CacheRangeFlush(void *pAddr, uint32_t dwLength, uint32_t dwFlags);
extern int32_t  SetKMode(int32_t fMode);
extern uint32_t SetProcPermissions(uint32_t newperms);
extern void     NKDbgPrintfW(const uint16_t *fmt, ...);
extern void     Sleep(uint32_t dwMilliseconds);
#ifndef AZERA_CHAINLOAD_KERNEL_DRV
extern void    *RegisterDevice(const uint16_t *lpszType, uint32_t dwIndex,
                               const uint16_t *lpszLib, uint32_t dwInfo);
extern int32_t  DeregisterDevice(void *hDevice);
extern int32_t  DeviceIoControl(void *hDevice, uint32_t dwIoControlCode,
                                const void *lpInBuf, uint32_t nInBufSize,
                                void *lpOutBuf, uint32_t nOutBufSize,
                                uint32_t *lpBytesReturned, void *lpOverlapped);
#endif

/* Trampoline symbols defined in boot_stub.S (no '(' -> not treated as coredll import) */
extern const uint8_t azera_boot_stub_start[];
extern const uint8_t azera_boot_stub_end[];

typedef struct {
    uint32_t zimage_src_pa;
    uint32_t zimage_dst_pa;
    uint32_t zimage_size;
    uint32_t dtb_src_pa;
    uint32_t dtb_dst_pa;
    uint32_t dtb_size;
    uint32_t stub_pa;
    uint32_t mach_type;
} azera_boot_params_t;

typedef void (*azera_trampoline_fn)(const azera_boot_params_t *params);

static uint32_t read_le32(const uint8_t *p)
{
    return ((uint32_t)p[0]) |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) |
           ((uint32_t)p[3]);
}

static void copy_bytes(uint8_t *dst, const uint8_t *src, uint32_t len)
{
    uint32_t i;
    for (i = 0; i < len; ++i)
        dst[i] = src[i];
}

/* ---- Best-effort persistent ASCII log (\DiskB\AzeraChainload.log) ---- */
static void *g_logh = INVALID_HANDLE_VALUE;

static void log_open(void)
{
    static const uint16_t kLogPath[] = u"\\DiskB\\AzeraChainload.log";
    g_logh = CreateFileW(kLogPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                         (void *)0, OPEN_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, (void *)0);
    if (g_logh != INVALID_HANDLE_VALUE) {
        (void)SetFilePointer(g_logh, 0, (int32_t *)0, FILE_END);
    }
}

static void log_close(void)
{
    if (g_logh != INVALID_HANDLE_VALUE) {
        (void)FlushFileBuffers(g_logh);
        (void)CloseHandle(g_logh);
        g_logh = INVALID_HANDLE_VALUE;
    }
}

static void log_raw(const char *s)
{
    uint32_t n = 0U, written = 0U;
    if (g_logh == INVALID_HANDLE_VALUE || !s)
        return;
    while (s[n])
        ++n;
    if (n)
        (void)WriteFile(g_logh, s, n, &written, (void *)0);
}

static void log_nl(void)
{
    log_raw("\r\n");
    if (g_logh != INVALID_HANDLE_VALUE)
        (void)FlushFileBuffers(g_logh);
}

static void log_line(const char *s)
{
    log_raw(s);
    log_nl();
}

static void log_hex32(uint32_t v)
{
    static const char hex[16] = "0123456789ABCDEF";
    char buf[11];
    uint32_t i;
    buf[0] = '0';
    buf[1] = 'x';
    for (i = 0U; i < 8U; ++i) {
        buf[2U + i] = hex[(v >> (28U - i * 4U)) & 0xFU];
    }
    buf[10] = '\0';
    log_raw(buf);
}

static void log_u32(uint32_t v)
{
    char rev[12];
    char buf[12];
    uint32_t n = 0U, i;
    if (v == 0U) {
        log_raw("0");
        return;
    }
    while (v > 0U && n < 10U) {
        uint32_t q = v / 10U;
        uint32_t r = v - q * 10U;
        rev[n++] = (char)('0' + r);
        v = q;
    }
    for (i = 0U; i < n; ++i)
        buf[i] = rev[n - 1U - i];
    buf[n] = '\0';
    log_raw(buf);
}

static void log_i32(int32_t v)
{
    if (v < 0) {
        log_raw("-");
        log_u32((uint32_t)(-(v + 1)) + 1U);
    } else {
        log_u32((uint32_t)v);
    }
}

static int32_t finish_error(int32_t rc)
{
    log_raw("[AzeraChainload] EXIT rc=");
    log_i32(rc);
    log_nl();
    log_close();
    return rc;
}

/* ---- Pure validation helpers (directly unit-tested in Unicorn ARM) ---- */

int32_t azera_validate_zimage(const uint8_t *buf, uint32_t size)
{
    uint32_t magic;
    uint32_t zstart;
    uint32_t zend;

    if (!buf || size < AZERA_ZIMAGE_MIN_SIZE || size > AZERA_ZIMAGE_MAX_SIZE)
        return ERR_ZIMAGE_SIZE;

    magic = read_le32(buf + AZERA_ZIMAGE_MAGIC_OFF);
    if (magic != AZERA_ZIMAGE_MAGIC)
        return ERR_ZIMAGE_MAGIC;

    zstart = read_le32(buf + 0x28U);
    zend   = read_le32(buf + 0x2CU);
    if (zend != 0U && zend <= zstart)
        return ERR_ZIMAGE_SIZE;

    return ERR_OK;
}

int32_t azera_validate_dtb(const uint8_t *buf, uint32_t size)
{
    uint32_t magic;
    uint32_t totalsize;

    if (!buf || size < AZERA_DTB_MIN_SIZE || size > AZERA_DTB_MAX_SIZE)
        return ERR_DTB_SIZE;

    magic = read_be32(buf);
    if (magic != AZERA_FDT_MAGIC_BE)
        return ERR_DTB_MAGIC;

    totalsize = read_be32(buf + 4U);
    if (totalsize < AZERA_DTB_MIN_SIZE || totalsize > size)
        return ERR_DTB_TOTALSIZE;

    return ERR_OK;
}

static int32_t range_in_sdram(uint32_t base, uint32_t size)
{
    if (size == 0U)
        return 0;
    if (base < AZERA_SDRAM_BASE)
        return 0;
    if (base > AZERA_SDRAM_END || size > (AZERA_SDRAM_END - base))
        return 0;
    return 1;
}

static int32_t ranges_overlap(uint32_t a_base, uint32_t a_size,
                              uint32_t b_base, uint32_t b_size)
{
    uint32_t a_end = a_base + a_size;
    uint32_t b_end = b_base + b_size;
    return (a_base < b_end) && (b_base < a_end);
}

int32_t azera_validate_boot_layout(const azera_boot_params_t *p)
{
    if (!p)
        return ERR_LAYOUT_INVALID;
    if (p->zimage_dst_pa != AZERA_ZIMAGE_LOAD_PA)
        return ERR_LAYOUT_INVALID;
    if (p->dtb_dst_pa != AZERA_DTB_LOAD_PA)
        return ERR_LAYOUT_INVALID;
    if (p->mach_type != AZERA_ARM_DT_MACH_TYPE)
        return ERR_LAYOUT_INVALID;
    if (p->zimage_size < AZERA_ZIMAGE_MIN_SIZE || p->zimage_size > AZERA_ZIMAGE_MAX_SIZE)
        return ERR_ZIMAGE_SIZE;
    if (p->dtb_size < AZERA_DTB_MIN_SIZE || p->dtb_size > AZERA_DTB_MAX_SIZE)
        return ERR_DTB_SIZE;

    if (!range_in_sdram(p->zimage_src_pa, p->zimage_size) ||
        !range_in_sdram(p->zimage_dst_pa, p->zimage_size) ||
        !range_in_sdram(p->dtb_src_pa, p->dtb_size) ||
        !range_in_sdram(p->dtb_dst_pa, p->dtb_size) ||
        !range_in_sdram(p->stub_pa, 4096U))
        return ERR_LAYOUT_INVALID;

    /* Destinations must not overlap each other or the trampoline page */
    if (ranges_overlap(p->zimage_dst_pa, p->zimage_size, p->dtb_dst_pa, p->dtb_size))
        return ERR_LAYOUT_INVALID;
    if (ranges_overlap(p->stub_pa, 4096U, p->zimage_dst_pa, p->zimage_size))
        return ERR_LAYOUT_INVALID;
    if (ranges_overlap(p->stub_pa, 4096U, p->dtb_dst_pa, p->dtb_size))
        return ERR_LAYOUT_INVALID;
    /* zImage copy must not clobber dtb_src before DTB is copied */
    if (ranges_overlap(p->zimage_dst_pa, p->zimage_size, p->dtb_src_pa, p->dtb_size))
        return ERR_LAYOUT_INVALID;

    return ERR_OK;
}

/* ---- File loader into contiguous physical SDRAM ---- */

static int32_t load_file_phys(const uint16_t *primary_path,
                              const uint16_t *fallback_path,
                              uint32_t min_size, uint32_t max_size,
                              int32_t err_missing, int32_t err_size,
                              void **out_va, uint32_t *out_pa, uint32_t *out_size,
                              int32_t *out_used_fallback)
{
    void *h;
    uint32_t fsize;
    uint32_t hi = 0U;
    void *va;
    uint32_t pa = 0U;
    uint32_t total = 0U;
    int32_t used_fb = 0;

    h = CreateFileW(primary_path, GENERIC_READ, FILE_SHARE_READ,
                    (void *)0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, (void *)0);
    if (h == INVALID_HANDLE_VALUE && fallback_path) {
        h = CreateFileW(fallback_path, GENERIC_READ, FILE_SHARE_READ,
                        (void *)0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, (void *)0);
        if (h != INVALID_HANDLE_VALUE)
            used_fb = 1;
    }
    if (h == INVALID_HANDLE_VALUE)
        return err_missing;

    fsize = GetFileSize(h, &hi);
    if (fsize == INVALID_FILE_SIZE || hi != 0U || fsize < min_size || fsize > max_size) {
        CloseHandle(h);
        return err_size;
    }

    va = AllocPhysMem(fsize, PAGE_READWRITE | PAGE_NOCACHE, 0U, 0U, &pa);
    if (!va || pa == 0U) {
        CloseHandle(h);
        return ERR_ALLOC_FAILED;
    }

    while (total < fsize) {
        uint32_t got = 0U;
        uint32_t chunk = fsize - total;
        if (chunk > 65536U)
            chunk = 65536U;
        if (!ReadFile(h, (uint8_t *)va + total, chunk, &got, (void *)0) || got == 0U) {
            FreePhysMem(va);
            CloseHandle(h);
            return ERR_READ_FAILED;
        }
        total += got;
    }

    CloseHandle(h);
    *out_va = va;
    *out_pa = pa;
    *out_size = fsize;
    if (out_used_fallback)
        *out_used_fallback = used_fb;
    return ERR_OK;
}

static void log_hw_regs_snapshot(void)
{
    /* Best-effort read-only snapshot of OMAP3530 PRCM & DISPC registers into
     * AzeraChainload.log before handoff (only runs in real kernel driver). */
#ifdef AZERA_CHAINLOAD_KERNEL_DRV
    void *cm_va;
    void *dss_va;
    cm_va = VirtualAlloc((void *)0, 4096U, MEM_RESERVE, PAGE_NOACCESS);
    if (cm_va) {
        if (VirtualCopy(cm_va, (void *)(uintptr_t)(0x48004000U >> 8), 4096U,
                        PAGE_READWRITE | PAGE_NOCACHE | PAGE_PHYSICAL)) {
            volatile const uint32_t *cm = (volatile const uint32_t *)cm_va;
            log_raw("[AzeraChainload] HW PRCM: ICLKEN1_CORE="); log_hex32(cm[0xA10U / 4U]);
            log_raw(" IDLEST1_CORE="); log_hex32(cm[0xA20U / 4U]);
            log_raw(" IDLEST_WKUP="); log_hex32(cm[0xC20U / 4U]);
            log_raw(" IDLEST_DSS="); log_hex32(cm[0xE20U / 4U]);
            log_raw(" CLKSEL_DSS="); log_hex32(cm[0xE40U / 4U]);
            log_nl();
        }
        VirtualFree(cm_va, 0U, MEM_RELEASE);
    }
    cm_va = VirtualAlloc((void *)0, 4096U, MEM_RESERVE, PAGE_NOACCESS);
    if (cm_va) {
        if (VirtualCopy(cm_va, (void *)(uintptr_t)(0x48005000U >> 8), 4096U,
                        PAGE_READWRITE | PAGE_NOCACHE | PAGE_PHYSICAL)) {
            volatile const uint32_t *cm = (volatile const uint32_t *)cm_va;
            log_raw("[AzeraChainload] HW PER: FCLKEN_PER="); log_hex32(cm[0x00U / 4U]);
            log_raw(" ICLKEN_PER="); log_hex32(cm[0x10U / 4U]);
            log_raw(" IDLEST_PER="); log_hex32(cm[0x20U / 4U]);
            log_nl();
        }
        VirtualFree(cm_va, 0U, MEM_RELEASE);
    }
    dss_va = VirtualAlloc((void *)0, 4096U, MEM_RESERVE, PAGE_NOACCESS);
    if (dss_va) {
        if (VirtualCopy(dss_va, (void *)(uintptr_t)(0x48050000U >> 8), 4096U,
                        PAGE_READWRITE | PAGE_NOCACHE | PAGE_PHYSICAL)) {
            volatile const uint32_t *d = (volatile const uint32_t *)dss_va;
            log_raw("[AzeraChainload] HW DISPC: CTRL="); log_hex32(d[0x440U / 4U]);
            log_raw(" CFG="); log_hex32(d[0x444U / 4U]);
            log_raw(" DIV="); log_hex32(d[0x470U / 4U]);
            log_raw(" BA0="); log_hex32(d[0x480U / 4U]);
            log_raw(" ROWINC="); log_hex32(d[0x4ACU / 4U]);
            log_raw(" TBLBA="); log_hex32(d[0x4B8U / 4U]);
            log_nl();
        }
        VirtualFree(dss_va, 0U, MEM_RELEASE);
    }
#endif
}

#define AZERA_RAMLOG_PA1         0x84200000U /* 256 KiB in VRAM tail (survives warm reset) */
/* WinCE 6.0 ARM OEMAddressTable[0] statically maps PA 0x80000000..0x8FFFFFFF to
 * cached KVA 0x84000000..0x93FFFFFF and uncached KVA 0xA4000000..0xB3FFFFFF.
 * PA 0x84200000 (inside active 4 MiB VRAM) is already mapped at uncached KVA 0xA8200000
 * with ZERO VirtualAlloc/VirtualCopy calls and NEVER touches DSP-firewalled 0x8F800000! */
#define AZERA_RAMLOG_KVA_UNCACHED 0xA8200000U
#define AZERA_RAMLOG_SIZE        0x00040000U /* 256 KiB */
#define AZERA_RAMLOG_HDR_SZ      16U
#define AZERA_RAMLOG_CAP         (AZERA_RAMLOG_SIZE - AZERA_RAMLOG_HDR_SZ)
#define AZERA_RAMLOG_MAGIC       0x474C5A41U /* "AZLG" LE */
#define IOCTL_AZERA_CHAINLOAD_OP 0x00802000U
#define IOCTL_AZERA_DUMP_RAMLOG  0x00802004U

#ifdef AZERA_CHAINLOAD_KERNEL_DRV
static int32_t azera_dump_ramlog_kernel(void)
{
    static const uint16_t kPanicLogUsb[] = u"\\DiskB\\AzeraLinuxPanic.log";
    static const uint16_t kPanicLogFb[]  = u"\\DiskA3\\AzeraLinuxPanic.log";
    volatile uint32_t *hdr = (volatile uint32_t *)(uintptr_t)AZERA_RAMLOG_KVA_UNCACHED;
    volatile const uint8_t *base = (volatile const uint8_t *)(uintptr_t)AZERA_RAMLOG_KVA_UNCACHED;
    uint32_t magic, ver, len;
    void *hf;
    uint32_t written = 0U, off = 0U;
    uint8_t chunk[512];

    magic = hdr[0];
    ver   = hdr[1];
    len   = hdr[3];

    if (magic != AZERA_RAMLOG_MAGIC || ver != 1U || len == 0U || len > AZERA_RAMLOG_CAP)
        return 0;

    hf = CreateFileW(kPanicLogUsb, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                     (void *)0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH,
                     (void *)0);
    if (hf == INVALID_HANDLE_VALUE) {
        hf = CreateFileW(kPanicLogFb, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                         (void *)0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH,
                         (void *)0);
    }
    if (hf != INVALID_HANDLE_VALUE) {
        static const char kHdr[]    = "\r\n================ AZERA LINUX PERSISTENT RAMLOG (PA=0x84200000) ================\r\n";
        static const char kFooter[] = "\r\n================ END AZERA LINUX RAMLOG ================\r\n";
        SetFilePointer(hf, 0, (int32_t *)0, FILE_END);
        WriteFile(hf, kHdr, (uint32_t)(sizeof(kHdr) - 1U), &written, (void *)0);

        while (off < len) {
            uint32_t n = len - off;
            uint32_t i;
            volatile const uint8_t *src = base + AZERA_RAMLOG_HDR_SZ + off;
            if (n > sizeof(chunk))
                n = sizeof(chunk);
            for (i = 0U; i < n; i++)
                chunk[i] = src[i];
            WriteFile(hf, chunk, n, &written, (void *)0);
            off += n;
        }
        WriteFile(hf, kFooter, (uint32_t)(sizeof(kFooter) - 1U), &written, (void *)0);
        FlushFileBuffers(hf);
        CloseHandle(hf);
    }

    /* Clear magic after capture so stale logs are not re-dumped */
    hdr[0] = 0U;
    return (int32_t)len;
}
#endif

/* ---- Core kernel-mode chainloader execution (shared by ACL1: driver & fallback) ---- */

static int32_t azera_chainload_exec_kernel(void)
{
    static const uint16_t kZImagePrimary[] = u"\\DiskB\\AZERA-LINUX\\zImage";
    static const uint16_t kZImageFallback[] = u"\\DiskA3\\AZERA-LINUX\\zImage";
    static const uint16_t kDtbPrimary[] = u"\\DiskB\\AZERA-LINUX\\omap3-hyundai-azera-hg.dtb";
    static const uint16_t kDtbFallback[] = u"\\DiskA3\\AZERA-LINUX\\omap3-hyundai-azera-hg.dtb";

    void *zimg_va = (void *)0;
    uint32_t zimg_pa = 0U, zimg_size = 0U;
    void *dtb_va = (void *)0;
    uint32_t dtb_pa = 0U, dtb_size = 0U;
    void *stub_va = (void *)0;
    uint32_t stub_pa = 0U;
    uint32_t stub_len;
    azera_boot_params_t *params;
    void *id_va = (void *)0;
    azera_trampoline_fn jump_fn;
    int32_t used_fb = 0;
    int32_t rc;

    log_open();
    log_line("------------------------------------------------------------");
    log_line("[AzeraChainload] Startup: v1.2.9 WinCE-to-Linux ARMv7 Cortex-A8 chainloader (SVC+TTBCR+0x85M+SafeDump)");
    NKDbgPrintfW(u"[AzeraChainload] Starting v1.2.9 WinCE-to-Linux ARMv7 chainloader\r\n");

    /* 1. Load & validate zImage */
    rc = load_file_phys(kZImagePrimary, kZImageFallback,
                        AZERA_ZIMAGE_MIN_SIZE, AZERA_ZIMAGE_MAX_SIZE,
                        ERR_ZIMAGE_MISSING, ERR_ZIMAGE_SIZE,
                        &zimg_va, &zimg_pa, &zimg_size, &used_fb);
    if (rc != ERR_OK) {
        uint32_t gle = GetLastError();
        log_raw("[AzeraChainload] zImage load FAIL rc="); log_i32(rc);
        log_raw(" err="); log_u32(gle); log_nl();
        NKDbgPrintfW(u"[AzeraChainload] zImage load failed: rc=%d err=%u\r\n", rc, gle);
        return finish_error(rc);
    }
    log_raw("[AzeraChainload] zImage loaded from=");
    log_raw(used_fb ? "\\DiskA3\\AZERA-LINUX\\zImage" : "\\DiskB\\AZERA-LINUX\\zImage");
    log_raw(" size="); log_u32(zimg_size);
    log_raw(" pa="); log_hex32(zimg_pa); log_nl();

    rc = azera_validate_zimage((const uint8_t *)zimg_va, zimg_size);
    if (rc != ERR_OK) {
        log_raw("[AzeraChainload] zImage check FAIL rc="); log_i32(rc); log_nl();
        NKDbgPrintfW(u"[AzeraChainload] zImage validation failed: rc=%d\r\n", rc);
        FreePhysMem(zimg_va);
        return finish_error(rc);
    }
    log_line("[AzeraChainload] zImage check PASS (ARM magic 0x016F2818 verified)");

    /* 2. Load & validate DTB */
    used_fb = 0;
    rc = load_file_phys(kDtbPrimary, kDtbFallback,
                        AZERA_DTB_MIN_SIZE, AZERA_DTB_MAX_SIZE,
                        ERR_DTB_MISSING, ERR_DTB_SIZE,
                        &dtb_va, &dtb_pa, &dtb_size, &used_fb);
    if (rc != ERR_OK) {
        uint32_t gle = GetLastError();
        log_raw("[AzeraChainload] DTB load FAIL rc="); log_i32(rc);
        log_raw(" err="); log_u32(gle); log_nl();
        NKDbgPrintfW(u"[AzeraChainload] DTB load failed: rc=%d err=%u\r\n", rc, gle);
        FreePhysMem(zimg_va);
        return finish_error(rc);
    }
    log_raw("[AzeraChainload] DTB loaded from=");
    log_raw(used_fb ? "\\DiskA3\\AZERA-LINUX\\omap3-hyundai-azera-hg.dtb"
                    : "\\DiskB\\AZERA-LINUX\\omap3-hyundai-azera-hg.dtb");
    log_raw(" size="); log_u32(dtb_size);
    log_raw(" pa="); log_hex32(dtb_pa); log_nl();

    rc = azera_validate_dtb((const uint8_t *)dtb_va, dtb_size);
    if (rc != ERR_OK) {
        log_raw("[AzeraChainload] DTB check FAIL rc="); log_i32(rc); log_nl();
        NKDbgPrintfW(u"[AzeraChainload] DTB validation failed: rc=%d\r\n", rc);
        FreePhysMem(dtb_va);
        FreePhysMem(zimg_va);
        return finish_error(rc);
    }
    log_line("[AzeraChainload] DTB check PASS (FDT magic 0xD00DFEED & totalsize verified)");

    /* 3. Allocate 4 KiB contiguous physical trampoline page */
    stub_len = (uint32_t)((uintptr_t)azera_boot_stub_end - (uintptr_t)azera_boot_stub_start);
    if (stub_len == 0U || stub_len > 2048U) {
        log_raw("[AzeraChainload] Stub size FAIL len="); log_u32(stub_len);
        log_raw(" rc="); log_i32(ERR_STUB_FAILED); log_nl();
        FreePhysMem(dtb_va);
        FreePhysMem(zimg_va);
        return finish_error(ERR_STUB_FAILED);
    }

    stub_va = AllocPhysMem(4096U, PAGE_EXECUTE_READWRITE | PAGE_NOCACHE, 0U, 0U, &stub_pa);
    if (!stub_va || stub_pa == 0U) {
        log_raw("[AzeraChainload] Stub AllocPhysMem FAIL rc="); log_i32(ERR_ALLOC_FAILED); log_nl();
        FreePhysMem(dtb_va);
        FreePhysMem(zimg_va);
        return finish_error(ERR_ALLOC_FAILED);
    }

    /* Copy PIC trampoline and place params struct at +0x800 in the same page */
    copy_bytes((uint8_t *)stub_va, azera_boot_stub_start, stub_len);
    params = (azera_boot_params_t *)((uint8_t *)stub_va + 0x800U);
    params->zimage_src_pa = zimg_pa;
    params->zimage_dst_pa = AZERA_ZIMAGE_LOAD_PA;
    params->zimage_size   = zimg_size;
    params->dtb_src_pa    = dtb_pa;
    params->dtb_dst_pa    = AZERA_DTB_LOAD_PA;
    params->dtb_size      = dtb_size;
    params->stub_pa       = stub_pa;
    params->mach_type     = AZERA_ARM_DT_MACH_TYPE;

    rc = azera_validate_boot_layout(params);
    if (rc != ERR_OK) {
        log_raw("[AzeraChainload] Layout check FAIL rc="); log_i32(rc); log_nl();
        NKDbgPrintfW(u"[AzeraChainload] Boot layout check failed: rc=%d\r\n", rc);
        FreePhysMem(stub_va);
        FreePhysMem(dtb_va);
        FreePhysMem(zimg_va);
        return finish_error(rc);
    }

    log_raw("[AzeraChainload] Layout check PASS: zImage="); log_hex32(zimg_pa);
    log_raw("->"); log_hex32(AZERA_ZIMAGE_LOAD_PA);
    log_raw(" ("); log_u32(zimg_size); log_raw(" B) DTB="); log_hex32(dtb_pa);
    log_raw("->"); log_hex32(AZERA_DTB_LOAD_PA);
    log_raw(" ("); log_u32(dtb_size); log_raw(" B) Stub="); log_hex32(stub_pa);
    log_raw(" ("); log_u32(stub_len); log_raw(" B)"); log_nl();
    log_hw_regs_snapshot();
    log_line("[AzeraChainload] Handoff: closing log and entering ARMv7 physical-mode trampoline");
    log_close();

    NKDbgPrintfW(u"[AzeraChainload] zImage PA=0x%08X (%u B) DTB PA=0x%08X (%u B) Stub PA=0x%08X\r\n",
                 zimg_pa, zimg_size, dtb_pa, dtb_size, stub_pa);
    Sleep(50U);

    /* 4. Flush caches and enter boot_stub.S via uncached AllocPhysMem VA.
     *    boot_stub.S installs a 1:1 L1 Section identity mapping for exact stub_pa
     *    in TTBR0/TTBR1 before disabling SCTLR.M (avoiding WinCE VirtualAlloc 64 KiB rounding). */
    SetKMode(1);
    SetProcPermissions(0xFFFFFFFFU);
    CacheRangeFlush((void *)0, 0U, CACHE_SYNC_ALL);

    (void)id_va;
    jump_fn = (azera_trampoline_fn)stub_va;
    jump_fn(params);

    /* Unreachable */
    return ERR_OK;
}

#ifndef AZERA_CHAINLOAD_KERNEL_DRV
/* ---- WinCE PE32 User-Mode Entry Point ---- */

int32_t ChainloadEntry(void *hInstance, void *hPrevInstance,
                       uint16_t *lpCmdLine, int32_t nCmdShow)
{
    static const uint16_t kPrefix[] = u"ACL";
    static const uint16_t kDrvUsb[] = u"\\DiskB\\AZERA-LINUX\\AzeraChainloadDrv.dll";
    static const uint16_t kDrvRom[] = u"AzeraChainloadDrv.dll";
    static const uint16_t kDevName[] = u"ACL1:";
    void *hReg;
    void *hDev;
    uint8_t out_buf[4];
    uint32_t bytes_ret = 0U;
    uint32_t ioctl_code = IOCTL_AZERA_CHAINLOAD_OP;
    int32_t dump_only = 0;

    (void)hInstance;
    (void)hPrevInstance;
    (void)nCmdShow;

    if (lpCmdLine) {
        const uint16_t *p = lpCmdLine;
        while (*p != 0U) {
            if ((*p == (uint16_t)'/' || *p == (uint16_t)'-') &&
                (p[1] == (uint16_t)'d' || p[1] == (uint16_t)'D')) {
                dump_only = 1;
                ioctl_code = IOCTL_AZERA_DUMP_RAMLOG;
                break;
            }
            p++;
        }
    }

    /* WinCE 6.0 requires kernel-mode NK.EXE privileges for AllocPhysMem & MMU disable.
     * Prefer the USB copy (\DiskB\AZERA-LINUX\AzeraChainloadDrv.dll) on ACL2: (fresh slot)
     * or ACL1: so updates take effect immediately without a WinCE ROM re-flash; fall back
     * to ROM \Windows\AzeraChainloadDrv.dll when running standalone. */
    {
        static const uint16_t kDevName2[] = u"ACL2:";
        const uint16_t *dev_name = kDevName2;
        hReg = RegisterDevice(kPrefix, 2U, kDrvUsb, 0U);
        if (!hReg) {
            dev_name = kDevName;
            hReg = RegisterDevice(kPrefix, 1U, kDrvUsb, 0U);
        }
        if (!hReg) {
            dev_name = kDevName2;
            hReg = RegisterDevice(kPrefix, 2U, kDrvRom, 0U);
        }
        if (!hReg) {
            dev_name = kDevName;
            hReg = RegisterDevice(kPrefix, 1U, kDrvRom, 0U);
        }
        if (hReg) {
            hDev = CreateFileW(dev_name, GENERIC_READ | GENERIC_WRITE, 0U,
                               (void *)0, OPEN_EXISTING, 0U, (void *)0);
            if (hDev != INVALID_HANDLE_VALUE) {
                out_buf[0] = out_buf[1] = out_buf[2] = out_buf[3] = 0U;
                if (DeviceIoControl(hDev, ioctl_code, (void *)0, 0U,
                                    out_buf, 4U, &bytes_ret, (void *)0) && bytes_ret == 4U) {
                    int32_t drv_rc = (int32_t)read_le32(out_buf);
                    CloseHandle(hDev);
                    DeregisterDevice(hReg);
                    return drv_rc;
                }
                CloseHandle(hDev);
            }
            DeregisterDevice(hReg);
        }
    }

    if (dump_only)
        return 0;

    /* Fallback (e.g. WinCE 5 / standalone Unicorn unit test harness) */
    return azera_chainload_exec_kernel();
}
#endif
