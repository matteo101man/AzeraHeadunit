/* stt_main.c: WinCE 6.0 ARM Cortex-A8 live streaming STT worker (AzeraSTT.exe).
 *
 * Strictly freestanding C99: zero libc, zero malloc, zero NEON, zero VFP float
 * in hot loops, zero __aeabi_memcpy / __aeabi_uidiv.
 *
 * Loads \DiskB\Models\azera-stt-int8.bin directly off the USB flash drive into
 * VirtualAlloc memory, captures 16 kHz audio from either:
 *   - AzeraAudio.Tap.v1 (software audio tap, pure integer Q16 resampled to 16 kHz)
 *   - Cabin Microphone (AK5701 waveIn WAVE_MAPPER 16 kHz mono + gentle cabin AGC)
 * and publishes rolling UTF-8 captions to AzeraSTT.Control.v1 via seqlock.
 *
 * Build:
 *   python d:\AzeraHeadunit\iphone-usb\decoder\ce_build.py \
 *     --out d:\AzeraHeadunit\usb-sky-menu\source-replacement\stt\build\AzeraSTT.exe \
 *     --cpu cortex-a8 --neon --vfp-c -O 2 \
 *     d:\AzeraHeadunit\usb-sky-menu\source-replacement\stt\stt_main.c \
 *     d:\AzeraHeadunit\usb-sky-menu\source-replacement\stt\azera_stt.c
 */
#include "azera_stt.h"
#include "stt-shared.h"
#include "../runtime/audio-tap.h"

typedef unsigned int   U32;
typedef unsigned short W16;
typedef unsigned char  U8;
typedef void          *H;

#define STT_L2(s)           ((const W16 *)u##s)
#define STT_L(s)            STT_L2(s)
#define STT_CAP_TARGET      110u
#define STT_MIC_BUFS        4u
#define STT_MIC_SAMPLES     1600u     /* 100 ms @ 16 kHz */
#define STT_TAP_OUT_CHUNK   2048
#define STT_MODEL_MIN_BYTES 1024u
#define STT_MODEL_MAX_BYTES (12u * 1024u * 1024u)
#define STT_SCRATCH_MAX     (8u * 1024u * 1024u)
#define STT_MODEL_RETRY_MS  2500u
#define STT_MIC_RETRY_MS    2000u
#define STT_QUIET_FLUSH_MS  1200
#define STT_CAP_CLEAR_MS    7000
#define STT_VIEWER_DEAD_MS  10000
#define STT_TAP_FRESH_MS    700
#define STT_TAP_MAX_LAG     16000u
#define STT_TAP_CATCHUP_LAG 4000u
#define STT_TAP_STEP_LIMIT  4096u
#define STT_VOICE_PEAK_TAP  350
#define STT_VOICE_PEAK_MIC  300

/* Non-zero initialized global so CE-PE .data section is always present */
volatile int g_stt_main_tag = 0x31545453;

/* -------------------------------------------------------------------------
 * Division-Free Helper (zero __aeabi_uidiv)
 * ------------------------------------------------------------------------- */
static U32 stt_udiv32(U32 num, U32 den) {
    U32 q = 0u, bit = 1u;
    if (den == 0u) return 0u;
    while ((den < num) && ((den & 0x80000000u) == 0u)) {
        den <<= 1;
        bit <<= 1;
    }
    while (bit != 0u) {
        if (num >= den) {
            num -= den;
            q |= bit;
        }
        den >>= 1;
        bit >>= 1;
    }
    return q;
}

/* -------------------------------------------------------------------------
 * Pure Integer Q16 Streaming Linear Resampler (rate in [8000, 96000] -> 16000 Hz)
 *
 * step_q16 = round(rate * 65536 / 16000) = (rate * 512 + 62) / 125.
 * Max numerator: 96000 * 512 + 62 = 49,152,062 (fits U32 with 87x headroom).
 * Interpolation uses unsigned biased Q15 (zero signed overflow, zero UB).
 * ------------------------------------------------------------------------- */
typedef struct {
    U32 rate;
    U32 step_q16;
    U32 pos_q16;
    int prev_sample;
    int have_prev;
} STT_RESAMPLER;

static void stt_resampler_reset(STT_RESAMPLER *rs) {
    rs->rate = 0u;
    rs->step_q16 = 65536u;
    rs->pos_q16 = 0u;
    rs->prev_sample = 0;
    rs->have_prev = 0;
}

static void stt_resampler_set_rate(STT_RESAMPLER *rs, U32 rate) {
    if (rate < 8000u) rate = 8000u;
    if (rate > 96000u) rate = 96000u;
    if (rate != rs->rate) {
        rs->rate = rate;
        rs->step_q16 = stt_udiv32(rate * 512u + 62u, 125u);
    }
}

