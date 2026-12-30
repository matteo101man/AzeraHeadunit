/* AzeraFlasher Core Safety Library — Pure, Freestanding ARMv7 Cortex-A8 / C99
 *
 * Verified against:
 *   - Azera-platform-backup/Run00000001/Windows/moviDisk.dll (98,816 B)
 *   - My Device/DiskA/Shared/Gen20_update_ver7.exe (58,368 B)
 *   - usb-firmware/source/firmware.c (car-proven DSK1: reader v3)
 *
 * SAFETY BY CONSTRUCTION:
 *   - DMPW, BIPO, and BRAW tags are excluded by design and hard-refused.
 *   - X-Loader (0x000..0x0FF) and EBOOT (0x100..0x2FF) are unreachable.
 *   - LOGO writes are strictly clamped to sectors 0x300..0xBFE (<= 0x11FE00 B)
 *     so CONF at sector 0xBFF (0x17FE00) can never be overwritten by LOGO.
 *   - KERN writes are clamped to <= 0x1A00000 B (26 MiB, sectors 0xC00..0xDBFF).
 */
#ifndef AZERA_FLASHER_CORE_H
#define AZERA_FLASHER_CORE_H

typedef unsigned char      U8;
typedef unsigned short     U16;
typedef unsigned int       U32;
typedef unsigned long long U64;
typedef unsigned short     W;
typedef void              *H;

/* ---- Exit / Error Codes (distinct for CLI & automated tests) ---- */
typedef enum {
    FL_OK                    = 0,
    FL_ERR_ARGS              = 1,
    FL_ERR_LOG_INIT          = 2,
    FL_ERR_DRIVER_OPEN       = 10,
    FL_ERR_DRIVER_MISMATCH   = 11,
    FL_ERR_CFG_OPEN          = 20,
    FL_ERR_CFG_SIZE          = 21,
    FL_ERR_CFG_MAGIC         = 22,
    FL_ERR_CFG_CHECKSUM      = 23,
    FL_ERR_CFG_START         = 24,
    FL_ERR_CFG_SPAN          = 25,
    FL_ERR_CFG_ENTRY         = 26,
    FL_ERR_OS_OPEN           = 30,
    FL_ERR_OS_SIZE           = 31,
    FL_ERR_OS_READ           = 32,
    FL_ERR_OS_ECEC           = 33,
    FL_ERR_OS_ROMHDR         = 34,
    FL_ERR_OS_SUM_MISMATCH   = 35,
    FL_ERR_LOGO_OPEN         = 40,
    FL_ERR_LOGO_INVALID      = 41,
    FL_ERR_LOGO_TOO_LARGE    = 42,
    FL_ERR_DISK_OPEN         = 50,
    FL_ERR_DMPR_IO           = 51,
    FL_ERR_DMPR_UNSTABLE     = 52,
    FL_ERR_NO_STOCK_BACKUP   = 60,
    FL_ERR_BACKUP_WRITE      = 61,
    FL_ERR_KERN_WRITE_IO     = 70,
    FL_ERR_KERN_VERIFY_FAIL  = 71,
    FL_ERR_CONF_WRITE_IO     = 72,
    FL_ERR_CONF_VERIFY_FAIL  = 73,
    FL_ERR_LOGO_WRITE_IO     = 74,
    FL_ERR_LOGO_VERIFY_FAIL  = 75,
    FL_ERR_FORBIDDEN_TAG     = 79,
    FL_ERR_USER_CANCELLED    = 80,
    FL_ERR_BUNDLE_OPEN       = 90,
    FL_ERR_BUNDLE_HEADER     = 91,
    FL_ERR_BUNDLE_KEY_MISMATCH = 92,
    FL_ERR_BUNDLE_SIG_INVALID  = 93,
    FL_ERR_BUNDLE_READ       = 94
} FlashErr;

/* ---- Verified Physical Layout Constants (512-byte sectors) ---- */
#define AZ_SECTOR_SIZE           512u
#define AZ_IOCTL_BBD             0x00000BBDu

