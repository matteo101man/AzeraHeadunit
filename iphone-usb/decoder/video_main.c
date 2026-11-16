/* AzeraIPhoneVideo.exe: live iPhone screen decoder for G Market's mirror view.
 * Reads Annex-B H.264 records from the driver's ring (AzeraIPhone.Video.v1),
 * decodes them with FFmpeg, scales each shown picture to fit 800x480 as RGB565
 * and publishes it double-buffered in AzeraIPhone.Frame.v1. Started by G Market
 * when the mirror view opens; exits when G Market stops asking for pictures.
 * Runs in its own process so a decoder fault cannot take G Market down. */
#include "libavcodec/avcodec.h"
#include "libavutil/mem.h"
#include "libavutil/log.h"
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

/* Small diagnostic log next to the exe (AzeraIPhoneVideo.log), capped at 64 KB. */
static unsigned short log_path[272];static unsigned log_bytes;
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
    f = CreateFileW(log_path, 0x40000000u, 1, 0, 2, 0x80, 0); if (f != (HANDLE)0xffffffffu) CloseHandle(f);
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
static void resync(void) { vlog("resync read=%u write=%u last_key=%u records=%u", read_pos, video->write, video->last_key, video->records); read_pos = video->last_key; need_key = 1; avcodec_flush_buffers(ctx); frame->resyncs++; }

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
static void show(const AVFrame *f) {
    if (!frame->shown) vlog("first picture %dx%d fmt=%d decoded=%u", f->width, f->height, f->format, frame->decoded);
    unsigned sw = (unsigned)f->width, sh = (unsigned)f->height, dw, dh, x, y, b;
    uint16_t *out; int full;
    if (!sw || !sh || (f->format != AV_PIX_FMT_YUV420P && f->format != AV_PIX_FMT_YUVJ420P)) { frame->errors++; return; }
    if (sw * IP_FRAME_H > sh * IP_FRAME_W) { dw = IP_FRAME_W; dh = sh * IP_FRAME_W / sw; } else { dh = IP_FRAME_H; dw = sw * IP_FRAME_H / sh; }
    dw &= ~1u; dh &= ~1u; if (dw < 2 || dh < 2) return;
    full = f->format == AV_PIX_FMT_YUVJ420P || f->color_range == AVCOL_RANGE_JPEG; tables(full);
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
        if (newest || GetTickCount() - last_shown >= 250) show(pic);
        av_frame_unref(pic);
    }
}

static int viewer_gone(DWORD now, DWORD started) {
    uint32_t v = frame->viewer;
    if (v == 0) return now - started > 8000;            /* never opened, or closed by G Market */
    return now - v > 3000;                                /* G Market stopped drawing */
}

/* CE starts threads with SP only 4-byte aligned; compiled NEON code stores
 * 64-bit lanes to the stack and CE faults on unaligned access (SCTLR.A), so
 * realign SP to 16 before any C code runs. video_main never returns. */
static void video_main(void) __attribute__((noreturn, used));
__attribute__((naked)) void CollectorEntry(void) { __asm__ volatile("bic sp, sp, #15\n\tb video_main"); }
static void video_main(void) {
    HANDLE single; DWORD started = GetTickCount(), idle_since = 0; uint8_t head[12];
    single = CreateMutexW(0, 0, W("AzeraIPhone.Video.Decoder.v1"));
    if (!single || GetLastError() == 183) ExitThread(0);   /* another decoder is running */
    SetThreadPriority((HANDLE)0x41, 4);                   /* below normal: USB and UI first */
    log_open();
    frame = map(IP_FRAME_NAME, sizeof(IPFrame)); video = map(IP_VIDEO_NAME, sizeof(IPVideo));
    vlog("start frame=%p (%u bytes) video=%p (%u bytes) err=%u", (void *)frame, (unsigned)sizeof(IPFrame), (void *)video, (unsigned)sizeof(IPVideo), GetLastError());
    if (!frame || !video) ExitThread(2);
    frame->magic = IP_FRAME_MAGIC; frame->size = sizeof(IPFrame); frame->state = IP_FRAME_STARTING; frame->error = 0;
    frame->decoded = frame->shown = frame->resyncs = frame->errors = 0; frame->heartbeat = started;
    {
        const AVCodec *codec;
        av_log_set_level(AV_LOG_QUIET); av_log_set_callback(quiet_log);
        codec = avcodec_find_decoder(AV_CODEC_ID_H264);
        ctx = codec ? avcodec_alloc_context3(codec) : 0; pkt = av_packet_alloc(); pic = av_frame_alloc();
        if (!ctx || !pkt || !pic) { frame->state = IP_FRAME_ENDED; frame->error = 1; ExitThread(3); }
        ctx->flags2 |= AV_CODEC_FLAG2_FAST; ctx->thread_count = 1;
        ctx->skip_loop_filter = AVDISCARD_ALL;  /* invisible after the ~5x downscale; saves ~30% decode time */
        if (avcodec_open2(ctx, codec, 0) < 0) { frame->state = IP_FRAME_ENDED; frame->error = 2; ExitThread(4); }
    }
    session = 0;
    for (;;) {
        DWORD now = GetTickCount(); uint32_t w, len, flags, next, number;
        frame->heartbeat = now;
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
        if (our_records < 8 || !(number % 100)) vlog("record %u len=%u flags=%u at=%u write=%u", number, len, flags, read_pos, w);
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
        decode(packet_buf, len, video->write == read_pos);
    }
    vlog("exit decoded=%u shown=%u resyncs=%u errors=%u", frame->decoded, frame->shown, frame->resyncs, frame->errors);
    frame->state = IP_FRAME_ENDED; frame->heartbeat = GetTickCount();
    avcodec_free_context(&ctx); av_packet_free(&pkt); av_frame_free(&pic); av_free(packet_buf);
    ExitThread(0);
    for (;;) {}
}