static int stt_resampler_process_ring(STT_RESAMPLER *rs,
                                      const short *ring, U32 ring_mask,
                                      U32 *read_pos_io, U32 avail,
                                      short *out, int out_cap,
                                      int *peak_out) {
    U32 rpos = *read_pos_io;
    int out_n = 0;
    int pk = 0;

    if (avail == 0u || out_cap <= 0) {
        if (peak_out) *peak_out = 0;
        return 0;
    }

    if (!rs->have_prev) {
        rs->prev_sample = (int)ring[rpos & ring_mask];
        rpos++;
        avail--;
        rs->have_prev = 1;
        rs->pos_q16 = 0u;
    }

    while (out_n < out_cap) {
        while (rs->pos_q16 >= 65536u && avail > 0u) {
            rs->prev_sample = (int)ring[rpos & ring_mask];
            rpos++;
            avail--;
            rs->pos_q16 -= 65536u;
        }
        if (avail == 0u) break;

        {
            int s0 = rs->prev_sample;
            int s1 = (int)ring[rpos & ring_mask];
            U32 f15 = rs->pos_q16 >> 1;
            U32 u0 = (U32)(s0 + 32768);
            U32 u1 = (U32)(s1 + 32768);
            U32 u = (u0 * (32768u - f15) + u1 * f15 + 16384u) >> 15;
            int s = (int)u - 32768;
            int a = (s < 0) ? -s : s;
            if (a > pk) pk = a;
            out[out_n++] = (short)s;
            rs->pos_q16 += rs->step_q16;
        }
    }

    *read_pos_io = rpos;
    if (peak_out) *peak_out = pk;
    return out_n;
}

/* -------------------------------------------------------------------------
 * Gentle Cabin Microphone AGC (slow-decay peak follower, target ~12000, floor 400)
 * ------------------------------------------------------------------------- */
static void stt_mic_apply_agc(const short *in, short *out, int n,
                              int *peak_io, int *raw_peak_out) {
    int i, pk = 0, peak = *peak_io, g;
    for (i = 0; i < n; i++) {
        int v = (int)in[i];
        if (v < 0) v = -v;
        if (v > pk) pk = v;
    }
    if (raw_peak_out) *raw_peak_out = pk;
    peak = (pk > peak) ? pk : (peak - (peak >> 5));
    if (peak < 400) peak = 400;
    *peak_io = peak;

    g = (int)stt_udiv32(12000u * 16u, (U32)peak);
    if (g > 16 * 24) g = 16 * 24;
    if (g < 4) g = 4;

    for (i = 0; i < n; i++) {
        int prod = (int)in[i] * g;
        int s = (prod >= 0) ? ((prod + 8) >> 4) : -(((-prod) + 8) >> 4);
        if (s > 32767) s = 32767;
        else if (s < -32768) s = -32768;
        out[i] = (short)s;
    }
}

/* -------------------------------------------------------------------------
 * Rolling UTF-8 Caption Buffer (space collapse + clean word/UTF-8 trim <= ~110 B)
 * ------------------------------------------------------------------------- */
typedef struct {
    char buf[GM_STT_CAP_MAX];
    U32  len;
} STT_CAPTION;

static void stt_cap_clear(STT_CAPTION *cap) {
    cap->len = 0u;
    cap->buf[0] = '\0';
}

static void stt_cap_trim(STT_CAPTION *cap, U32 target_max) {
    U32 cut, i, new_len;
    if (cap->len <= target_max) return;
    {
        U32 cut_min = cap->len - target_max;
        cut = cap->len;

        if (cut_min > 0u && cap->buf[cut_min - 1u] == ' ') {
            /* Already aligned right after a space boundary */
            cut = cut_min;
        } else {
            /* Drop oldest word cleanly if a space exists leaving >= 24 bytes */
            for (i = cut_min; i + 1u < cap->len; i++) {
                if (cap->buf[i] == ' ' && (cap->len - (i + 1u)) >= 24u) {
                    cut = i + 1u;
                    break;
                }
            }
            if (cut == cap->len) {
                /* Unspaced CJK / long token: align to next UTF-8 lead byte */
                cut = cut_min;
                while (cut < cap->len && (((U8)cap->buf[cut] & 0xC0u) == 0x80u)) {
                    cut++;
                }
            }
        }
    }
    while (cut < cap->len && cap->buf[cut] == ' ') cut++;
    new_len = cap->len - cut;
    for (i = 0u; i < new_len; i++) {
        cap->buf[i] = cap->buf[cut + i];
    }
    cap->len = new_len;
    cap->buf[new_len] = '\0';
}

