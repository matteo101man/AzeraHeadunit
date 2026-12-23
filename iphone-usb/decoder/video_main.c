/* AzeraIPhoneVideo.exe: live iPhone screen decoder for G Market's mirror view.
 * Reads Annex-B H.264 records from the driver's ring (AzeraIPhone.Video.v1),
 * decodes them with FFmpeg, scales each shown picture to fit 800x480 as RGB565
 * and publishes it double-buffered in AzeraIPhone.Frame.v1. Started by G Market
 * when the mirror view opens; exits when G Market stops asking for pictures.
 * Runs in its own process so a decoder fault cannot take G Market down. */
#include "libavcodec/avcodec.h"
#include "libavutil/mem.h"
#include "libavutil/log.h"
#include "libavutil/cpu.h"
#include <stdint.h>
#include <string.h>
typedef void *HANDLE;typedef unsigned DWORD;
#define W(s) ((const unsigned short *)u##s)
#include "../ce/video.h"
#include "../ce/frame.h"
extern HANDLE CreateFileMappingW(HANDLE, void *, DWORD, DWORD, DWORD, const unsigned short *);
extern void *MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, DWORD);
extern HANDLE CreateMutexW(void *, int, const unsigned short *);
extern DWORD GetLastError(void);
extern DWORD GetTickCount(void);
extern void Sleep(DWORD);
extern int SetThreadPriority(HANDLE, int);
extern void ExitThread(DWORD);
extern HANDLE CreateFileW(const unsigned short *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
extern int WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
extern int CloseHandle(HANDLE);
extern DWORD SetFilePointer(HANDLE, int, int *, DWORD);
extern DWORD GetModuleFileNameW(HANDLE, unsigned short *, DWORD);
extern DWORD GetFileSize(HANDLE, DWORD *);

/* Small diagnostic log next to the exe (AzeraIPhoneVideo.log), capped at 64 KB. */
static unsigned short log_path[272];static unsigned log_bytes;static int audio_only;
static void vlog(const char *fmt, ...) {
    char line[200]; __builtin_va_list ap; DWORD n = 0; int len; HANDLE f;
    if (!log_path[0] || log_bytes > 65536) return;
    __builtin_va_start(ap, fmt); len = vsnprintf(line, sizeof line - 2, fmt, ap); __builtin_va_end(ap);
    if (len < 0) return; if (len > (int)sizeof line - 3) len = sizeof line - 3; line[len++] = 13; line[len++] = 10;
    f = CreateFileW(log_path, 0x40000000u, 1, 0, 4, 0x80, 0); if (f == (HANDLE)0xffffffffu) return;
    SetFilePointer(f, 0, 0, 2); WriteFile(f, line, (DWORD)len, &n, 0); CloseHandle(f); log_bytes += (unsigned)len;
}
static void log_open(void) {
    static const char tail[] = "AzeraIPhoneVideo.log"; DWORD n = GetModuleFileNameW(0, log_path, 240), i; HANDLE f;
    while (n && log_path[n - 1] != 92) n--;  /* backslash */ if (!n) { log_path[0] = 0; return; }
    for (i = 0; i < sizeof tail; i++) log_path[n + i] = (unsigned short)tail[i];
    /* Append across decoder restarts; start over once it passes 48 KB. */
    f = CreateFileW(log_path, 0x40000000u, 1, 0, 4, 0x80, 0);
    if (f != (HANDLE)0xffffffffu) { log_bytes = GetFileSize(f, 0); CloseHandle(f); }
    if (log_bytes > 49152) { f = CreateFileW(log_path, 0x40000000u, 1, 0, 2, 0x80, 0); if (f != (HANDLE)0xffffffffu) CloseHandle(f); log_bytes = 0; }
    {   /* Emulator-only diagnostic: AzeraIPhoneVideo.audioonly next to the exe skips video decoding. */
        static const char mark[] = "AzeraIPhoneVideo.audioonly"; unsigned short p[272];
        for (i = 0; i < n; i++) p[i] = log_path[i];
        for (i = 0; i < sizeof mark; i++) p[n + i] = (unsigned short)mark[i];
        f = CreateFileW(p, 0x80000000u, 1, 0, 3, 0x80, 0); if (f != (HANDLE)0xffffffffu) { audio_only = 1; CloseHandle(f); }
    }
}

static IPVideo *video;static IPFrame *frame;
static AVCodecContext *ctx;static AVPacket *pkt;static AVFrame *pic;
static uint8_t *packet_buf;static unsigned packet_cap;
static uint32_t read_pos,session,need_key,our_records,last_shown;

/* FFmpeg's log lines use C99 formats (%lld, %zu) that CE's _vsnprintf misreads,
 * which turns a later %s into a wild pointer: drop FFmpeg logging entirely. */
static void quiet_log(void *avcl, int level, const char *fmt, va_list vl) { (void)avcl; (void)level; (void)fmt; (void)vl; }
static void *map(const unsigned short *name, unsigned size) {
    HANDLE h = CreateFileMappingW((HANDLE)0xffffffffu, 0, 4, 0, size, name);
    return h ? MapViewOfFile(h, 2, 0, 0, size) : 0;
}
static void ring_get(uint32_t at, uint8_t *out, unsigned n) {
    uint32_t pos = at % IP_VIDEO_RING, first = IP_VIDEO_RING - pos; if (first > n) first = n;
    memcpy(out, video->ring + pos, first); if (n > first) memcpy(out + first, video->ring, n - first);
}
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
/* Restart at the newest keyframe. If that keyframe has itself been overwritten
 * (we lagged a whole ring, or the stream stopped right after), wait at the
 * write position for the next keyframe instead of re-reading stale bytes. */
static void resync(void) {
    uint32_t w = video->write, key = video->last_key;
    if (w - key > IP_VIDEO_RING - (512u << 10)) key = w;
    if (frame->resyncs < 40 || !(frame->resyncs % 50)) vlog("resync read=%u write=%u last_key=%u records=%u -> %u", read_pos, w, video->last_key, video->records, key);
    read_pos = key; need_key = 1; avcodec_flush_buffers(ctx); frame->resyncs++;
}

/* ---- YUV 4:2:0 -> RGB565, scaled to fit 800x480 (area-ish: 2x2 luma taps) ---- */
static int16_t tab_rv[256], tab_gu[256], tab_gv[256], tab_bu[256]; static uint8_t tab_y[256]; static int tab_full = -1;
static uint16_t xs0[IP_FRAME_W], xs1[IP_FRAME_W];
static void tables(int full) {
    int i; if (tab_full == full) return; tab_full = full;
    for (i = 0; i < 256; i++) {
        int c = i - 128, y = full ? i : (i - 16) * 255 / 219;
        tab_y[i] = (uint8_t)(y < 0 ? 0 : y > 255 ? 255 : y);
        if (!full) c = c * 255 / 224;
        tab_rv[i] = (int16_t)(c * 1436 / 1024); tab_gu[i] = (int16_t)(c * 352 / 1024);
        tab_gv[i] = (int16_t)(c * 731 / 1024); tab_bu[i] = (int16_t)(c * 1815 / 1024);
    }
}
static inline uint8_t clip(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
/* Unscaled YUV 4:2:0 -> RGB565 with NEON, 8 pixels per step (BT.601, 1/64 fixed
 * point, full or limited range). Loads are byte-element (no alignment needed);
 * stores are 16-bit elements into 2-aligned rows, so CE's strict alignment holds. */
#ifdef AZERA_CE_VFP_ONLY
/* Car build (build_video.py): no NEON anywhere, so the same conversion in C. */
static void convert_neon(const AVFrame *f, uint16_t *out, unsigned w, unsigned h, int full) {
    unsigned x, y;
    for (y = 0; y < h; y++) {
        const uint8_t *yr = f->data[0] + y * f->linesize[0], *ur = f->data[1] + (y / 2) * f->linesize[1], *vr = f->data[2] + (y / 2) * f->linesize[2];
        uint16_t *o = out + y * w;
        for (x = 0; x < w; x++) {
            unsigned cu = ur[x / 2], cv = vr[x / 2]; int luma = tab_y[yr[x]];
            uint8_t r = clip(luma + tab_rv[cv]), g = clip(luma - tab_gu[cu] - tab_gv[cv]), bl = clip(luma + tab_bu[cu]);
            o[x] = (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | bl >> 3);
        }
    }
}
#else
#include <arm_neon.h>
static void convert_neon(const AVFrame *f, uint16_t *out, unsigned w, unsigned h, int full) {
    const int16x8_t c128 = vdupq_n_s16(128), c16 = vdupq_n_s16(16);
    const int16_t kr = full ? 90 : 102, kgu = full ? 22 : 25, kgv = full ? 46 : 52, kb = full ? 113 : 129, ky = full ? 64 : 75;
    unsigned x, y;
    for (y = 0; y < h; y++) {
        const uint8_t *yr = f->data[0] + y * f->linesize[0], *ur = f->data[1] + (y / 2) * f->linesize[1], *vr = f->data[2] + (y / 2) * f->linesize[2];
        uint16_t *o = out + y * w;
        for (x = 0; x < w; x += 8) {
            uint8x8_t y8 = vld1_u8(yr + x), u8 = vld1_u8(ur + x / 2), v8 = vld1_u8(vr + x / 2);
            int16x8_t yy = vreinterpretq_s16_u16(vmovl_u8(y8));
            int16x8_t uu = vsubq_s16(vreinterpretq_s16_u16(vmovl_u8(vzip_u8(u8, u8).val[0])), c128);
            int16x8_t vv = vsubq_s16(vreinterpretq_s16_u16(vmovl_u8(vzip_u8(v8, v8).val[0])), c128);
            int16x8_t ys, r, g, bl; uint16x8_t px;
            if (!full) yy = vsubq_s16(yy, c16);
            ys = vmulq_n_s16(yy, ky);                                            /* luma * 64 */
            r = vshrq_n_s16(vmlaq_n_s16(ys, vv, kr), 6);
            g = vshrq_n_s16(vmlsq_n_s16(vmlsq_n_s16(ys, uu, kgu), vv, kgv), 6);
            bl = vshrq_n_s16(vmlaq_n_s16(ys, uu, kb), 6);
            px = vsriq_n_u16(vshll_n_u8(vqmovun_s16(r), 8), vshll_n_u8(vqmovun_s16(g), 8), 5);
            px = vsriq_n_u16(px, vshll_n_u8(vqmovun_s16(bl), 8), 11);
            vst1q_u16(o + x, px);
        }
    }
}
#endif
static void show(const AVFrame *f) {
    if (!frame->shown) vlog("first picture %dx%d fmt=%d decoded=%u", f->width, f->height, f->format, frame->decoded);
    unsigned sw = (unsigned)f->width, sh = (unsigned)f->height, dw, dh, x, y, b;
    uint16_t *out; int full;
    if (!sw || !sh || (f->format != AV_PIX_FMT_YUV420P && f->format != AV_PIX_FMT_YUVJ420P)) { frame->errors++; return; }
    full = f->format == AV_PIX_FMT_YUVJ420P || f->color_range == AVCOL_RANGE_JPEG; tables(full);
    if (frame->rotate == 1) {            /* turned 90 degrees: phone top on the left, fit 800x480 */
        unsigned rw = sh, rh = sw;
        if (rw * IP_FRAME_H > rh * IP_FRAME_W) { dw = IP_FRAME_W; dh = rh * IP_FRAME_W / rw; } else { dh = IP_FRAME_H; dw = rw * IP_FRAME_H / rh; }
        dw &= ~1u; dh &= ~1u; if (dw < 2 || dh < 2) return;
        for (x = 0; x < dw; x++) { unsigned sy = (2 * x + 1) * sh / (2 * dw); xs0[x] = (uint16_t)(sy >= sh ? sh - 1 : sy); }
        b = frame->front ^ 1u; out = frame->pixels[b];
        for (y = 0; y < dh; y++) {
            unsigned sx = sw - 1 - (2 * y + 1) * sw / (2 * dh), sx1 = sx > 0 ? sx - 1 : sx;
            for (x = 0; x < dw; x++) {
                unsigned sy = xs0[x]; const uint8_t *row = f->data[0] + sy * f->linesize[0];
                unsigned cu = f->data[1][(sy / 2) * f->linesize[1] + sx / 2], cv = f->data[2][(sy / 2) * f->linesize[2] + sx / 2];
                int luma = tab_y[(row[sx] + row[sx1] + 1) >> 1];
                uint8_t r = clip(luma + tab_rv[cv]), g = clip(luma - tab_gu[cu] - tab_gv[cv]), bl = clip(luma + tab_bu[cu]);
                *out++ = (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | bl >> 3);
            }
        }
        frame->dims[b] = dw | dh << 16; frame->src_width = sw; frame->src_height = sh;
        frame->front = b; frame->sequence++; frame->shown++; last_shown = GetTickCount();
        return;
    }
    if (frame->rotate == 2) { dw = IP_FRAME_W; dh = IP_FRAME_H; }   /* upright, stretched to the whole frame */
    else if (sw * IP_FRAME_H > sh * IP_FRAME_W) { dw = IP_FRAME_W; dh = sh * IP_FRAME_W / sw; } else { dh = IP_FRAME_H; dw = sw * IP_FRAME_H / sh; }
    dw &= ~1u; dh &= ~1u; if (dw < 2 || dh < 2) return;
    if (dw == sw && dh == sh && !(dw & 7)) {     /* stream already fits the screen: NEON, 8 pixels per step */
        b = frame->front ^ 1u; out = frame->pixels[b];
        convert_neon(f, out, dw, dh, full);
        frame->dims[b] = dw | dh << 16; frame->src_width = sw; frame->src_height = sh;
        frame->front = b; frame->sequence++; frame->shown++; last_shown = GetTickCount();
        return;
    }
    for (x = 0; x < dw; x++) {
        unsigned s0 = (2 * x + 1) * sw / (2 * dw), step = sw / dw;
        xs0[x] = (uint16_t)(s0 >= sw ? sw - 1 : s0);
        xs1[x] = (uint16_t)(s0 + (step > 1 ? step / 2 : 0) >= sw ? sw - 1 : s0 + (step > 1 ? step / 2 : 0));
    }
    b = frame->front ^ 1u; out = frame->pixels[b];
    for (y = 0; y < dh; y++) {
        unsigned sy0 = (2 * y + 1) * sh / (2 * dh), step = sh / dh, sy1;
        const uint8_t *y0, *y1, *u, *v;
        if (sy0 >= sh) sy0 = sh - 1; sy1 = sy0 + (step > 1 ? step / 2 : 0); if (sy1 >= sh) sy1 = sh - 1;
        y0 = f->data[0] + sy0 * f->linesize[0]; y1 = f->data[0] + sy1 * f->linesize[0];
        u = f->data[1] + (sy0 / 2) * f->linesize[1]; v = f->data[2] + (sy0 / 2) * f->linesize[2];
        for (x = 0; x < dw; x++) {
            unsigned a = xs0[x], c = xs1[x], cu = u[a / 2], cv = v[a / 2];
            int luma = tab_y[(y0[a] + y0[c] + y1[a] + y1[c] + 2) >> 2];
            uint8_t r = clip(luma + tab_rv[cv]), g = clip(luma - tab_gu[cu] - tab_gv[cv]), bl = clip(luma + tab_bu[cu]);
            *out++ = (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | bl >> 3);
        }
    }
    frame->dims[b] = dw | dh << 16; frame->src_width = sw; frame->src_height = sh;
    frame->front = b; frame->sequence++; frame->shown++; last_shown = GetTickCount();
}

/* Decode one record; show the picture only when no newer record is waiting
 * (or at least every 250 ms), so a slow decode never falls further behind. */
static void decode(const uint8_t *data, unsigned n, int newest) {
    DWORD t0 = GetTickCount(); int r;
    frame->heartbeat = t0;  /* a large keyframe can take a while: report in per packet and per picture */
    pkt->data = (uint8_t *)data; pkt->size = (int)n;
    if (avcodec_send_packet(ctx, pkt) < 0) { frame->errors++; return; }
    while ((r = avcodec_receive_frame(ctx, pic)) == 0) {
        frame->heartbeat = GetTickCount(); frame->decoded++; frame->decode_ms = (frame->decode_ms * 7 + (GetTickCount() - t0)) / 8;
        if (newest || (int)(GetTickCount() - last_shown) >= 30) show(pic);  /* up to ~30 shown/s; skips only when truly behind */
        av_frame_unref(pic);
    }
}

static int viewer_gone(DWORD now, DWORD started) {
    uint32_t v = frame->viewer;
    if (v == 0) return (int)(now - started) > 8000;            /* never opened, or closed by G Market */
    return (int)(now - v) > 8000;                         /* G Market stopped drawing (signed: v may be ahead; a loaded CPU can delay its repaint) */
}

/* CE starts threads with SP only 4-byte aligned; compiled NEON code stores
 * 64-bit lanes to the stack and CE faults on unaligned access (SCTLR.A), so
 * realign SP to 16 before any C code runs. video_main never returns. */
void audio_start(void);void audio_stop(void);void audio_stats(unsigned *, unsigned *, unsigned *, unsigned *);
extern volatile unsigned audio_played_blocks, audio_resyncs, audio_state, audio_underruns;
static void video_main(void) __attribute__((noreturn, used));
__attribute__((naked)) void CollectorEntry(void) { __asm__ volatile("bic sp, sp, #15\n\tb video_main"); }
static void video_main(void) {
    HANDLE single; DWORD started = GetTickCount(), idle_since = 0, rate_tick = 0; unsigned rate_aw = 0, rate_ap = 0, rate_blocks = 0; uint8_t head[12];
    single = CreateMutexW(0, 0, W("AzeraIPhone.Video.Decoder.v1"));
    if (!single || GetLastError() == 183) ExitThread(0);   /* another decoder is running */
    SetThreadPriority((HANDLE)0x41, 4);                   /* below normal: USB and UI first */
    log_open();
    frame = map(IP_FRAME_NAME, sizeof(IPFrame)); video = map(IP_VIDEO_NAME, sizeof(IPVideo));
    vlog("start%s frame=%p (%u bytes) video=%p (%u bytes) err=%u", audio_only ? " (audio only)" : "", (void *)frame, (unsigned)sizeof(IPFrame), (void *)video, (unsigned)sizeof(IPVideo), GetLastError());
    if (!frame || !video) ExitThread(2);
    frame->magic = IP_FRAME_MAGIC; frame->size = sizeof(IPFrame); frame->state = IP_FRAME_STARTING; frame->error = 0;
    frame->decoded = frame->shown = frame->resyncs = frame->errors = 0; frame->heartbeat = started;
    {
        const AVCodec *codec;
        av_log_set_level(AV_LOG_QUIET); av_log_set_callback(quiet_log);
#ifdef AZERA_CE_VFP_ONLY
        av_force_cpu_flags(AV_CPU_FLAG_ARMV5TE | AV_CPU_FLAG_ARMV6 | AV_CPU_FLAG_ARMV6T2 | AV_CPU_FLAG_VFP | AV_CPU_FLAG_VFPV3);
#endif
        codec = avcodec_find_decoder(AV_CODEC_ID_H264);
        ctx = codec ? avcodec_alloc_context3(codec) : 0; pkt = av_packet_alloc(); pic = av_frame_alloc();
        if (!ctx || !pkt || !pic) { frame->state = IP_FRAME_ENDED; frame->error = 1; ExitThread(3); }
        ctx->flags2 |= AV_CODEC_FLAG2_FAST; ctx->thread_count = 1;
        ctx->skip_loop_filter = AVDISCARD_ALL;  /* invisible after the ~5x downscale; saves ~30% decode time */
        if (avcodec_open2(ctx, codec, 0) < 0) { frame->state = IP_FRAME_ENDED; frame->error = 2; ExitThread(4); }
    }
    vlog("decoder ready");
    session = 0; audio_start();
    for (;;) {
        DWORD now = GetTickCount(); uint32_t w, len, flags, next, number;
        frame->heartbeat = now;
        if ((int)(now - rate_tick) >= 2000) {   /* every 2 s of guest time: input/output rates */
            unsigned aw, ap, ar, ac; audio_stats(&aw, &ap, &ar, &ac);
            if (rate_tick) vlog("rate t=%u dt=%u audio_in=%u B/s (%u pkts, %u Hz x%u) audio_out=%u blocks underruns=%u resyncs=%u video_records=%u decoded=%u shown=%u decode_ms=%u",
                now, now - rate_tick, (unsigned)((aw - rate_aw) * 1000ull / (now - rate_tick)), ap - rate_ap, ar, ac,
                audio_played_blocks - rate_blocks, audio_underruns, audio_resyncs, video->records, frame->decoded, frame->shown, frame->decode_ms);
            rate_tick = now; rate_aw = aw; rate_ap = ap; rate_blocks = audio_played_blocks;
        }
        if (viewer_gone(now, started)) break;
        if (video->magic != IP_VIDEO_MAGIC || video->size != sizeof(IPVideo)) { Sleep(50); continue; }
        if (video->session != session) { session = video->session; frame->session = session; resync(); frame->resyncs--; }
        w = video->write;
        if (w == read_pos) {
            if (!video->state) { if (!idle_since) idle_since = now; }  /* capture ended; keep the last picture */
            else idle_since = 0;
            Sleep(10); continue;
        }
        idle_since = 0; frame->state = IP_FRAME_RUNNING;
        /* Overwritten while we lagged, or a newer keyframe and a long backlog: jump ahead. */
        if (w - read_pos > IP_VIDEO_RING - (512u << 10) ||
            (video->last_key != read_pos && video->last_key - read_pos < 0x80000000u && video->records - our_records > 45)) { resync(); continue; }
        ring_get(read_pos, head, 12); len = le32(head); flags = le32(head + 4); number = le32(head + 8);
        next = read_pos + 12 + ((len + 3) & ~3u);
        if (our_records < 8 || !(number % 100)) vlog("record %u len=%u flags=%u at=%u write=%u decoded=%u shown=%u audio state=%u blocks=%u resyncs=%u", number, len, flags, read_pos, w, frame->decoded, frame->shown, audio_state, audio_played_blocks, audio_resyncs);
        if (!len || len > IP_VIDEO_RING / 2 || next - read_pos > w - read_pos) { frame->errors++; resync(); continue; }
        if (len + AV_INPUT_BUFFER_PADDING_SIZE > packet_cap) {
            av_free(packet_buf); packet_cap = len + AV_INPUT_BUFFER_PADDING_SIZE + (64u << 10); packet_buf = av_malloc(packet_cap);
            if (!packet_buf) { packet_cap = 0; frame->error = 5; vlog("packet alloc %u failed", packet_cap); break; }
            vlog("packet buffer %p cap %u", (void *)packet_buf, packet_cap);
        }
        ring_get(read_pos + 12, packet_buf, len); memset(packet_buf + len, 0, AV_INPUT_BUFFER_PADDING_SIZE);
        if (video->write - read_pos > IP_VIDEO_RING) { resync(); continue; }  /* overwritten during the copy */
        read_pos = next; our_records = number + 1;
        if (need_key && !(flags & IP_VIDEO_KEY)) continue;
        need_key = 0;
        if (!audio_only) decode(packet_buf, len, video->write == read_pos);
    }
    audio_stop();
    vlog("exit decoded=%u shown=%u resyncs=%u errors=%u", frame->decoded, frame->shown, frame->resyncs, frame->errors);
    frame->state = IP_FRAME_ENDED; frame->heartbeat = GetTickCount();
    avcodec_free_context(&ctx); av_packet_free(&pkt); av_frame_free(&pic); av_free(packet_buf);
    ExitThread(0);
    for (;;) {}
}