#define AZ_SEC_LOGO_START        0x00000300u /* 0x060000 */
#define AZ_SEC_CONF              0x00000BFFu /* 0x17FE00 */
#define AZ_SEC_KERN_START        0x00000C00u /* 0x180000 */
#define AZ_SEC_KERN_DRIVER_MAX   0x00018BF8u /* moviDisk.dll 0x1000e698 */

#define AZ_IMAGE_START_ADDR      0x80001000u
#define AZ_MAX_OS_SPAN           0x01A00000u /* 26 MiB (27,262,976 B) */
#define AZ_OS_CHUNK_SUM_BYTES    10000000u   /* 10,000,000 B (0x989680) */
#define AZ_KERN_XFER_CHUNK       0x00002000u /* 8 KiB = 16 sectors (matches Gen20) */
#define AZ_LOGO_XFER_CHUNK       0x00001000u /* 4 KiB = 8 sectors (matches Gen20) */
#define AZ_LOGO_MAX_BYTES        0x0011FE00u /* (0xBFF - 0x300) * 512, stops before CONF */
#define AZ_LOGO_MAX_SECTORS      0x000008FFu /* strictly before sector 0xBFF */
#define AZ_GFCB_MAGIC            0x42434647u /* "GFCB" */
#define AZ_ECEC_MAGIC            0x43454345u /* "ECEC" */
#define AZ_ROMHDR_SIZE           0x54u       /* 84 bytes */
#define AZ_BBD_STATUS_SENTINEL   0xDEADBEEFu

/* ---- Verified Car Driver & Stock Firmware Hashes ---- */
#define AZ_EXPECTED_MOVIDISK_SIZE 98816u
static const U8 AZ_EXPECTED_MOVIDISK_SHA256[32] = {
    0x36,0xb3,0xf7,0x6a,0x8b,0x92,0xe3,0x74,
    0x04,0xe7,0x7a,0x59,0x8f,0x98,0x21,0xed,
    0x54,0x61,0xe0,0x02,0xca,0x40,0xd8,0x29,
    0xb6,0x72,0x87,0x8d,0xec,0x9e,0xed,0x38
};

#define AZ_STOCK_CONFIG_SIZE 512u
static const U8 AZ_STOCK_CONFIG_SHA256[32] = {
    0x12,0xe2,0xba,0xbd,0xe1,0xc3,0x7f,0x2a,
    0x9c,0x9e,0xfc,0x5d,0xd6,0xee,0xe0,0x9e,
    0x15,0x6c,0x71,0x4a,0x09,0xbc,0x2f,0x73,
    0x7f,0xd7,0xaf,0x62,0x1d,0xa8,0xa3,0x21
};

#define AZ_STOCK_OS_SIZE 21977108u
static const U8 AZ_STOCK_OS_SHA256[32] = {
    0x3e,0x71,0xb7,0xa7,0x22,0x55,0xa7,0x68,
    0x89,0x26,0x31,0x48,0x86,0xc7,0x6b,0x23,
    0x2c,0x0c,0x39,0xeb,0xaf,0x51,0x4c,0xd7,
    0xc0,0x98,0x66,0xd6,0xf9,0x96,0x49,0x7c
};

/* ---- Exact 36-Byte IOCTL 0xBBD Request Struct ---- */
typedef struct {
    U8  mode;          /* +0x00: 1=CONF/LOGO/DMPR, 2=KERN */
    U8  op;            /* +0x01: 0=ReadInit, 1=ReadXfer, 2=WriteInit, 3=WriteXfer */
    U16 pad02;         /* +0x02: 0 */
    U32 reserved04;    /* +0x04: 0 */
    U8  tag[4];        /* +0x08: "DMPR", "KERN", "CONF", "LOGO" ONLY */
    U32 reserved0c;    /* +0x0C: 0 */
    U8  flags10;       /* +0x10: 0x08 */
    U8  pad11[3];      /* +0x11: 0 */
    U32 start_sector;  /* +0x14: DMPR starting physical sector; 0 otherwise */
    U32 length;        /* +0x18: init nominal size (DMPR overwrites w/ total) or xfer bytes */
    U8  flags1c;       /* +0x1C: 0x10 on init, 0x08 on KERN xfer */
    U8  pad1d[3];      /* +0x1D: 0 */
    U32 buf_ptr;       /* +0x20: 32-bit pointer to aligned transfer buffer */
} BbdReq;