static int stt_cap_append(STT_CAPTION *cap, const char *utf8, int n) {
    int i, changed = 0;
    if (!utf8 || n <= 0) return 0;

    for (i = 0; i < n; i++) {
        U8 ch = (U8)utf8[i];
        int is_space = 0;

        /* Normalize SentencePiece U+2581 (E2 96 81) to ASCII space */
        if (ch == 0xE2u && (i + 2) < n &&
            (U8)utf8[i + 1] == 0x96u && (U8)utf8[i + 2] == 0x81u) {
            is_space = 1;
            i += 2;
        } else if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            is_space = 1;
        } else if (ch < 0x20u || ch == 0x7Fu) {
            continue;
        }

        if (is_space) {
            if (cap->len == 0u || cap->buf[cap->len - 1u] == ' ') continue;
            if (cap->len >= GM_STT_CAP_MAX - 8u) stt_cap_trim(cap, STT_CAP_TARGET);
            if (cap->len + 1u < GM_STT_CAP_MAX) {
                cap->buf[cap->len++] = ' ';
                changed = 1;
            }
        } else {
            if (cap->len >= GM_STT_CAP_MAX - 8u) stt_cap_trim(cap, STT_CAP_TARGET);
            if (cap->len + 1u < GM_STT_CAP_MAX) {
                cap->buf[cap->len++] = (char)ch;
                changed = 1;
            }
        }
    }

    cap->buf[cap->len] = '\0';
    if (cap->len > STT_CAP_TARGET) {
        stt_cap_trim(cap, STT_CAP_TARGET);
    }
    return changed;
}

/* =========================================================================
 * WinCE 6.0 ARM Cortex-A8 Runtime (compiled only for target PE, omitted in host unit test)
 * ========================================================================= */
#ifndef STT_HOST_TEST

extern H    CreateMutexW(void *, int, const W16 *);
extern U32  GetLastError(void);
extern H    CreateFileMappingW(H, void *, U32, U32, U32, const W16 *);
extern void *MapViewOfFile(H, U32, U32, U32, U32);
extern int  UnmapViewOfFile(void *);
extern H    GetModuleHandleW(const W16 *);
extern void *GetProcAddressW(H, const W16 *);
extern U32  GetTickCount(void);
extern void Sleep(U32);
extern void ExitThread(U32);
extern H    CreateFileW(const W16 *, U32, U32, void *, U32, U32, H);
extern int  ReadFile(H, void *, U32, U32 *, void *);
extern U32  GetFileSize(H, U32 *);
extern int  CloseHandle(H);
extern int  SetThreadPriority(H, int);
extern void *VirtualAlloc(void *, U32, U32, U32);
extern int  VirtualFree(void *, U32, U32);

/* USB flash drive model path ONLY (per architecture spec) */
static const W16 g_model_path[] = u"\\DiskB\\Models\\azera-stt-int8.bin";

/* STT engine + resident VirtualAlloc model/scratch */
static AZERA_STT_CTX g_ctx;
static U8           *g_model = 0;
static U32           g_model_sz = 0u;
static void         *g_scratch = 0;
static U32           g_scratch_sz = 0u;
static int           g_model_ready = 0;

/* Audio Tap (AzeraAudio.Tap.v1) */
static H             g_tap_map = 0;
static AZERA_TAP    *g_tap = 0;
static U32           g_tap_read_pos = 0u;
static int           g_tap_synced = 0;
static STT_RESAMPLER g_rs;
static short         g_tap_pcm[STT_TAP_OUT_CHUNK];

/* Cabin Microphone (AK5701 waveIn WAVE_MAPPER) — exact WinCE struct layout from kk-listen.c */
typedef struct {
    char *data;
    U32 size, recorded, user, flags, loops;
    void *next;
    U32 reserved;
} STT_WHDR;

typedef struct {
    unsigned short tag, channels;
    U32 rate, bytes;
    unsigned short align, bits, extra;
} STT_WFMT;

static U32 (*fn_in_open)(H *, U32, const STT_WFMT *, U32, U32, U32) = 0;
static U32 (*fn_in_prep)(H, STT_WHDR *, U32) = 0;
static U32 (*fn_in_unprep)(H, STT_WHDR *, U32) = 0;
static U32 (*fn_in_add)(H, STT_WHDR *, U32) = 0;
static U32 (*fn_in_start)(H) = 0;
static U32 (*fn_in_reset)(H) = 0;
static U32 (*fn_in_close)(H) = 0;

static H        g_mic = 0;
static STT_WHDR g_mic_hdr[STT_MIC_BUFS];
static short    g_mic_buf[STT_MIC_BUFS][STT_MIC_SAMPLES];
static short    g_mic_agc[STT_MIC_SAMPLES];
static U32      g_mic_next = 0u;
static U32      g_mic_retry_at = 0u;
static U32      g_mic_frame_at = 0u;
static int      g_mic_peak = 2000;

