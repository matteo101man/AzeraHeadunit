/* SPDX-License-Identifier: GPL-2.0-only
 *
 * crc32.c — IEEE 802.3 CRC32 (0xEDB88320), WinCE GFCB 3-Chunk Word Sums,
 * and freestanding memory primitives (zero libgcc/libc dependencies).
 */
#include "omap3_hw.h"

static uint32_t g_crc_table[256];
static int g_crc_init = 0;

static void crc32_init_once(void) {
    uint32_t i, j;
    if (g_crc_init) {
        return;
    }
    for (i = 0; i < 256U; i++) {
        uint32_t c = i;
        for (j = 0; j < 8U; j++) {
            c = (c >> 1) ^ ((c & 1U) ? 0xEDB88320U : 0U);
        }
        g_crc_table[i] = c;
    }
    g_crc_init = 1;
}

uint32_t crc32_ieee(const void *data, uint32_t len) {
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFU;
    uint32_t i;

    crc32_init_once();
    for (i = 0; i < len; i++) {
        crc = g_crc_table[(crc ^ p[i]) & 0xFFU] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFU;
}

static inline uint32_t rd_le32_unaligned(const uint8_t *p) {
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

/* Exact Azera Gen2.0 3-chunk 10,000,000-byte additive 32-bit LE word sums.
 * Verified bit-for-bit against original-config.bin and azera-config.bin. */
void wince_chunk_sums(const uint8_t *img, uint32_t span, uint32_t out_sums[3]) {
    uint32_t s0 = 0U, s1 = 0U, s2 = 0U;
    uint32_t pos = 0U;

    while (pos + 4U <= span) {
        uint32_t w = rd_le32_unaligned(img + pos);
        if (pos < AZERA_WINCE_CHUNK_BYTES) {
            s0 += w;
        } else if (pos < (AZERA_WINCE_CHUNK_BYTES * 2U)) {
            s1 += w;
        } else {
            s2 += w;
        }
        pos += 4U;
    }

    if (pos < span) {
        uint8_t tail[4] = {0, 0, 0, 0};
        uint32_t k = 0U;
        while (pos + k < span && k < 4U) {
            tail[k] = img[pos + k];
            k++;
        }
        uint32_t w = rd_le32_unaligned(tail);
        if (pos < AZERA_WINCE_CHUNK_BYTES) {
            s0 += w;
        } else if (pos < (AZERA_WINCE_CHUNK_BYTES * 2U)) {
            s1 += w;
        } else {
            s2 += w;
        }
    }

    out_sums[0] = s0;
    out_sums[1] = s1;
    out_sums[2] = s2;
}

void *memset(void *dst, int c, size_t n) {
    uint8_t *p = (uint8_t *)dst;
    uint8_t b = (uint8_t)c;
    size_t i;
    for (i = 0; i < n; i++) {
        p[i] = b;
    }
    return dst;
}

void *memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    size_t i;
    for (i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dst;
}