typedef char _assert_bbd_req_size[(sizeof(BbdReq) == 36u) ? 1 : -1];

/* ---- Basic Freestanding Memory / Endian Helpers ---- */
static inline U32 rd_le32(const U8 *p) {
    return (U32)p[0] | ((U32)p[1] << 8) | ((U32)p[2] << 16) | ((U32)p[3] << 24);
}

static inline void wr_le32(U8 *p, U32 v) {
    p[0] = (U8)(v & 0xFFu);
    p[1] = (U8)((v >> 8) & 0xFFu);
    p[2] = (U8)((v >> 16) & 0xFFu);
    p[3] = (U8)((v >> 24) & 0xFFu);
}

static inline U32 rd_be32(const U8 *p) {
    return ((U32)p[0] << 24) | ((U32)p[1] << 16) | ((U32)p[2] << 8) | (U32)p[3];
}

static inline void wr_be32(U8 *p, U32 v) {
    p[0] = (U8)((v >> 24) & 0xFFu);
    p[1] = (U8)((v >> 16) & 0xFFu);
    p[2] = (U8)((v >> 8) & 0xFFu);
    p[3] = (U8)(v & 0xFFu);
}

static void fl_zero(void *p, U32 n) {
    U8 *q = (U8 *)p;
    while (n--) *q++ = 0;
}

static int fl_bytes_eq(const U8 *a, const U8 *b, U32 n) {
    U32 i;
    for (i = 0; i < n; i++) {
        if (a[i] != b[i]) return 0;
    }
    return 1;
}

static void fl_copy(void *dst, const void *src, U32 n) {
    U8 *d = (U8 *)dst;
    const U8 *s = (const U8 *)src;
    while (n--) *d++ = *s++;
}

/* ---- Strict Tag Whitelist & BbdReq Constructors ---- */
static int bbd_is_allowed_tag(const U8 tag[4]) {
    if (tag[0]=='D' && tag[1]=='M' && tag[2]=='P' && tag[3]=='R') return 1;
    if (tag[0]=='K' && tag[1]=='E' && tag[2]=='R' && tag[3]=='N') return 1;
    if (tag[0]=='C' && tag[1]=='O' && tag[2]=='N' && tag[3]=='F') return 1;
    if (tag[0]=='L' && tag[1]=='O' && tag[2]=='G' && tag[3]=='O') return 1;
    return 0;
}

static void bbd_init_dmpr(BbdReq *r, U32 start_sector, void *buf) {
    fl_zero(r, sizeof(*r));
    r->mode = 1;
    r->op = 0;
    r->tag[0]='D'; r->tag[1]='M'; r->tag[2]='P'; r->tag[3]='R';
    r->flags10 = 0x08;
    r->start_sector = start_sector;
    r->length = 0x01000000u;
    r->flags1c = 0x10;
    r->buf_ptr = (U32)(unsigned long)buf;
}

static void bbd_xfer_read(BbdReq *r, U32 byte_len, void *buf) {
    r->op = 1;
    r->length = byte_len;
    r->buf_ptr = (U32)(unsigned long)buf;
}

static void bbd_init_kern_write(BbdReq *r, void *buf) {
    fl_zero(r, sizeof(*r));
    r->mode = 2;
    r->op = 2;
    r->tag[0]='K'; r->tag[1]='E'; r->tag[2]='R'; r->tag[3]='N';
    r->flags10 = 0x08;
    r->start_sector = 0;
    r->length = 0x02000000u;
    r->flags1c = 0x10;
    r->buf_ptr = (U32)(unsigned long)buf;
}

static void bbd_xfer_kern_write(BbdReq *r, U32 byte_len, void *buf) {
    r->op = 3;
    r->length = byte_len;
    r->flags1c = 0x08;
    r->buf_ptr = (U32)(unsigned long)buf;
}