/* Caption & streaming state */
static STT_CAPTION g_cap;
static char        g_emit_tmp[256];
static U32         g_last_emit_tick = 0u;
static U32         g_last_voice_tick = 0u;
static int         g_flushed_quiet = 1;

/* -------------------------------------------------------------------------
 * Seqlock Caption Publisher
 * ------------------------------------------------------------------------- */
static void stt_publish_caption(GM_STT_SHARED *c, U32 now) {
    U32 i, seq;
    U32 n = g_cap.len;
    if (n >= GM_STT_CAP_MAX) n = GM_STT_CAP_MAX - 1u;

    seq = (c->cap_seq + 1u) | 1u;
    c->cap_seq = seq;
    __sync_synchronize();

    for (i = 0u; i < n; i++) c->caption[i] = g_cap.buf[i];
    c->caption[n] = '\0';
    c->cap_len = n;
    c->cap_tick = now;

    __sync_synchronize();
    c->cap_seq = (seq + 1u) & ~1u;
}

static void stt_clear_and_publish(GM_STT_SHARED *c, U32 now) {
    stt_cap_clear(&g_cap);
    stt_publish_caption(c, now);
    g_last_emit_tick = 0u;
}

/* -------------------------------------------------------------------------
 * USB Flash Drive Model Loader (\DiskB\Models\azera-stt-int8.bin ONLY)
 * ------------------------------------------------------------------------- */
static int stt_try_load_model(GM_STT_SHARED *c) {
    H f;
    U32 sz, pos = 0u, sc_sz;
    U8 *buf;
    void *scratch;

    f = CreateFileW(g_model_path, 0x80000000u /* GENERIC_READ */, 1u /* FILE_SHARE_READ */,
                    0, 3u /* OPEN_EXISTING */, 0x80u /* FILE_ATTRIBUTE_NORMAL */, 0);
    if (f == (H)0xffffffffu) {
        c->state = GM_STT_NO_MODEL;
        c->model_loaded = 0u;
        c->error = 0u;
        return 0;
    }

    sz = GetFileSize(f, 0);
    if (sz == 0xffffffffu || sz < STT_MODEL_MIN_BYTES || sz > STT_MODEL_MAX_BYTES) {
        CloseHandle(f);
        c->state = GM_STT_ERROR;
        c->model_loaded = 0u;
        c->error = 1u;
        return 0;
    }

    buf = (U8 *)VirtualAlloc(0, sz, 0x3000u /* MEM_COMMIT|MEM_RESERVE */, 0x04u /* PAGE_READWRITE */);
    if (!buf) {
        CloseHandle(f);
        c->state = GM_STT_ERROR;
        c->model_loaded = 0u;
        c->error = 2u;
        return 0;
    }

    /* Chunked read so c->alive stays fresh and c->quit aborts promptly on slow USB */
    while (pos < sz) {
        U32 chunk = sz - pos;
        U32 got = 0u;
        if (chunk > 65536u) chunk = 65536u;
        c->alive = GetTickCount() | 1u;
        if (c->quit) {
            VirtualFree(buf, 0, 0x8000u);
            CloseHandle(f);
            return 0;
        }
        if (!ReadFile(f, buf + pos, chunk, &got, 0) || got == 0u) {
            VirtualFree(buf, 0, 0x8000u);
            CloseHandle(f);
            c->state = GM_STT_ERROR;
            c->model_loaded = 0u;
            c->error = 3u;
            return 0;
        }
        pos += got;
    }
    CloseHandle(f);

    sc_sz = azera_stt_scratch_bytes(buf, sz);
    if (sc_sz == 0u || sc_sz > STT_SCRATCH_MAX) {
        VirtualFree(buf, 0, 0x8000u);
        c->state = GM_STT_ERROR;
        c->model_loaded = 0u;
        c->error = 4u;
        return 0;
    }

    scratch = VirtualAlloc(0, sc_sz, 0x3000u, 0x04u);
    if (!scratch) {
        VirtualFree(buf, 0, 0x8000u);
        c->state = GM_STT_ERROR;
        c->model_loaded = 0u;
        c->error = 5u;
        return 0;
    }

    if (!azera_stt_init(&g_ctx, buf, sz, scratch, sc_sz)) {
        VirtualFree(scratch, 0, 0x8000u);
        VirtualFree(buf, 0, 0x8000u);
        c->state = GM_STT_ERROR;
        c->model_loaded = 0u;
        c->error = 6u;
        return 0;
    }

    g_model = buf;
    g_model_sz = sz;
    g_scratch = scratch;
    g_scratch_sz = sc_sz;
    g_model_ready = 1;
    c->model_loaded = 1u;
    c->error = 0u;
    c->state = GM_STT_READY;
    return 1;
}

/* -------------------------------------------------------------------------
 * Audio Tap Mapping & Polling (AzeraAudio.Tap.v1)
 * ------------------------------------------------------------------------- */
