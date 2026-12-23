/* stt_bench.c: Standalone WinCE 6.0 ARM Cortex-A8 benchmark for Azera STT ('AZS1').
 *
 * Build:
 *   python d:\AzeraHeadunit\iphone-usb\decoder\ce_build.py \
 *     --out d:\AzeraHeadunit\usb-sky-menu\source-replacement\stt\build\stt_bench.exe \
 *     --cpu cortex-a8 --neon --vfp-c -O 2 \
 *     d:\AzeraHeadunit\usb-sky-menu\source-replacement\stt\stt_bench.c \
 *     d:\AzeraHeadunit\usb-sky-menu\source-replacement\stt\azera_stt.c
 *
 * Strictly freestanding: zero libc, zero malloc, zero NEON, zero VFP float.
 * Logs timing & decoded output to \DiskA3\stt-bench.txt.
 */
#include "azera_stt.h"

typedef unsigned int   U32;
typedef unsigned short W16;
typedef unsigned char  U8;
typedef void          *H;

extern H    CreateFileW(const W16 *, U32, U32, void *, U32, U32, H);
extern U32  GetFileSize(H, U32 *);
extern int  ReadFile(H, void *, U32, U32 *, void *);
extern int  WriteFile(H, const void *, U32, U32 *, void *);
extern int  CloseHandle(H);
extern U32  SetFilePointer(H, int, int *, U32);
extern U32  GetTickCount(void);
extern void *VirtualAlloc(void *, U32, U32, U32);
extern int  VirtualFree(void *, U32, U32);
extern void ExitThread(U32);

/* Non-zero initialized global so CE-PE .data section is always present */
volatile int g_stt_bench_version = 1;

static const W16 g_log_path[] = {
    '\\','D','i','s','k','A','3','\\','s','t','t','-','b','e','n','c','h','.','t','x','t', 0
};
static const W16 g_model_path[] = {
    '\\','D','i','s','k','A','3','\\','a','z','e','r','a','-','s','t','t','-','i','n','t','8','.','b','i','n', 0
};
static const W16 g_pcm_path[] = {
    '\\','D','i','s','k','A','3','\\','s','t','t','-','t','e','s','t','.','p','c','m', 0
};

static AZERA_STT_CTX g_ctx;
static short g_pcm_frame[AZS_WIN_SAMPLES];
static signed char g_mel_chunk[AZS_MAX_CHUNK_T * AZS_N_MELS];
static char g_caption[1024];

static void log_line(const char *s) {
    H f = CreateFileW(g_log_path, 0x40000000u, 0, 0, 4u /* OPEN_ALWAYS */, 0x80u, 0);
    U32 n = 0, len = 0;
    if (f == (H)0xffffffffu) return;
    SetFilePointer(f, 0, 0, 2u /* FILE_END */);
    while (s[len]) len++;
    WriteFile(f, s, len, &n, 0);
    WriteFile(f, "\r\n", 2u, &n, 0);
    CloseHandle(f);
}

/* Division-free uint32 -> decimal ASCII formatter (zero __aeabi_uidiv) */
static char *fmt_u32(char *o, U32 v) {
    static const U32 pow10[10] = {
        1000000000u, 100000000u, 10000000u, 1000000u, 100000u,
        10000u, 1000u, 100u, 10u, 1u
    };
    int i, started = 0;
    for (i = 0; i < 10; i++) {
        U32 p = pow10[i];
        int d = 0;
        while (v >= p) { v -= p; d++; }
        if (d || started || i == 9) {
            *o++ = (char)('0' + d);
            started = 1;
        }
    }
    *o = 0;
    return o;
}

static void log_kv(const char *k, U32 v, const char *suf) {
    char line[160];
    char *o = line;
    while (*k) *o++ = *k++;
    o = fmt_u32(o, v);
    while (*suf) *o++ = *suf++;
    *o = 0;
    log_line(line);
}

static U8 *load_ce_file(const W16 *path, U32 *out_sz) {
    H f = CreateFileW(path, 0x80000000u /* GENERIC_READ */, 1u, 0, 3u /* OPEN_EXISTING */, 0x80u, 0);
    U32 sz, got = 0;
    U8 *buf;
    if (f == (H)0xffffffffu) return 0;
    sz = GetFileSize(f, 0);
    if (sz == 0u || sz == 0xffffffffu) { CloseHandle(f); return 0; }
    buf = (U8 *)VirtualAlloc(0, sz, 0x3000u /* MEM_COMMIT|MEM_RESERVE */, 0x04u /* PAGE_READWRITE */);
    if (!buf) { CloseHandle(f); return 0; }
    if (!ReadFile(f, buf, sz, &got, 0) || got != sz) {
        VirtualFree(buf, 0, 0x8000u /* MEM_RELEASE */);
        CloseHandle(f);
        return 0;
    }
    CloseHandle(f);
    *out_sz = sz;
    return buf;
}