static void bbd_init_conf_write(BbdReq *r, void *buf) {
    fl_zero(r, sizeof(*r));
    r->mode = 1;
    r->op = 2;
    r->tag[0]='C'; r->tag[1]='O'; r->tag[2]='N'; r->tag[3]='F';
    r->flags10 = 0x08;
    r->start_sector = 0;
    r->length = 0x00000200u;
    r->flags1c = 0x10;
    r->buf_ptr = (U32)(unsigned long)buf;
}

static void bbd_xfer_conf_write(BbdReq *r, void *buf) {
    r->op = 3;
    r->length = 0x00000200u;
    r->buf_ptr = (U32)(unsigned long)buf;
}

static void bbd_init_logo_write(BbdReq *r, void *buf) {
    fl_zero(r, sizeof(*r));
    r->mode = 1;
    r->op = 2;
    r->tag[0]='L'; r->tag[1]='O'; r->tag[2]='G'; r->tag[3]='O';
    r->flags10 = 0x08;
    r->start_sector = 0;
    r->length = 0x00180000u;
    r->flags1c = 0x10;
    r->buf_ptr = (U32)(unsigned long)buf;
}

static void bbd_xfer_logo_write(BbdReq *r, U32 byte_len, void *buf) {
    r->op = 3;
    r->length = byte_len;
    r->buf_ptr = (U32)(unsigned long)buf;
}

/* ---- IEEE CRC32 (0xEDB88320) ---- */
static U32 g_crc32_table[256];
static int g_crc32_ready = 0;

static void crc32_init_table(void) {
    U32 i, j, c;
    if (g_crc32_ready) return;
    for (i = 0; i < 256u; i++) {
        c = i;
        for (j = 0; j < 8u; j++) {
            c = (c >> 1) ^ ((c & 1u) ? 0xEDB88320u : 0u);
        }
        g_crc32_table[i] = c;
    }
    g_crc32_ready = 1;
}

static U32 crc32_update(U32 crc, const U8 *data, U32 len) {
    U32 i;
    for (i = 0; i < len; i++) {
        crc = g_crc32_table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
    }
    return crc;
}

/* ---- Compact FIPS 180-4 SHA-256 ---- */
typedef struct {
    U32 state[8];
    U64 bitlen;
    U8  buf[64];
    U32 buflen;
} Sha256Ctx;

static const U32 SHA256_K[64] = {
    0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,
    0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
    0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,
    0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
    0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,
    0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
    0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,
    0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
    0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,
    0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
    0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,
    0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
    0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,
    0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
    0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,
    0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
};

static inline U32 rotr32(U32 x, U32 n) { return (x >> n) | (x << (32u - n)); }

static void sha256_transform(Sha256Ctx *ctx, const U8 block[64]) {
    U32 w[64];
    U32 a, b, c, d, e, f, g, h, i, s0, s1, t1, t2, ch, maj;

    for (i = 0; i < 16u; i++) {
        w[i] = rd_be32(block + i * 4u);
    }
    for (i = 16u; i < 64u; i++) {
        s0 = rotr32(w[i - 15u], 7u) ^ rotr32(w[i - 15u], 18u) ^ (w[i - 15u] >> 3);
        s1 = rotr32(w[i - 2u], 17u) ^ rotr32(w[i - 2u], 19u) ^ (w[i - 2u] >> 10);
        w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
    }

    a = ctx->state[0]; b = ctx->state[1]; c = ctx->state[2]; d = ctx->state[3];
    e = ctx->state[4]; f = ctx->state[5]; g = ctx->state[6]; h = ctx->state[7];

    for (i = 0; i < 64u; i++) {
        s1  = rotr32(e, 6u) ^ rotr32(e, 11u) ^ rotr32(e, 25u);
        ch  = (e & f) ^ ((~e) & g);
        t1  = h + s1 + ch + SHA256_K[i] + w[i];
        s0  = rotr32(a, 2u) ^ rotr32(a, 13u) ^ rotr32(a, 22u);
        maj = (a & b) ^ (a & c) ^ (b & c);
        t2  = s0 + maj;

        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }

    ctx->state[0] += a; ctx->state[1] += b; ctx->state[2] += c; ctx->state[3] += d;
    ctx->state[4] += e; ctx->state[5] += f; ctx->state[6] += g; ctx->state[7] += h;
}

