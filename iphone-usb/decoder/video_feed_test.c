/* CE harness for the mirror video path at a given stream size: stands in for
 * the iPhone driver by splitting capture.h264 (next to this exe) into access
 * units and publishing them to AzeraIPhone.Video.v1 at 30 records per second,
 * exactly as driver.c's video_feed does (12-byte header, keyframe flag, record
 * number). It keeps the viewer lease on AzeraIPhone.Frame.v1 fresh, runs the
 * real AzeraIPhoneVideo.exe, and writes video-feed-test.txt with the pictures
 * the decoder actually published per second. */
#include <stdint.h>
typedef void *HANDLE;typedef unsigned DWORD;typedef unsigned short WC;
#define W(s) ((const WC *)u##s)
#include "../ce/video.h"
#include "../ce/frame.h"
extern HANDLE CreateFileMappingW(HANDLE, void *, DWORD, DWORD, DWORD, const WC *);
extern void *MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, DWORD);
extern int CreateProcessW(const WC *, WC *, void *, void *, int, DWORD, void *, const WC *, void *, void *);
extern DWORD GetTickCount(void);
extern void Sleep(DWORD);
extern void ExitThread(DWORD);
extern HANDLE CreateFileW(const WC *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
extern int ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
extern int WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
extern int CloseHandle(HANDLE);
extern DWORD GetFileSize(HANDLE, DWORD *);
extern void *LocalAlloc(DWORD, DWORD);
volatile int video_feed_test_runs = 1; /* keeps a .data section for ce_build.py */
static char line[160];
static void out(const char *label, unsigned v) {
    static HANDLE f = (HANDLE)0xffffffffu; DWORD n = 0; char t[12]; int k = 0, i = 0;
    if (f == (HANDLE)0xffffffffu) f = CreateFileW(W("\\DiskA3\\video-feed-test.txt"), 0x40000000u, 1, 0, 2, 0x80, 0);
    if (f == (HANDLE)0xffffffffu) return;
    while (label[i] && i < 140) { line[i] = label[i]; i++; }
    if (v != 0xffffffffu) { do t[k++] = (char)('0' + v % 10); while (v /= 10); while (k) line[i++] = t[--k]; }
    line[i++] = 13; line[i++] = 10; WriteFile(f, line, (DWORD)i, &n, 0);
}
static void put(IPVideo *v, uint32_t at, const uint8_t *p, unsigned n) {
    uint32_t pos = at % IP_VIDEO_RING, first = IP_VIDEO_RING - pos, i; if (first > n) first = n;
    for (i = 0; i < first; i++) v->ring[pos + i] = p[i];
    for (i = first; i < n; i++) v->ring[i - first] = p[i];
}
/* Start of the next NAL (00 00 01 or 00 00 00 01) at or after i; returns n if none. */
static unsigned next_nal(const uint8_t *b, unsigned i, unsigned n) {
    for (; i + 3 < n; i++) if (!b[i] && !b[i + 1] && (b[i + 2] == 1 || (!b[i + 2] && b[i + 3] == 1))) return i;
    return n;
}
static unsigned nal_type(const uint8_t *b, unsigned i) { while (!b[i]) i++; return b[i + 1] & 31u; }
static int first_slice(const uint8_t *b, unsigned i) { while (!b[i]) i++; return (b[i + 2] & 0x80) != 0; } /* first_mb_in_slice == 0 */
void CollectorEntry(void) {
    HANDLE mv = CreateFileMappingW((HANDLE)0xffffffffu, 0, 4, 0, sizeof(IPVideo), IP_VIDEO_NAME);
    HANDLE mf = CreateFileMappingW((HANDLE)0xffffffffu, 0, 4, 0, sizeof(IPFrame), IP_FRAME_NAME);
    IPVideo *v = mv ? (IPVideo *)MapViewOfFile(mv, 2, 0, 0, sizeof(IPVideo)) : 0;
    IPFrame *f = mf ? (IPFrame *)MapViewOfFile(mf, 2, 0, 0, sizeof(IPFrame)) : 0;
    HANDLE h = CreateFileW(W("\\DiskA3\\capture.h264"), 0x80000000u, 1, 0, 3, 0x80, 0);
    DWORD size = 0, got = 0, pi[4] = {0, 0, 0, 0}, start, shown0 = 0, t10 = 0, s10 = 0; uint8_t *b; unsigned pos = 0, records = 0;
    video_feed_test_runs++;
    if (!v || !f || h == (HANDLE)0xffffffffu) { out("setup failed", 0xffffffffu); ExitThread(1); }
    size = GetFileSize(h, 0); b = (uint8_t *)LocalAlloc(0, size + 16);
    if (!b || !ReadFile(h, b, size, &got, 0) || got != size) { out("read failed", 0xffffffffu); ExitThread(2); }
    CloseHandle(h); out("input bytes ", size);
    v->state = 0; v->magic = IP_VIDEO_MAGIC; v->size = sizeof(IPVideo); v->session++; v->records = v->keys = 0; v->last_key = v->write; v->state = 1;
    f->viewer = GetTickCount() | 1;
    CreateProcessW(W("\\DiskA3\\GMarket\\AzeraIPhoneVideo.exe"), 0, 0, 0, 0, 0, 0, 0, 0, pi);
    Sleep(1500); start = GetTickCount();
    for (;;) {
        DWORD now = GetTickCount(); unsigned due = (now - start) * 30 / 1000;
        f->viewer = now | 1;
        if (records >= 3 && !t10) { t10 = now; s10 = f->shown; }               /* measure after warm-up */
        while (records < due) {                                                /* one access unit per record */
            unsigned s, e, key = 0, slices = 0, len, hdr; uint8_t head[12]; uint32_t w = v->write;
            if (pos >= size) pos = 0;                                          /* loop the clip (restarts at its IDR) */
            s = e = next_nal(b, pos, size);
            /* Access unit = NALs up to the next picture start: SPS/AUD/SEI or the
             * first slice (first_mb_in_slice 0) after this picture's slices. */
            while (e < size) {
                unsigned t = nal_type(b, e);
                if (slices && ((t == 1 || t == 5) ? first_slice(b, e) : (t == 6 || t == 7 || t == 9))) break;
                if (t == 5) key = 1;
                if (t == 1 || t == 5) slices++;
                e = next_nal(b, e + 3, size);
            }
            len = e - s; pos = e;
            head[0] = (uint8_t)len; head[1] = (uint8_t)(len >> 8); head[2] = (uint8_t)(len >> 16); head[3] = (uint8_t)(len >> 24);
            head[4] = (uint8_t)key; head[5] = head[6] = head[7] = 0;
            head[8] = (uint8_t)v->records; head[9] = (uint8_t)(v->records >> 8); head[10] = (uint8_t)(v->records >> 16); head[11] = (uint8_t)(v->records >> 24);
            put(v, w, head, 12); put(v, w + 12, b + s, len); hdr = (12 + len + 3) & ~3u;
            if (key) v->last_key = w;
            v->records++; if (key) v->keys++; v->heartbeat = now; v->write = w + hdr; records++;
        }
        if (now - start >= 20000) break;
        Sleep(10);
    }
    out("records fed ", records);
    out("pictures published ", f->shown - shown0);
    out("decoded ", f->decoded);
    out("published per 100 s after warm-up ", (unsigned)((f->shown - s10) * 100000ull / (GetTickCount() - t10)));
    out("decode ms (smoothed) ", f->decode_ms);
    out("resyncs ", f->resyncs);
    {   /* last published picture, raw RGB565 (dims[b] = width | height << 16) */
        unsigned bsel = f->front & 1u, dims = f->dims[bsel], bytes = (dims & 0xffffu) * (dims >> 16) * 2u; DWORD n = 0;
        HANDLE p = CreateFileW(W("\\DiskA3\\video-feed-frame.rgb565"), 0x40000000u, 0, 0, 2, 0x80, 0);
        if (p != (HANDLE)0xffffffffu) { WriteFile(p, &dims, 4, &n, 0); WriteFile(p, f->pixels[bsel], bytes, &n, 0); CloseHandle(p); }
    }
    v->state = 0; f->viewer = 0; Sleep(500); out("done", 0xffffffffu);
    ExitThread(0);
}