static void wr16(U8 *p, U32 v) { p[0] = (U8)v; p[1] = (U8)(v >> 8); }
static void wr32(U8 *p, U32 v) {
    p[0] = (U8)v; p[1] = (U8)(v >> 8); p[2] = (U8)(v >> 16); p[3] = (U8)(v >> 24);
}

/* Built-in tiny AZS1 model fallback if \DiskA3\azera-stt-int8.bin is absent */
static U8 *build_fallback_model(U32 *out_sz) {
    /* 160 KB VirtualAlloc: 40->64 conv k=5 s=2, dw k=5 s=2, pw 64->64, dw k=9 s=1, pw 64->64, add, ctc 64->128 */
    U32 cap = 196608u;
    U8 *m = (U8 *)VirtualAlloc(0, cap, 0x3000u, 0x04u);
    U32 slot_off = AZS1_HDR_BYTES;
    U32 op_off = slot_off + 6u * 8u;
    U32 vocab_off = op_off + 7u * AZS1_OP_REC_BYTES;
    U32 vocab_bytes = (128u + 1u) * 2u + 128u;
    U32 weight_off = (vocab_off + vocab_bytes + 3u) & ~3u;
    U32 wp = 0u, i;
    static const U32 sch[6]  = { 40, 64, 64, 64, 64, 128 };
    static const U32 stdv[6] = {  1,  2,  4,  4,  4,   4 };
    struct { U8 ty, is, i2, os; U32 ic, oc; U8 k, s, act, td; } ops[7] = {
        { AZS_OP_CONV1D,     0, 0, 1, 40,  64, 5, 2, AZS_ACT_RELU6, 1 },
        { AZS_OP_DWCONV1D,   1, 0, 2, 64,  64, 5, 2, AZS_ACT_RELU6, 2 },
        { AZS_OP_CONV1D,     2, 0, 3, 64,  64, 1, 1, AZS_ACT_NONE,  4 },
        { AZS_OP_DWCONV1D,   3, 0, 4, 64,  64, 9, 1, AZS_ACT_RELU6, 4 },
        { AZS_OP_CONV1D,     4, 0, 3, 64,  64, 1, 1, AZS_ACT_NONE,  4 },
        { AZS_OP_ADD,        2, 3, 2, 64,  64, 1, 1, AZS_ACT_RELU6, 4 },
        { AZS_OP_LINEAR_CTC, 2, 0, 5, 64, 128, 1, 1, AZS_ACT_NONE,  4 }
    };

    if (!m) return 0;
    for (i = 0; i < cap; i++) m[i] = 0;

    m[0] = AZS1_MAGIC0; m[1] = AZS1_MAGIC1; m[2] = AZS1_MAGIC2; m[3] = AZS1_MAGIC3;
    wr32(m + 0x04, AZS1_VERSION);
    wr32(m + 0x08, AZS_N_MELS);
    wr32(m + 0x0C, 7u);
    wr32(m + 0x10, 6u);
    wr32(m + 0x14, 128u);
    wr32(m + 0x18, 4u);
    wr32(m + 0x1C, 16u);
    for (i = 0; i < AZS_N_MELS; i++) {
        wr32(m + 0x20 + i * 4u, 2048u);
        wr32(m + 0xC0 + i * 4u, (U32)(-64 * 65536));
    }
    wr32(m + 0x160, 5u);
    wr32(m + 0x164, slot_off);
    wr32(m + 0x168, op_off);
    wr32(m + 0x16C, vocab_off);
    wr32(m + 0x170, vocab_bytes);
    wr32(m + 0x174, weight_off);

    for (i = 0; i < 6u; i++) {
        wr32(m + slot_off + i * 8u, sch[i]);
        wr32(m + slot_off + i * 8u + 4u, stdv[i]);
    }

    for (i = 0; i <= 128u; i++) {
        wr16(m + vocab_off + i * 2u, (i == 0u) ? 0u : (i - 1u));
    }
    for (i = 1u; i < 128u; i++) {
        m[vocab_off + 258u + (i - 1u)] = (U8)('a' + (i & 15u));
    }

    for (i = 0; i < 7u; i++) {
        U8 *rec = m + op_off + i * AZS1_OP_REC_BYTES;
        U32 w_sz = 0u, j;
        rec[0x00] = ops[i].ty;
        rec[0x01] = ops[i].is;
        rec[0x02] = ops[i].i2;
        rec[0x03] = ops[i].os;
        wr16(rec + 0x04, ops[i].ic);
        wr16(rec + 0x06, ops[i].oc);
        rec[0x08] = ops[i].k;
        rec[0x09] = ops[i].s;
        rec[0x0A] = ops[i].act;
        rec[0x0B] = ops[i].td;
        rec[0x0F] = 100u;
        if (ops[i].ty == AZS_OP_ADD) {
            wr32(rec + 0x20, 16384u);
            wr32(rec + 0x24, 16384u);
        } else {
            w_sz = (ops[i].ty == AZS_OP_DWCONV1D)
                 ? (ops[i].oc * ops[i].k)
                 : (ops[i].oc * ops[i].k * ops[i].ic);
            wp = (wp + 3u) & ~3u;
            wr32(rec + 0x10, wp);
            for (j = 0; j < w_sz; j++) m[weight_off + wp + j] = (U8)((j & 7u) - 3u);
            wp += w_sz;
            wp = (wp + 3u) & ~3u;
            wr32(rec + 0x14, wp);
            wp += ops[i].oc * 4u;
            wp = (wp + 3u) & ~3u;
            wr32(rec + 0x18, wp);
            for (j = 0; j < ops[i].oc; j++) wr32(m + weight_off + wp + j * 4u, 0x50000000u);
            wp += ops[i].oc * 4u;
            wp = (wp + 3u) & ~3u;
            wr32(rec + 0x1C, wp);
            for (j = 0; j < ops[i].oc; j++) m[weight_off + wp + j] = 8u;
            wp += ops[i].oc;
        }
    }
    wr32(m + 0x178, wp);
    *out_sz = weight_off + wp;
    return m;
}