static void sha256_init(Sha256Ctx *ctx) {
    ctx->state[0] = 0x6a09e667u; ctx->state[1] = 0xbb67ae85u;
    ctx->state[2] = 0x3c6ef372u; ctx->state[3] = 0xa54ff53au;
    ctx->state[4] = 0x510e527fu; ctx->state[5] = 0x9b05688cu;
    ctx->state[6] = 0x1f83d9abu; ctx->state[7] = 0x5be0cd19u;
    ctx->bitlen = 0;
    ctx->buflen = 0;
}

static void sha256_update(Sha256Ctx *ctx, const U8 *data, U32 len) {
    U32 i = 0;
    ctx->bitlen += (U64)len << 3;
    if (ctx->buflen > 0) {
        while (i < len && ctx->buflen < 64u) {
            ctx->buf[ctx->buflen++] = data[i++];
        }
        if (ctx->buflen == 64u) {
            sha256_transform(ctx, ctx->buf);
            ctx->buflen = 0;
        }
    }
    while (i + 64u <= len) {
        sha256_transform(ctx, data + i);
        i += 64u;
    }
    while (i < len) {
        ctx->buf[ctx->buflen++] = data[i++];
    }
}

static void sha256_final(Sha256Ctx *ctx, U8 out[32]) {
    U32 i;
    ctx->buf[ctx->buflen++] = 0x80u;
    if (ctx->buflen > 56u) {
        while (ctx->buflen < 64u) ctx->buf[ctx->buflen++] = 0;
        sha256_transform(ctx, ctx->buf);
        ctx->buflen = 0;
    }
    while (ctx->buflen < 56u) ctx->buf[ctx->buflen++] = 0;
    wr_be32(ctx->buf + 56u, (U32)(ctx->bitlen >> 32));
    wr_be32(ctx->buf + 60u, (U32)(ctx->bitlen & 0xFFFFFFFFu));
    sha256_transform(ctx, ctx->buf);
    for (i = 0; i < 8u; i++) {
        wr_be32(out + i * 4u, ctx->state[i]);
    }
}

/* ---- Pure GFCB (512-byte Config Sector) Validator ---- */
typedef struct {
    U32 checksum;
    U32 magic;
    U32 version;
    U32 image_start;
    U32 span;
    U32 entry;
    U32 sum[3];
} GfcbInfo;

static FlashErr gfcb_validate(const U8 cfg[512], GfcbInfo *out) {
    U32 i, sum = 0;
    GfcbInfo info;

    info.checksum    = rd_le32(cfg + 0x00u);
    info.magic       = rd_le32(cfg + 0x04u);
    info.version     = rd_le32(cfg + 0x08u);
    info.image_start = rd_le32(cfg + 0x4Cu);
    info.span        = rd_le32(cfg + 0x50u);
    info.entry       = rd_le32(cfg + 0x54u);
    info.sum[0]      = rd_le32(cfg + 0x58u);
    info.sum[1]      = rd_le32(cfg + 0x5Cu);
    info.sum[2]      = rd_le32(cfg + 0x60u);

    if (out) *out = info;

    if (info.magic != AZ_GFCB_MAGIC) {
        return FL_ERR_CFG_MAGIC;
    }
    for (i = 0; i < 128u; i++) {
        sum += rd_le32(cfg + i * 4u);
    }
    if (sum != 0u) {
        return FL_ERR_CFG_CHECKSUM;
    }
    if (info.image_start != AZ_IMAGE_START_ADDR) {
        return FL_ERR_CFG_START;
    }
    if (info.span == 0u || info.span > AZ_MAX_OS_SPAN) {
        return FL_ERR_CFG_SPAN;
    }
    if (info.entry < info.image_start || (info.entry - info.image_start) >= info.span) {
        return FL_ERR_CFG_ENTRY;
    }
    return FL_OK;
}