static void tap_ensure_mapped(void) {
    if (g_tap) return;
    if (!g_tap_map) {
        g_tap_map = CreateFileMappingW((H)0xffffffffu, 0, 4u, 0,
                                       (U32)sizeof(AZERA_TAP), STT_L(AZERA_TAP_NAME_LIT));
    }
    if (g_tap_map) {
        g_tap = (AZERA_TAP *)MapViewOfFile(g_tap_map, 2u, 0, 0, (U32)sizeof(AZERA_TAP));
    }
}

static int tap_is_fresh(U32 now) {
    if (!g_tap) return 0;
    if (g_tap->magic != AZERA_TAP_MAGIC || g_tap->size != (U32)sizeof(AZERA_TAP)) return 0;
    if (g_tap->heartbeat == 0u) return 0;
    if ((int)(now - g_tap->heartbeat) >= STT_TAP_FRESH_MS) return 0;
    if (g_tap->rate < 8000u || g_tap->rate > 96000u) return 0;
    return 1;
}

/* -------------------------------------------------------------------------
 * Cabin Microphone (waveIn / WAVE_MAPPER)
 * ------------------------------------------------------------------------- */
static int mic_resolve_api(void) {
    H core;
    if (fn_in_open) return 1;
    core = GetModuleHandleW(STT_L("coredll.dll"));
    if (!core) return 0;
    fn_in_open   = (void *)GetProcAddressW(core, STT_L("waveInOpen"));
    fn_in_prep   = (void *)GetProcAddressW(core, STT_L("waveInPrepareHeader"));
    fn_in_unprep = (void *)GetProcAddressW(core, STT_L("waveInUnprepareHeader"));
    fn_in_add    = (void *)GetProcAddressW(core, STT_L("waveInAddBuffer"));
    fn_in_start  = (void *)GetProcAddressW(core, STT_L("waveInStart"));
    fn_in_reset  = (void *)GetProcAddressW(core, STT_L("waveInReset"));
    fn_in_close  = (void *)GetProcAddressW(core, STT_L("waveInClose"));
    if (!fn_in_open || !fn_in_prep || !fn_in_unprep || !fn_in_add ||
        !fn_in_start || !fn_in_reset || !fn_in_close) {
        fn_in_open = 0;
        return 0;
    }
    return 1;
}

static void mic_close(GM_STT_SHARED *c) {
    U32 i;
    if (g_mic) {
        fn_in_reset(g_mic);
        for (i = 0u; i < STT_MIC_BUFS; i++) {
            if (g_mic_hdr[i].flags & 2u /* WHDR_PREPARED */) {
                fn_in_unprep(g_mic, &g_mic_hdr[i], (U32)sizeof(STT_WHDR));
            }
        }
        fn_in_close(g_mic);
        g_mic = 0;
    }
    if (c) c->mic_open = 0u;
}

static int mic_open(GM_STT_SHARED *c, U32 now) {
    static const STT_WFMT fmt = { 1, 1, 16000u, 32000u, 2, 16, 0 };
    U32 i, r;

    if (g_mic) return 1;
    if (g_mic_retry_at && (U32)(now - g_mic_retry_at) < STT_MIC_RETRY_MS) return 0;
    if (!mic_resolve_api()) {
        g_mic_retry_at = now | 1u;
        return 0;
    }

    r = fn_in_open(&g_mic, 0xffffffffu /* WAVE_MAPPER */, &fmt, 0u, 0u, 0u);
    if (r != 0u || !g_mic) {
        g_mic = 0;
        if (c) c->mic_open = 0u;
        g_mic_retry_at = now | 1u;
        return 0;
    }

    for (i = 0u; i < STT_MIC_BUFS; i++) {
        STT_WHDR *h = &g_mic_hdr[i];
        h->data = (char *)g_mic_buf[i];
        h->size = (U32)sizeof(g_mic_buf[i]);
        h->recorded = 0u;
        h->user = 0u;
        h->flags = 0u;
        h->loops = 0u;
        h->next = 0;
        h->reserved = 0u;
        if (fn_in_prep(g_mic, h, (U32)sizeof(*h)) != 0u ||
            fn_in_add(g_mic, h, (U32)sizeof(*h)) != 0u) {
            mic_close(c);
            g_mic_retry_at = now | 1u;
            return 0;
        }
    }

    if (fn_in_start(g_mic) != 0u) {
        mic_close(c);
        g_mic_retry_at = now | 1u;
        return 0;
    }

    g_mic_next = 0u;
    g_mic_frame_at = now;
    g_mic_peak = 2000;
    g_mic_retry_at = 0u;
    if (c) c->mic_open = 1u;
    return 1;
}