void CollectorEntry(void) {
    U32 msz = 0, sc_sz = 0, t0, t1, i;
    U8 *model;
    void *scratch;
    int is_fallback = 0;

    log_kv("stt-bench v", (U32)g_stt_bench_version, ": start (OMAP3530 Cortex-A8, 0 NEON, SMLAD)");

    /* Fill synthetic test PCM frame (triangle wave) */
    for (i = 0; i < AZS_WIN_SAMPLES; i++) {
        int v = (int)((i & 31u) * 1000u) - 16000;
        g_pcm_frame[i] = (short)v;
    }

    /* 1. Benchmark Q15 FFT + 40-bin Mel frontend (100 frames = 1.0 s audio) */
    t0 = GetTickCount();
    for (i = 0; i < 100u; i++) {
        azera_stt_pcm_to_mel_i8(0, g_pcm_frame, g_mel_chunk, 0);
    }
    t1 = GetTickCount();
    log_kv("dsp_mel_100frames_1s_ms=", t1 - t0, " (budget 1000 ms)");

    /* 2. Load real AZS1 model if present, else synthetic fallback */
    model = load_ce_file(g_model_path, &msz);
    if (!model) {
        is_fallback = 1;
        model = build_fallback_model(&msz);
        log_line("model=fallback_synth_64ch");
    } else {
        log_kv("model=disk_azs1_bytes=", msz, "");
    }
    if (!model) {
        log_line("ERR: no model memory");
        ExitThread(1);
    }

    sc_sz = azera_stt_scratch_bytes(model, msz);
    log_kv("scratch_bytes=", sc_sz, "");
    scratch = VirtualAlloc(0, sc_sz, 0x3000u, 0x04u);
    if (!scratch || !azera_stt_init(&g_ctx, model, msz, scratch, sc_sz)) {
        log_line("ERR: azera_stt_init failed");
        ExitThread(2);
    }

    /* 3. Benchmark streaming inference */
    if (!is_fallback) {
        U32 psz = 0;
        U8 *pcm_raw = load_ce_file(g_pcm_path, &psz);
        if (pcm_raw && psz >= 800u) {
            int n_samp = (int)(psz >> 1);
            int cap_len;
            t0 = GetTickCount();
            cap_len = azera_stt_feed_pcm(&g_ctx, (const short *)pcm_raw, n_samp,
                                         g_caption, (int)sizeof(g_caption) - 1);
            cap_len += azera_stt_flush(&g_ctx, g_caption + cap_len,
                                       (int)sizeof(g_caption) - 1 - cap_len);
            t1 = GetTickCount();
            log_kv("pcm_samples=", (U32)n_samp, "");
            log_kv("e2e_stream_ms=", t1 - t0, "");
            log_line(g_caption);
            VirtualFree(pcm_raw, 0, 0x8000u);
        } else {
            for (i = 0; i < g_ctx.max_chunk_t * AZS_N_MELS; i++) {
                g_mel_chunk[i] = (signed char)((i & 63u) - 32u);
            }
            t0 = GetTickCount();
            for (i = 0; i < 10u; i++) {
                azera_stt_run_mel_chunk(&g_ctx, g_mel_chunk, (int)g_ctx.max_chunk_t,
                                        0, g_caption, (int)sizeof(g_caption));
            }
            t1 = GetTickCount();
            log_kv("nn_10chunks_ms=", t1 - t0, "");
        }
    } else {
        for (i = 0; i < 16u * AZS_N_MELS; i++) {
            g_mel_chunk[i] = (signed char)((i & 63u) - 32u);
        }
        t0 = GetTickCount();
        for (i = 0; i < 10u; i++) {
            azera_stt_run_mel_chunk(&g_ctx, g_mel_chunk, 16, 0, g_caption, (int)sizeof(g_caption));
        }
        t1 = GetTickCount();
        log_kv("synth_10chunks_1600ms_audio_ms=", t1 - t0, "");
    }

    VirtualFree(scratch, 0, 0x8000u);
    VirtualFree(model, 0, 0x8000u);
    log_line("stt-bench: done");
    ExitThread(0);
}