/* ---- Pure OS Image Header Validator (ECEC + ROMHDR) ---- */
static FlashErr os_header_validate(const U8 hdr[0x80], U32 span) {
    U32 ecec       = rd_le32(hdr + 0x40u);
    U32 romhdr_va  = rd_le32(hdr + 0x44u);
    U32 romhdr_off = rd_le32(hdr + 0x48u);

    if (ecec != AZ_ECEC_MAGIC) {
        return FL_ERR_OS_ECEC;
    }
    if (romhdr_off < 0x4Cu || romhdr_off >= span || (span - romhdr_off) < AZ_ROMHDR_SIZE) {
        return FL_ERR_OS_ROMHDR;
    }
    if (romhdr_va < 0x80000000u || ((romhdr_va - romhdr_off) & 0xFFFu) != 0u) {
        return FL_ERR_OS_ROMHDR;
    }
    return FL_OK;
}

/* ---- Streaming 3-Chunk 10,000,000-Byte Additive 32-Bit Word Sum ---- */
typedef struct {
    U32 sum[3];
    U32 pos;
    U8  tail[4];
    U32 tail_len;
} OsSumState;

static void os_sum_init(OsSumState *st) {
    st->sum[0] = 0; st->sum[1] = 0; st->sum[2] = 0;
    st->pos = 0;
    st->tail_len = 0;
}

static inline void os_sum_add_word(OsSumState *st, U32 word) {
    if (st->pos < AZ_OS_CHUNK_SUM_BYTES) {
        st->sum[0] += word;
    } else if (st->pos < AZ_OS_CHUNK_SUM_BYTES * 2u) {
        st->sum[1] += word;
    } else {
        st->sum[2] += word;
    }
    st->pos += 4u;
}

static void os_sum_update(OsSumState *st, const U8 *data, U32 len) {
    U32 i = 0;
    if (st->tail_len > 0) {
        while (i < len && st->tail_len < 4u) {
            st->tail[st->tail_len++] = data[i++];
        }
        if (st->tail_len == 4u) {
            os_sum_add_word(st, rd_le32(st->tail));
            st->tail_len = 0;
        }
    }
    while (i + 4u <= len) {
        os_sum_add_word(st, rd_le32(data + i));
        i += 4u;
    }
    while (i < len) {
        st->tail[st->tail_len++] = data[i++];
    }
}

static void os_sum_finish(OsSumState *st, U32 out_sums[3]) {
    if (st->tail_len > 0) {
        while (st->tail_len < 4u) st->tail[st->tail_len++] = 0;
        os_sum_add_word(st, rd_le32(st->tail));
        st->tail_len = 0;
    }
    out_sums[0] = st->sum[0];
    out_sums[1] = st->sum[1];
    out_sums[2] = st->sum[2];
}

/* ---- Pure Boot Logo BMP Validator (Strictly Before CONF @ 0x17FE00) ---- */
static FlashErr logo_header_validate(const U8 hdr[14], U32 file_size) {
    U32 bf_size, aligned_size;

    if (file_size < 54u) {
        return FL_ERR_LOGO_INVALID;
    }
    if (file_size > AZ_LOGO_MAX_BYTES) {
        return FL_ERR_LOGO_TOO_LARGE;
    }
    aligned_size = (file_size + (AZ_SECTOR_SIZE - 1u)) & ~(AZ_SECTOR_SIZE - 1u);
    if (aligned_size > AZ_LOGO_MAX_BYTES) {
        return FL_ERR_LOGO_TOO_LARGE;
    }
    if (hdr[0] != 'B' || hdr[1] != 'M') {
        return FL_ERR_LOGO_INVALID;
    }
    bf_size = rd_le32(hdr + 2u);
    if (bf_size < 54u || bf_size > file_size) {
        return FL_ERR_LOGO_INVALID;
    }
    return FL_OK;
}

/* ---- Freshly-Dumped Stock Backup Verification Record (88 bytes) ---- */
#define AZ_BACKUP_CHK_MAGIC 0x4B425A41u /* "AZBK" */

typedef struct {
    U32 magic;
    U32 version;
    U32 cfg_size;
    U32 os_size;
    U32 cfg_crc32;
    U32 os_crc32;
    U8  cfg_sha256[32];
    U8  os_sha256[32];
    U32 record_crc32;
} BackupCheckRecord;