/* -------------------------------------------------------------------------
 * Feed 16 kHz PCM into STT Engine + Update Metrics & Seqlock Captions
 * ------------------------------------------------------------------------- */
static void stt_feed_pcm_block(GM_STT_SHARED *c, const short *pcm, int n_samp,
                               int voice_active, U32 now) {
    U32 f0, df, t0, dt;
    int nw;

    if (n_samp <= 0) return;
    if (voice_active) {
        g_last_voice_tick = now | 1u;
        g_flushed_quiet = 0;
    }

    f0 = g_ctx.frames_in;
    t0 = GetTickCount();
    nw = azera_stt_feed_pcm(&g_ctx, pcm, n_samp, g_emit_tmp, (int)sizeof(g_emit_tmp));
    df = g_ctx.frames_in - f0;

    if (df > 0u) {
        U32 chunk_t = g_ctx.max_chunk_t ? g_ctx.max_chunk_t : 16u;
        U32 n_chunks = stt_udiv32(df, chunk_t);
        U32 audio_ms = df * 10u;
        dt = GetTickCount() - t0;
        if (n_chunks == 0u) n_chunks = 1u;
        if (dt > 100000u) dt = 100000u;
        c->chunks_run += n_chunks;
        c->rtf_milli = stt_udiv32(dt * 1000u, audio_ms);
    }

    if (nw > 0) {
        U32 tpub = GetTickCount();
        if (stt_cap_append(&g_cap, g_emit_tmp, nw)) {
            g_last_emit_tick = tpub | 1u;
            stt_publish_caption(c, tpub);
        }
    }
}

static int tap_poll_and_feed(GM_STT_SHARED *c, U32 now) {
    U32 w, avail, rate;
    int fed = 0;

    if (!tap_is_fresh(now)) return 0;
    w = g_tap->write;
    rate = g_tap->rate;

    if (!g_tap_synced) {
        g_tap_read_pos = w;
        g_tap_synced = 1;
        stt_resampler_reset(&g_rs);
        stt_resampler_set_rate(&g_rs, rate);
        return 0;
    }

    avail = w - g_tap_read_pos;
    if ((int)avail < 0) {
        /* Writer reset ring counter on new track/player */
        g_tap_read_pos = w;
        stt_resampler_reset(&g_rs);
        stt_resampler_set_rate(&g_rs, rate);
        return 0;
    }
    if (avail == 0u) return 0;

    if (avail > STT_TAP_MAX_LAG) {
        g_tap_read_pos = w - STT_TAP_CATCHUP_LAG;
        avail = STT_TAP_CATCHUP_LAG;
        stt_resampler_reset(&g_rs);
    }
    if (avail > STT_TAP_STEP_LIMIT) {
        avail = STT_TAP_STEP_LIMIT;
    }

    stt_resampler_set_rate(&g_rs, rate);
    {
        int peak = 0;
        int n16 = stt_resampler_process_ring(&g_rs, g_tap->ring, AZERA_TAP_RING - 1u,
                                             &g_tap_read_pos, avail,
                                             g_tap_pcm, STT_TAP_OUT_CHUNK, &peak);
        if (n16 > 0) {
            stt_feed_pcm_block(c, g_tap_pcm, n16, peak >= STT_VOICE_PEAK_TAP, now);
            fed = 1;
        }
    }
    return fed;
}

static int mic_poll_and_feed(GM_STT_SHARED *c, U32 now) {
    U32 k;
    int fed = 0;

    if (!g_mic) {
        if (!mic_open(c, now)) return 0;
    }

    /* Drain completed waveIn buffers in strict FIFO order */
    for (k = 0u; k < STT_MIC_BUFS; k++) {
        U32 idx = (g_mic_next + k) & (STT_MIC_BUFS - 1u);
        STT_WHDR *h = &g_mic_hdr[idx];
        int n_samp, raw_pk = 0;

        if (!(h->flags & 1u /* WHDR_DONE */)) break;

        n_samp = (int)(h->recorded >> 1);
        if (n_samp > (int)STT_MIC_SAMPLES) n_samp = (int)STT_MIC_SAMPLES;
        if (n_samp > 0) {
            stt_mic_apply_agc(g_mic_buf[idx], g_mic_agc, n_samp, &g_mic_peak, &raw_pk);
        }

        /* Re-queue buffer to waveIn IMMEDIATELY before running inference */
        h->recorded = 0u;
        h->flags &= ~1u;
        g_mic_next = (idx + 1u) & (STT_MIC_BUFS - 1u);
        if (fn_in_add(g_mic, h, (U32)sizeof(*h)) != 0u) {
            mic_close(c);
            g_mic_retry_at = now | 1u;
            if (n_samp > 0) {
                stt_feed_pcm_block(c, g_mic_agc, n_samp, raw_pk >= STT_VOICE_PEAK_MIC, now);
                fed = 1;
            }
            return fed;
        }

        g_mic_frame_at = now;
        if (n_samp > 0) {
            stt_feed_pcm_block(c, g_mic_agc, n_samp, raw_pk >= STT_VOICE_PEAK_MIC, now);
            fed = 1;
        }

        /* Bail immediately if host paused mic or toggled CC off mid-drain */
        if (!c->want || c->pause_mic || c->quit) {
            mic_close(c);
            return fed;
        }
    }

    if (!fed && (int)(now - g_mic_frame_at) > 3000) {
        mic_close(c);
        g_mic_retry_at = now | 1u;
    }
    return fed;
}

