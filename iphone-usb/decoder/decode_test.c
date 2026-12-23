/* CE-side benchmark of FFmpeg's H.264 decoder (emulator or the car).
 * Reads capture.h264 (Annex-B) from the folder the exe runs from, decodes it twice
 * (deblocking on, then skipped) and writes decode-test.txt plus frame0.pgm (luma of
 * the first decoded frame, every 2nd pixel) next to the exe. */
#include "libavcodec/avcodec.h"
#include "libavutil/imgutils.h"
#include "libavutil/mem.h"
#include <string.h>
typedef unsigned short WCH;typedef void *H;
extern H CreateFileW(const WCH *, unsigned, unsigned, void *, unsigned, unsigned, H);
extern int ReadFile(H, void *, unsigned, unsigned *, void *);
extern int WriteFile(H, const void *, unsigned, unsigned *, void *);
extern int CloseHandle(H);
extern unsigned GetFileSize(H, unsigned *);
extern unsigned SetFilePointer(H, int, int *, unsigned);
extern unsigned GetTickCount(void);
extern void ExitThread(unsigned);
extern unsigned GetModuleFileNameW(H, WCH *, unsigned);
#define WL(s) ((const WCH *)u##s) /* UTF-16 literals for CE (wchar_t is 32-bit under musl) */
/* Files live next to the exe, so the same build runs from DiskA3 (emulator) or a USB stick (car). */
static WCH here_path[300];
static const WCH *here(const char *name) { static unsigned base; unsigned i;
    if (!base) { base = GetModuleFileNameW(0, here_path, 240); while (base && here_path[base - 1] != 92) base--; }
    for (i = 0; name[i] && base + i < 298; i++) here_path[base + i] = (WCH)name[i]; here_path[base + i] = 0; return here_path; }
static void put(const char *fmt, ...) {
    char line[256]; __builtin_va_list ap; unsigned n = 0, len;
    H f = CreateFileW(here("decode-test.txt"), 0x40000000u, 0, 0, 4, 0x80, 0);
    if (f == (H)0xffffffffu) return; SetFilePointer(f, 0, 0, 2);
    __builtin_va_start(ap, fmt); len = (unsigned)vsnprintf(line, sizeof line - 2, fmt, ap); __builtin_va_end(ap);
    if (len > sizeof line - 3) len = sizeof line - 3; line[len++] = '\r'; line[len++] = '\n';
    WriteFile(f, line, len, &n, 0); CloseHandle(f);
}
static unsigned char *load(unsigned *size) {
    H f = CreateFileW(here("capture.h264"), 0x80000000u, 1, 0, 3, 0x80, 0); unsigned n = 0; unsigned char *b;
    if (f == (H)0xffffffffu) return 0; *size = GetFileSize(f, 0); b = av_malloc(*size + AV_INPUT_BUFFER_PADDING_SIZE);
    if (b && !ReadFile(f, b, *size, &n, 0)) n = 0; CloseHandle(f); if (!b || n != *size) { av_free(b); return 0; }
    memset(b + *size, 0, AV_INPUT_BUFFER_PADDING_SIZE); return b;
}
static void save_pgm(const AVFrame *fr) {
    char hdr[48]; unsigned n = 0, w = fr->width / 2, h = fr->height / 2, y, x, len; unsigned char *row = av_malloc(w);
    H f = CreateFileW(here("frame0.pgm"), 0x40000000u, 0, 0, 2, 0x80, 0);
    if (f == (H)0xffffffffu || !row) { av_free(row); return; }
    len = (unsigned)snprintf(hdr, sizeof hdr, "P5\n%u %u\n255\n", w, h); WriteFile(f, hdr, len, &n, 0);
    for (y = 0; y < h; y++) { const unsigned char *src = fr->data[0] + (2 * y) * fr->linesize[0]; for (x = 0; x < w; x++) row[x] = src[2 * x]; WriteFile(f, row, w, &n, 0); }
    CloseHandle(f); av_free(row);
}
static int run(const unsigned char *buf, unsigned size, int skip_loop_filter, int save) {
    const AVCodec *codec = avcodec_find_decoder(AV_CODEC_ID_H264);
    AVCodecParserContext *parser = av_parser_init(AV_CODEC_ID_H264);
    AVCodecContext *ctx = avcodec_alloc_context3(codec); AVPacket *pkt = av_packet_alloc(); AVFrame *fr = av_frame_alloc();
    unsigned pos = 0, frames = 0, sum = 0, t0, worst = 0, last; int r;
    if (!codec || !parser || !ctx || !pkt || !fr) { put("setup failed codec=%p parser=%p", (void *)codec, (void *)parser); return -1; }
    ctx->flags2 |= AV_CODEC_FLAG2_FAST; if (skip_loop_filter) ctx->skip_loop_filter = AVDISCARD_ALL;
    if ((r = avcodec_open2(ctx, codec, 0)) < 0) { put("avcodec_open2 failed %d", r); return -1; }
    t0 = last = GetTickCount();
    while (pos < size || 1) {
        unsigned char *data = 0; int len = 0, used;
        used = av_parser_parse2(parser, ctx, &data, &len, buf + pos, (int)(size - pos), AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0);
        pos += (unsigned)used;
        pkt->data = data; pkt->size = len;
        if (len || pos >= size) {
            if (avcodec_send_packet(ctx, len ? pkt : 0) < 0 && len) { put("send_packet error at byte %u", pos); }
            while ((r = avcodec_receive_frame(ctx, fr)) == 0) {
                unsigned now = GetTickCount(); if (now - last > worst && frames) worst = now - last; last = now;
                if (!frames) { unsigned i; for (i = 0; i < (unsigned)fr->width; i += 7) sum += fr->data[0][i + (fr->height / 2) * fr->linesize[0]];
                    put("first frame %dx%d fmt=%d sample-sum=%u", fr->width, fr->height, fr->format, sum); if (save) save_pgm(fr); }
                frames++; av_frame_unref(fr);
            }
            if (pos >= size && !len) break;
        }
    }
    put("%s: %u frames in %u ms (%u ms/frame avg, worst gap %u ms)", skip_loop_filter ? "deblock skipped" : "full decode", frames, GetTickCount() - t0,
        frames ? (GetTickCount() - t0) / frames : 0, worst);
    av_frame_free(&fr); av_packet_free(&pkt); avcodec_free_context(&ctx); av_parser_close(parser); return (int)frames;
}
/* CE starts threads with SP only 4-byte aligned: realign before any C code runs
 * (as video_main.c does). The car build is VFP-only (build_bench.py): the car's
 * kernel rejects NEON. */
static void bench_main(void) __attribute__((noreturn, used));
__attribute__((naked)) void CollectorEntry(void) { __asm__ volatile("bic sp, sp, #15\n\tb bench_main"); }
static void bench_main(void) {
    unsigned size = 0; unsigned char *buf;
#ifdef AZERA_CE_VFP_ONLY
    put("decode-test v2 (VFP, car build): %s", av_version_info());
#else
    put("decode-test v2: %s", av_version_info());
#endif
    buf = load(&size); if (!buf) { put("could not read capture.h264 next to the exe"); ExitThread(1); }
    put("input %u bytes", size);
    run(buf, size, 0, 1);
    run(buf, size, 1, 0);
    put("decode-test v1: done"); av_free(buf); ExitThread(0);
}