typedef char _assert_bchk_size[(sizeof(BackupCheckRecord) == 92u) ? 1 : -1];

static U32 backup_record_compute_crc(const BackupCheckRecord *rec) {
    return crc32_update(0xFFFFFFFFu, (const U8 *)rec, (U32)(sizeof(*rec) - 4u)) ^ 0xFFFFFFFFu;
}

static int backup_record_valid(const BackupCheckRecord *rec,
                               U32 cfg_size, const U8 cfg_sha[32],
                               U32 os_size, const U8 os_sha[32]) {
    if (rec->magic != AZ_BACKUP_CHK_MAGIC || rec->version != 1u) return 0;
    if (backup_record_compute_crc(rec) != rec->record_crc32) return 0;
    if (rec->cfg_size != cfg_size || rec->os_size != os_size) return 0;
    if (!fl_bytes_eq(rec->cfg_sha256, cfg_sha, 32u)) return 0;
    if (!fl_bytes_eq(rec->os_sha256, os_sha, 32u)) return 0;
    return 1;
}

/* ---- Signed .azfw Update Bundle Header Parser ---- */
#define AZFW_HEADER_SIZE         64u
#define AZFW_SIG_SIZE            64u
#define AZFW_FLAG_HAS_LOGO       1u

typedef struct {
    U8  key_fp[32];
    U32 header_size;
    U32 flags;
    U32 cfg_size;
    U32 os_size;
    U32 logo_size;
    U32 reserved;
    U32 os_offset;
    U32 logo_offset;
    U32 sig_offset;
    U32 total_size;
} AzfwHeader;

static FlashErr azfw_header_parse(const U8 hdr[AZFW_HEADER_SIZE], U32 file_size, AzfwHeader *out) {
    static const U8 magic[8] = { 'A', 'Z', 'F', 'W', '1', 0, 0, 0 };
    AzfwHeader h;
    U64 expected;

    if (!fl_bytes_eq(hdr, magic, 8u)) return FL_ERR_BUNDLE_HEADER;

    fl_zero(&h, (U32)sizeof(h));
    fl_copy(h.key_fp, hdr + 8u, 32u);
    h.header_size = rd_le32(hdr + 0x28u);
    h.flags       = rd_le32(hdr + 0x2Cu);
    h.cfg_size    = rd_le32(hdr + 0x30u);
    h.os_size     = rd_le32(hdr + 0x34u);
    h.logo_size   = rd_le32(hdr + 0x38u);
    h.reserved    = rd_le32(hdr + 0x3Cu);

    if (h.header_size != AZFW_HEADER_SIZE) return FL_ERR_BUNDLE_HEADER;
    if (h.reserved != 0u || (h.flags & ~AZFW_FLAG_HAS_LOGO) != 0u) return FL_ERR_BUNDLE_HEADER;
    if (h.cfg_size != AZ_SECTOR_SIZE) return FL_ERR_BUNDLE_HEADER;
    if (h.os_size == 0u || h.os_size > AZ_MAX_OS_SPAN) return FL_ERR_BUNDLE_HEADER;
    if (h.logo_size != 0u && (h.logo_size < 54u || h.logo_size > AZ_LOGO_MAX_BYTES)) {
        return FL_ERR_BUNDLE_HEADER;
    }
    if (((h.flags & AZFW_FLAG_HAS_LOGO) != 0u) != (h.logo_size > 0u)) {
        return FL_ERR_BUNDLE_HEADER;
    }

    expected = (U64)h.header_size + (U64)h.cfg_size + (U64)h.os_size +
               (U64)h.logo_size + (U64)AZFW_SIG_SIZE;
    if (expected != (U64)file_size) return FL_ERR_BUNDLE_HEADER;

    h.os_offset   = h.header_size + h.cfg_size;
    h.logo_offset = h.os_offset + h.os_size;
    h.sig_offset  = h.logo_offset + h.logo_size;
    h.total_size  = file_size;
    if (out) *out = h;
    return FL_OK;
}

#endif /* AZERA_FLASHER_CORE_H */