/* -------------------------------------------------------------------------
 * Worker Entry Point (16-byte stack aligned, BELOW_NORMAL priority)
 * ------------------------------------------------------------------------- */
static void stt_main(void) __attribute__((noreturn, used));
__attribute__((naked)) void CollectorEntry(void) {
    __asm__ volatile("bic sp, sp, #15\n\tb stt_main");
}

static void stt_main(void) {
    H single, ctl_map;
    GM_STT_SHARED *c;
    U32 last_load_try = 0u;
    U32 last_clear_seq = 0u;
    U32 prev_src = 0u;
    int was_want = 0;

    if (g_stt_main_tag == 0) ExitThread(99u);
    g_stt_main_tag++;

    single = CreateMutexW(0, 1, STT_L("AzeraSTT.SingleInstance.v1"));
    if (!single || GetLastError() == 183u /* ERROR_ALREADY_EXISTS */) {
        if (single) CloseHandle(single);
        ExitThread(0u);
    }

    /* WinCE SH_CURTHREAD = 0x41, THREAD_PRIORITY_BELOW_NORMAL = 4 */
    SetThreadPriority((H)0x41, 4);

    ctl_map = CreateFileMappingW((H)0xffffffffu, 0, 4u /* PAGE_READWRITE */,
                                 0, (U32)sizeof(GM_STT_SHARED), STT_L(GM_STT_NAME_LIT));
    c = ctl_map ? (GM_STT_SHARED *)MapViewOfFile(ctl_map, 2u /* FILE_MAP_WRITE */,
                                                 0, 0, (U32)sizeof(GM_STT_SHARED)) : 0;
    if (!c) {
        if (ctl_map) CloseHandle(ctl_map);
        CloseHandle(single);
        ExitThread(2u);
    }

    if (c->magic != GM_STT_MAGIC || c->size != (U32)sizeof(GM_STT_SHARED)) {
        U8 *p = (U8 *)c;
        U32 i;
        for (i = 0u; i < (U32)sizeof(GM_STT_SHARED); i++) p[i] = 0u;
        c->magic = GM_STT_MAGIC;
        c->size = (U32)sizeof(GM_STT_SHARED);
    }

    c->state = GM_STT_IDLE;
    c->model_loaded = 0u;
    c->active_src = 0u;
    c->mic_open = 0u;
    c->rtf_milli = 0u;
    c->chunks_run = 0u;
    c->error = 0u;
    stt_cap_clear(&g_cap);
    stt_publish_caption(c, GetTickCount());
    last_clear_seq = c->clear_seq;
    stt_resampler_reset(&g_rs);
    tap_ensure_mapped();

    for (;;) {
        U32 now = GetTickCount();
        c->alive = now | 1u;

        /* Clean exit on explicit quit or dead UI viewer (>10 s stale heartbeat) */
        if (c->quit != 0u || (c->viewer != 0u && (int)(now - c->viewer) > STT_VIEWER_DEAD_MS)) {
            break;
        }

        /* Honor clear requests even while idle */
        if (c->clear_seq != last_clear_seq) {
            last_clear_seq = c->clear_seq;
            if (g_model_ready) azera_stt_reset(&g_ctx);
            stt_clear_and_publish(c, now);
            g_last_voice_tick = 0u;
            g_flushed_quiet = 1;
        }

        /* Idle when captions are toggled OFF: release mic immediately, ~0% CPU */
        if (c->want == 0u) {
            mic_close(c);
            c->active_src = 0u;
            c->state = g_model_ready ? GM_STT_READY : GM_STT_IDLE;
            if (was_want) {
                was_want = 0;
                g_tap_synced = 0;
                last_load_try = 0u;
            }
            Sleep(100u);
            continue;
        }

        /* Lazy/resilient USB model load (\DiskB\Models\azera-stt-int8.bin ONLY) */
        if (!g_model_ready) {
            mic_close(c);
            c->active_src = 0u;
            if (!last_load_try || (U32)(now - last_load_try) >= STT_MODEL_RETRY_MS) {
                last_load_try = now | 1u;
                c->state = GM_STT_LOADING;
                stt_try_load_model(c);
            }
            if (!g_model_ready) {
                Sleep(100u);
                continue;
            }
        }

        /* Fresh transition from CC OFF -> CC ON */
        if (!was_want) {
            was_want = 1;
            azera_stt_reset(&g_ctx);
            g_tap_synced = 0;
            stt_resampler_reset(&g_rs);
            g_last_voice_tick = 0u;
            g_flushed_quiet = 1;
            prev_src = 0u;
        }

        /* Source arbitration (AUTO / MIC / TAP) with strict mic-yield safety */
        tap_ensure_mapped();
        {
            U32 want_src = c->want_src;
            int paused = (c->pause_mic != 0u);
            int fresh_tap = tap_is_fresh(now);
            U32 chosen_src;
            int did_work = 0;

            if (want_src == GM_STT_SRC_TAP) {
                chosen_src = GM_STT_SRC_TAP;
            } else if (want_src == GM_STT_SRC_MIC) {
                chosen_src = paused ? 0u : GM_STT_SRC_MIC;
            } else {
                chosen_src = fresh_tap ? GM_STT_SRC_TAP : (paused ? 0u : GM_STT_SRC_MIC);
            }

            /* CRITICAL MIC SAFETY: close waveIn immediately whenever not actively chosen or paused */
            if (paused || chosen_src != GM_STT_SRC_MIC) {
                mic_close(c);
            }

            /* Reset CTC & clear captions when switching active source between Mic <-> Tap */
            if (chosen_src != 0u && prev_src != 0u && chosen_src != prev_src) {
                azera_stt_reset(&g_ctx);
                stt_clear_and_publish(c, now);
                g_last_voice_tick = 0u;
                g_flushed_quiet = 1;
                g_tap_synced = 0;
                stt_resampler_reset(&g_rs);
            }
            if (chosen_src != 0u) prev_src = chosen_src;

            if (chosen_src == GM_STT_SRC_TAP) {
                if (fresh_tap) {
                    c->active_src = GM_STT_SRC_TAP;
                    c->state = GM_STT_LISTENING;
                    did_work = tap_poll_and_feed(c, now);
                } else {
                    c->active_src = 0u;
                    c->state = GM_STT_READY;
                    g_tap_synced = 0;
                }
            } else if (chosen_src == GM_STT_SRC_MIC) {
                did_work = mic_poll_and_feed(c, now);
                if (g_mic) {
                    c->active_src = GM_STT_SRC_MIC;
                    c->state = GM_STT_LISTENING;
                } else {
                    c->active_src = 0u;
                    c->state = GM_STT_READY;
                }
            } else {
                c->active_src = 0u;
                c->state = GM_STT_PAUSED;
            }

            /* Auto-flush trailing partial Mel frames after ~1200 ms of quiet audio */
            now = GetTickCount();
            if (!g_flushed_quiet &&
                g_last_voice_tick != 0u &&
                (int)(now - g_last_voice_tick) >= STT_QUIET_FLUSH_MS &&
                (g_ctx.mel_fill > 0 || g_ctx.pcm_fill > (AZS_WIN_SAMPLES - AZS_HOP_SAMPLES))) {
                int nw = azera_stt_flush(&g_ctx, g_emit_tmp, (int)sizeof(g_emit_tmp));
                g_flushed_quiet = 1;
                if (nw > 0 && stt_cap_append(&g_cap, g_emit_tmp, nw)) {
                    g_last_emit_tick = now | 1u;
                    stt_publish_caption(c, now);
                }
            }

            /* Auto-clear stale caption after 7000 ms with no new emitted text */
            if (g_cap.len > 0u &&
                g_last_emit_tick != 0u &&
                (int)(now - g_last_emit_tick) >= STT_CAP_CLEAR_MS) {
                stt_clear_and_publish(c, now);
            }

            Sleep(did_work ? 20u : (c->state == GM_STT_LISTENING ? 25u : 50u));
        }
    }

    /* Clean shutdown */
    mic_close(c);
    c->active_src = 0u;
    c->state = GM_STT_IDLE;

    if (g_scratch) {
        VirtualFree(g_scratch, 0, 0x8000u /* MEM_RELEASE */);
        g_scratch = 0;
    }
    if (g_model) {
        VirtualFree(g_model, 0, 0x8000u /* MEM_RELEASE */);
        g_model = 0;
    }
    if (g_tap) {
        UnmapViewOfFile(g_tap);
        g_tap = 0;
    }
    if (g_tap_map) {
        CloseHandle(g_tap_map);
        g_tap_map = 0;
    }
    UnmapViewOfFile(c);
    CloseHandle(ctl_map);
    CloseHandle(single);
    ExitThread(0u);
    for (;;) {}
}

#endif /* STT_HOST_TEST */
