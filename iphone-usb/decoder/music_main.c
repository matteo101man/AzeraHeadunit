/* AzeraMusic.exe: G Market's USB music player for Windows CE (head unit).
 * Plays MP3, AAC/M4A, ALAC, FLAC and WAV files with FFmpeg through wave device 0
 * (and http:// MP3/AAC streams through the ESP32 gateway: see "network streams")
 * (the factory music output, used by the OEM USB player once the car is on
 * the USB source; G Market requests that source before starting playback).
 * Controlled through the shared block AzeraMusic.Control.v1
 * (usb-sky-menu/source-replacement/runtime/music-shared.h). Exits when G Market
 * stops its viewer heartbeat or sends QUIT. One process, one thread. */
#include "libavformat/avformat.h"
#include "libavcodec/avcodec.h"
#include "libavutil/log.h"
#include "libavutil/mem.h"
#include "libavutil/cpu.h"
#include <stdint.h>
#include <string.h>
#include "../../usb-sky-menu/source-replacement/runtime/music-shared.h"
typedef void *HANDLE;typedef unsigned DWORD;
#define W(s) ((const unsigned short *)u##s)
extern HANDLE CreateFileMappingW(HANDLE, void *, DWORD, DWORD, DWORD, const unsigned short *);
extern void *MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, DWORD);
extern HANDLE CreateMutexW(void *, int, const unsigned short *);
extern DWORD GetLastError(void);
extern DWORD GetTickCount(void);
extern void Sleep(DWORD);
extern void ExitThread(DWORD);
extern HANDLE CreateFileW(const unsigned short *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
extern int ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
extern DWORD SetFilePointer(HANDLE, int, int *, DWORD);
extern DWORD GetFileSize(HANDLE, DWORD *);
extern int CloseHandle(HANDLE);
extern HANDLE FindFirstFileW(const unsigned short *, void *);
extern int FindNextFileW(HANDLE, void *);
extern int FindClose(HANDLE);
extern int SetThreadPriority(HANDLE, int);
extern DWORD waveOutGetNumDevs(void);
extern DWORD waveOutOpen(HANDLE *, DWORD, const void *, DWORD, DWORD, DWORD);
extern DWORD waveOutPrepareHeader(HANDLE, void *, DWORD);
extern DWORD waveOutUnprepareHeader(HANDLE, void *, DWORD);
extern DWORD waveOutWrite(HANDLE, void *, DWORD);
extern DWORD waveOutReset(HANDLE);
extern DWORD waveOutClose(HANDLE);
extern DWORD waveOutPause(HANDLE);
extern DWORD waveOutRestart(HANDLE);
extern DWORD waveOutGetPosition(HANDLE, void *, DWORD);

static GM_MUSIC_SHARED *ctl;
extern int WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
extern DWORD GetModuleFileNameW(HANDLE, unsigned short *, DWORD);
static unsigned short log_path[272]; static unsigned log_bytes;
static void mlog(const char *fmt, ...) {   /* AzeraMusic.log next to the exe, capped at 64 KB */
    char line[200]; __builtin_va_list ap; DWORD n = 0; int len; HANDLE f;
    if (!log_path[0] || log_bytes > 65536) return;
    __builtin_va_start(ap, fmt); len = vsnprintf(line, sizeof line - 2, fmt, ap); __builtin_va_end(ap);
    if (len < 0) return; if (len > (int)sizeof line - 3) len = sizeof line - 3; line[len++] = 13; line[len++] = 10;
    f = CreateFileW(log_path, 0x40000000u, 1, 0, 4, 0x80, 0); if (f == (HANDLE)0xffffffffu) return;
    SetFilePointer(f, 0, 0, 2); WriteFile(f, line, (DWORD)len, &n, 0); CloseHandle(f); log_bytes += (unsigned)len;
}
/* Log on the USB stick only (\DiskB\GMarketLogs\AzeraMusic.log); without a stick
 * nothing is written, except in the emulator (AzeraMusic.device1), where the log
 * stays next to the exe for the native tests. */
extern int CreateDirectoryW(const unsigned short *, void *);
static void log_open(int emulator) { static const char tail[] = "AzeraMusic.log"; static const unsigned short usb[] = u"\\DiskB\\GMarketLogs\\AzeraMusic.log";
    DWORD n, i; HANDLE f;
    CreateDirectoryW(W("\\DiskB\\GMarketLogs"), 0);
    for (i = 0; i < sizeof usb / 2; i++) log_path[i] = usb[i];
    /* append (a crash's lines must survive the restart), start over past 256 KB */
    f = CreateFileW(log_path, 0x40000000u, 1, 0, 4, 0x80, 0);
    if (f != (HANDLE)0xffffffffu) { DWORD size = GetFileSize(f, 0); CloseHandle(f);
        if (size != 0xffffffffu && size > 262144u) { f = CreateFileW(log_path, 0x40000000u, 1, 0, 2, 0x80, 0); if (f != (HANDLE)0xffffffffu) CloseHandle(f); }
        return; }
    log_path[0] = 0; if (!emulator) return;
    n = GetModuleFileNameW(0, log_path, 240);
    while (n && log_path[n - 1] != 92) n--; if (!n) { log_path[0] = 0; return; }
    for (i = 0; i < sizeof tail; i++) log_path[n + i] = (unsigned short)tail[i];
    f = CreateFileW(log_path, 0x40000000u, 1, 0, 2, 0x80, 0); if (f != (HANDLE)0xffffffffu) CloseHandle(f); }
static void mlog_path(const char *what, const unsigned short *p) { char a[140]; unsigned i;
    for (i = 0; p && p[i] && i < 139; i++) a[i] = p[i] < 128 && p[i] >= 32 ? (char)p[i] : '?'; a[i] = 0; mlog("%s %s", what, a); }
static void mlog(const char *fmt, ...);
static unsigned io_calls;
static void quiet_log(void *a, int l, const char *f, va_list v) { (void)a; (void)v; if (l <= AV_LOG_ERROR && f && io_calls < 400) { io_calls++; mlog("ff[%d] %.120s", l, f); } }

/* ---- playlist: audio files in the folder of the requested file ---- */
typedef struct { DWORD attr, t[6], high, low, oid; unsigned short name[260]; } FINDDATA;
#define MAXTRACKS 400
static unsigned short dir[260], names[MAXTRACKS][96]; static unsigned tracks, cur;
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int is_audio(const unsigned short *n) {
    static const char *ext[] = {"mp3", "m4a", "aac", "flac", "wav", "mp4", "alac", 0}; unsigned i, k, len = 0, dot = 0;
    while (n[len]) { if (n[len] == '.') dot = len; len++; } if (!dot) return 0;
    for (k = 0; ext[k]; k++) { for (i = 0; ext[k][i] && n[dot + 1 + i] && lower(n[dot + 1 + i]) == ext[k][i]; i++) {} if (!ext[k][i] && !n[dot + 1 + i]) return 1; }
    return 0;
}
static int before(const unsigned short *a, const unsigned short *b) { unsigned i; for (i = 0; i < 96; i++) { int x = lower(a[i]), y = lower(b[i]); if (x != y) return x < y; if (!x) return 0; } return 0; }
static void scan(const unsigned short *path) {
    unsigned short pattern[270], file[96]; FINDDATA f; HANDLE h; unsigned i, n = 0, cut = 0, k;
    while (path[n] && n < 259) { if (path[n] == '\\') cut = n; dir[n] = path[n]; n++; } dir[cut] = 0;
    for (i = 0, k = cut + 1; k < n && i < 95; k++) file[i++] = path[k]; file[i] = 0;
    for (i = 0; i < cut; i++) pattern[i] = dir[i]; pattern[i++] = '\\'; pattern[i++] = '*'; pattern[i] = 0;
    tracks = 0; cur = 0;
    h = FindFirstFileW(pattern, &f);
    if (h != (HANDLE)0xffffffffu) {
        do { if (f.attr & 16 || !is_audio(f.name) || tracks >= MAXTRACKS) continue;
             for (i = 0; i < 95 && f.name[i]; i++) names[tracks][i] = f.name[i]; names[tracks][i] = 0; if (f.name[i]) continue;
             for (k = tracks; k > 0 && before(names[k], names[k - 1]); k--) { unsigned short t[96]; memcpy(t, names[k], sizeof t); memcpy(names[k], names[k - 1], sizeof t); memcpy(names[k - 1], t, sizeof t); }
             tracks++;
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    for (i = 0; i < tracks; i++) { for (k = 0; k < 96 && names[i][k] == file[k] && file[k]; k++) {} if (k < 96 && names[i][k] == file[k]) { cur = i; break; } }
    if (!tracks) { memcpy(names[0], file, sizeof file); tracks = 1; cur = 0; }
}

/* ---- file I/O for FFmpeg through CE ---- */
static HANDLE file = (HANDLE)0xffffffffu;
static int io_read(void *o, uint8_t *buf, int n) { DWORD got = 0; int ok; (void)o;
    if (ctl) ctl->heartbeat = GetTickCount();
    ok = ReadFile(file, buf, (DWORD)n, &got, 0);
    if (ctl) ctl->heartbeat = GetTickCount();
    if (!ok) return AVERROR(EIO); return got ? (int)got : AVERROR_EOF; }
static int64_t io_seek(void *o, int64_t off, int whence) { (void)o;
    if (ctl) ctl->heartbeat = GetTickCount();
    if (whence == AVSEEK_SIZE) return (int64_t)GetFileSize(file, 0);
    whence &= ~AVSEEK_FORCE; if (off > 0x7fffffff) return -1;
    return (int64_t)SetFilePointer(file, (int)off, 0, whence == SEEK_CUR ? 1 : whence == SEEK_END ? 2 : 0); }

/* ---- wave output & playback clock ---- */
typedef struct { unsigned short tag, channels; DWORD rate, bytes; unsigned short align, bits, extra; } FMT;
typedef struct { void *data; DWORD length, recorded, user; volatile DWORD flags; DWORD loops; void *next; DWORD reserved; } HDR;
#define NBUF 8
#define BFRAMES 8192          /* ~190 ms at 44.1 kHz; 8 buffers absorb decoder stalls */
/* WinCE wavedev2 advances TIME_SAMPLES when mixing each 2048-sample (46.44 ms)
 * block into the hardware DMA ring, ~2-3 periods ahead of I2S + SAF7730 speakers. */
#define AUDIO_OUT_LATENCY_MS 120u
static HANDLE wave; static FMT fmt; static HDR hdr[NBUF]; static short pcm[NBUF][BFRAMES * 2]; static unsigned fill_buf, fill_frames;
static unsigned hdr_frames[NBUF];
static uint64_t frames_written; static unsigned out_rate, out_ch = 2, wave_device;
static struct {
    int wave_pos_ok;
    unsigned wave_last_sample;
    uint64_t wave_acc_frames;
    uint64_t fallback_played_frames;
    uint64_t played_origin;
    uint64_t last_total_played;
    unsigned base_pos_ms;
    unsigned cur_pos_ms;
    unsigned last_adv_tick;
    int loop_one;
    int paused;
} clk;
static void publish_pos(unsigned pos_ms, unsigned tick, unsigned new_state) {
    unsigned s;
    if (!ctl) return;
    s = (ctl->pos_seq + 1u) | 1u;
    ctl->pos_seq = s;
    __sync_synchronize();
    ctl->position_ms = pos_ms;
    ctl->position_tick = tick;
    if (new_state != 0xffffffffu) ctl->state = new_state;
    __sync_synchronize();
    ctl->pos_seq = s + 1u;
}
static void reap_done_buffers(void) {
    unsigned b;
    for (b = 0; b < NBUF; b++) {
        if (hdr_frames[b] && (hdr[b].flags & 1)) {
            clk.fallback_played_frames += hdr_frames[b];
            hdr_frames[b] = 0;
        }
    }
}
static unsigned queued_frames(void) {
    unsigned b, q = 0;
    for (b = 0; b < NBUF; b++) if (!(hdr[b].flags & 1)) q += hdr_frames[b];
    return q;
}
static void reanchor_wave_sample(void) {
    struct { DWORD type, sample, pad; } mm = { 2, 0, 0 };
    if (clk.wave_pos_ok && wave && !waveOutGetPosition(wave, &mm, sizeof mm) && mm.type == 2)
        clk.wave_last_sample = mm.sample;
}
static void clk_reset(unsigned base_pos_ms, int loop_one) {
    unsigned b;
    struct { DWORD type, sample, pad; } mm = { 2, 0, 0 };
    memset(&clk, 0, sizeof clk);
    frames_written = 0;
    for (b = 0; b < NBUF; b++) hdr_frames[b] = 0;
    clk.base_pos_ms = base_pos_ms;
    clk.cur_pos_ms = base_pos_ms;
    clk.loop_one = loop_one;
    if (wave && !waveOutGetPosition(wave, &mm, sizeof mm) && mm.type == 2) {
        clk.wave_pos_ok = 1;
        clk.wave_last_sample = mm.sample;
    }
}
static void poll_playback_pos(DWORD now, int force_tick) {
    uint64_t total_played, played;
    unsigned played_ms, heard_ms, pos_ms;
    int advanced = 0;
    if (!ctl) return;
    ctl->heartbeat = now;
    if (clk.paused) return;
    reap_done_buffers();
    total_played = clk.fallback_played_frames;
    if (clk.wave_pos_ok && wave) {
        struct { DWORD type, sample, pad; } mm = { 2, 0, 0 };
        if (!waveOutGetPosition(wave, &mm, sizeof mm) && mm.type == 2) {
            int32_t delta = (int32_t)(mm.sample - clk.wave_last_sample);
            if (delta > 0) {
                clk.wave_acc_frames += (uint64_t)(uint32_t)delta;
                clk.wave_last_sample = mm.sample;
            } else if (delta < 0) {
                /* Driver counter reset recovery (e.g. reset on first write of Track 2+) */
                if ((uint64_t)mm.sample >= clk.wave_acc_frames &&
                    (uint64_t)mm.sample <= frames_written + 4096u) {
                    clk.wave_acc_frames = (uint64_t)mm.sample;
                }
                clk.wave_last_sample = mm.sample;
            }
        }
        if (clk.wave_acc_frames <= frames_written + 4096u &&
            frames_written <= clk.wave_acc_frames + (uint64_t)(NBUF + 2) * BFRAMES) {
            total_played = clk.wave_acc_frames;
        }
    }
    if (total_played > clk.last_total_played) {
        clk.last_total_played = total_played;
        advanced = 1;
    }
    played = total_played > clk.played_origin ? total_played - clk.played_origin : 0;
    played_ms = out_rate ? (unsigned)(played * 1000 / out_rate) : 0;
    heard_ms = played_ms > AUDIO_OUT_LATENCY_MS ? played_ms - AUDIO_OUT_LATENCY_MS : 0;
    pos_ms = clk.base_pos_ms + heard_ms;
    if (clk.loop_one && ctl->duration_ms) pos_ms %= ctl->duration_ms;
    /* Only bump position_tick when total_played actually advances (or force_tick on resume),
     * never on idle polls between 46.44 ms DMA interrupts — eliminates sawtooth snap-backs. */
    if (force_tick) {
        clk.cur_pos_ms = pos_ms;
        clk.last_adv_tick = now;
        publish_pos(pos_ms, now, 0xffffffffu);
    } else if (advanced && heard_ms > 0 && pos_ms != clk.cur_pos_ms) {
        clk.cur_pos_ms = pos_ms;
        clk.last_adv_tick = now;
        publish_pos(pos_ms, now, 0xffffffffu);
    }
}
static void wave_close(void) { unsigned b;
    if (!wave) return; waveOutReset(wave);
    for (b = 0; b < NBUF; b++) { if (hdr[b].flags & 2) waveOutUnprepareHeader(wave, &hdr[b], sizeof hdr[b]); hdr_frames[b] = 0; }
    waveOutClose(wave); wave = 0; }
/* Wave device 0 is the factory music output. The emulator's model of device 0
 * crashes its host, so a marker file next to the exe (AzeraMusic.device1,
 * staged only by the emulator launcher) selects device 1 there. */
static int wave_try(unsigned rate, unsigned ch) {
    fmt.tag = 1; fmt.channels = (unsigned short)ch; fmt.rate = rate; fmt.bits = 16; fmt.align = (unsigned short)(ch * 2); fmt.bytes = rate * ch * 2; fmt.extra = 0;
    return waveOutOpen(&wave, wave_device, &fmt, 0, 0, 0) == 0; }
static int wave_open(unsigned rate) { unsigned b;
    if (wave && out_rate == rate) { fill_frames = 0; waveOutRestart(wave); return 1; }
    wave_close();
    /* Device 1 is the factory prompt output: its verified format is 22 kHz mono (other rates
     * come out pitch-shifted in the emulator's capture), so use that format there first. */
    if (wave_device == 1 && wave_try(22000, 1)) out_ch = 1, out_rate = 22000;
    else if (wave_try(rate, 2)) out_ch = 2, out_rate = rate;
    else if (wave_try(44100, 2)) out_ch = 2, out_rate = 44100;
    else if (wave_try(22000, 1)) out_ch = 1, out_rate = 22000;
    else { wave = 0; return 0; }
    for (b = 0; b < NBUF; b++) { hdr[b].data = pcm[b]; hdr[b].flags = 1; hdr_frames[b] = 0; } fill_buf = 0; fill_frames = 0; ctl->device = wave_device;
    mlog("wave device %u: %u Hz, %u ch", wave_device, out_rate, out_ch); return 1; }
static unsigned queued(void) { unsigned b, q = 0; for (b = 0; b < NBUF; b++) if (!(hdr[b].flags & 1)) q++; return q; }
/* AzeraAudio.Tap.v1: what is being played, for G Market's K.K. visualizer. */
#include "../../usb-sky-menu/source-replacement/runtime/audio-tap.h"
static AZERA_TAP *tap_view(void) { static AZERA_TAP *t; static HANDLE m;
    if (!t) { if (!m) m = CreateFileMappingW((HANDLE)0xffffffffu, 0, 4, 0, sizeof(AZERA_TAP), W("AzeraAudio.Tap.v1")); if (m) t = (AZERA_TAP *)MapViewOfFile(m, 2, 0, 0, sizeof(AZERA_TAP)); }
    return t; }
static int submit(void) { HDR *h = &hdr[fill_buf];
    reap_done_buffers();
    if (h->flags & 2) waveOutUnprepareHeader(wave, h, sizeof *h);
    h->length = fill_frames * out_ch * 2; h->flags = 0; h->recorded = h->user = h->loops = 0;
    if (waveOutPrepareHeader(wave, h, sizeof *h) || waveOutWrite(wave, h, sizeof *h)) { h->flags = 1; return 0; }
    hdr_frames[fill_buf] = fill_frames;
    frames_written += fill_frames;
    {   /* how far the speakers are behind what was just written, for K.K.'s lip sync:
         * track-relative wave_acc_frames (+ recent delta from TIME_SAMPLES, safe across
         * reused wave handles on Track 2+), falling back to queued_frames() if unavailable */
        unsigned lat = queued_frames();
        if (clk.wave_pos_ok) {
            uint64_t cur_acc = clk.wave_acc_frames;
            struct { DWORD type, sample, pad; } mm = { 2, 0, 0 };
            if (!waveOutGetPosition(wave, &mm, sizeof mm) && mm.type == 2) {
                int32_t delta = (int32_t)(mm.sample - clk.wave_last_sample);
                if (delta >= 0) cur_acc += (uint64_t)(uint32_t)delta;
                else if ((uint64_t)mm.sample >= cur_acc && (uint64_t)mm.sample <= frames_written + 4096u) cur_acc = (uint64_t)mm.sample;
            }
            if (frames_written > cur_acc) {
                uint64_t diff = frames_written - cur_acc;
                if (diff <= (uint64_t)(NBUF + 1) * BFRAMES) lat = (unsigned)diff;
            } else if (cur_acc <= frames_written + 4096u) {
                lat = 0;
            }
        }
        azera_tap_write(tap_view(), pcm[fill_buf], fill_frames, out_ch, out_rate, lat, GetTickCount()); }
    fill_frames = 0; fill_buf = (fill_buf + 1) % NBUF; return 1; }

static void copy_text(unsigned short *dst, const char *src) { unsigned i = 0, o = 0; /* UTF-8 -> UTF-16 (BMP) */
    while (src && src[i] && o < 95) { unsigned c = (unsigned char)src[i++];
        if (c >= 0xe0 && src[i] && src[i + 1]) { c = (c & 15) << 12 | ((unsigned char)src[i] & 63) << 6 | ((unsigned char)src[i + 1] & 63); i += 2; }
        else if (c >= 0xc0 && src[i]) { c = (c & 31) << 6 | ((unsigned char)src[i] & 63); i++; }
        dst[o++] = (unsigned short)c; }
    dst[o] = 0; }
static int command(void) { unsigned seq = ctl->command_seq; if (seq == ctl->done_seq) return 0; ctl->done_seq = seq; return (int)ctl->command; }
static int viewer_gone(void) { unsigned v = ctl->viewer; return !v || (int)(GetTickCount() - v) > 5000; }  /* signed: v may be 1 ms ahead */

/* ---- network streams: http:// URLs (internet radio, podcasts) ----
 * The car never talks to the internet itself: it asks the ESP32 gateway
 * (PPP over USB, 10.77.0.1:8080) for GET /stream?url=<percent-encoded url>
 * with its X-Car-Key, over HTTP/1.0 (no chunked bodies), and asks for ICY
 * metadata. The body goes through the icy-metaint deframer (StreamTitle ->
 * ctl->title) into a ring of compressed audio that FFmpeg reads with no seek.
 * About 2 s of audio is buffered before the decoder (and so the wave output)
 * starts. A dropped connection is retried at most 3 times (1 s, 4 s, 10 s
 * apart), then the state is ERROR; the budget only refills after 60 s of
 * steady audio, so a flapping link costs at most 3 requests a minute. 4xx
 * answers (bad key, unknown station) are never retried. Winsock on this CE
 * has no SO_RCVTIMEO: every wait is a select() timeout. ws2.dll is loaded on
 * first use, so file playback never depends on it. */
extern HANDLE LoadLibraryW(const unsigned short *);
extern void *GetProcAddressW(HANDLE, const unsigned short *);
typedef struct { unsigned count, fd[64]; } FDSET;
typedef struct { long sec, usec; } TIMEVAL;
static struct {
    int (*startup)(unsigned short, void *); unsigned (*socket)(int, int, int); int (*connect)(unsigned, const void *, int);
    int (*send)(unsigned, const char *, int, int); int (*recv)(unsigned, char *, int, int);
    int (*select)(int, FDSET *, FDSET *, FDSET *, const TIMEVAL *); int (*close)(unsigned); int (*ioctl)(unsigned, long, unsigned *); int (*error)(void);
} ws;
static int ws_load(void) { static int state; HANDLE h; static unsigned char wsadata[512];
    if (state) return state > 0;
    state = -1; h = LoadLibraryW(W("ws2.dll")); if (!h) { mlog("stream: no ws2.dll"); return 0; }
    ws.startup = (int (*)(unsigned short, void *))GetProcAddressW(h, W("WSAStartup"));
    ws.socket = (unsigned (*)(int, int, int))GetProcAddressW(h, W("socket"));
    ws.connect = (int (*)(unsigned, const void *, int))GetProcAddressW(h, W("connect"));
    ws.send = (int (*)(unsigned, const char *, int, int))GetProcAddressW(h, W("send"));
    ws.recv = (int (*)(unsigned, char *, int, int))GetProcAddressW(h, W("recv"));
    ws.select = (int (*)(int, FDSET *, FDSET *, FDSET *, const TIMEVAL *))GetProcAddressW(h, W("select"));
    ws.close = (int (*)(unsigned))GetProcAddressW(h, W("closesocket"));
    ws.ioctl = (int (*)(unsigned, long, unsigned *))GetProcAddressW(h, W("ioctlsocket"));
    ws.error = (int (*)(void))GetProcAddressW(h, W("WSAGetLastError"));
    if (!ws.startup || !ws.socket || !ws.connect || !ws.send || !ws.recv || !ws.select || !ws.close || !ws.ioctl || !ws.error) { mlog("stream: ws2.dll lacks a function"); return 0; }
    if (ws.startup(0x0202, wsadata)) { mlog("stream: WSAStartup failed"); return 0; }
    state = 1; return 1; }

#define RING (128 * 1024)     /* ~8 s at 128 kbps */
static unsigned char ring[RING]; static unsigned ring_head, ring_len;
static void ring_put(const unsigned char *p, unsigned n) { while (n--) { ring[(ring_head + ring_len) % RING] = *p++; ring_len++; } }
static unsigned ring_get(unsigned char *p, unsigned n) { unsigned i; if (n > ring_len) n = ring_len;
    for (i = 0; i < n; i++) p[i] = ring[(ring_head + i) % RING]; ring_head = (ring_head + n) % RING; ring_len -= n; return n; }
static int streaming;
static struct {
    unsigned sock; int live, fatal, eof, attempts, err, ranged;
    unsigned metaint, to_meta, meta_want, meta_have, in_meta, br;
    uint64_t length, pos, skip;          /* Content-Length of the resource (0 = live), raw body bytes had, bytes to drop after a 200 to a Range */
    DWORD good_since, last_data, retry_at; unsigned connects;
    char url[264], key[80], type[48], meta[16 * 255 + 1];
} ns;
static int lower_eq(const char *a, const char *b, unsigned n) { while (n--) { if (lower(*a) != lower(*b)) return 0; if (!*a) return 1; a++, b++; } return 1; }
static unsigned dec(const char *s) { unsigned v = 0; while (*s == ' ') s++; while (*s >= '0' && *s <= '9') v = v * 10 + (unsigned)(*s++ - '0'); return v; }
static int utf8_ok(const char *s) { const unsigned char *p = (const unsigned char *)s;
    while (*p) { unsigned k = *p < 0x80 ? 0 : (*p & 0xe0) == 0xc0 ? 1 : (*p & 0xf0) == 0xe0 ? 2 : (*p & 0xf8) == 0xf0 ? 3 : 9; if (k == 9) return 0;
        for (p++; k; k--, p++) if ((*p & 0xc0) != 0x80) return 0; }
    return 1; }
static void set_text(unsigned short *dst, const char *s) { unsigned i;   /* ICY text: UTF-8 if it is valid UTF-8, else Latin-1 */
    if (utf8_ok(s)) { copy_text(dst, s); return; }
    for (i = 0; s[i] && i < 95; i++) dst[i] = (unsigned char)s[i]; dst[i] = 0; }
static void icy_meta(void) { char *t = ns.meta, *e;
    ns.meta[ns.meta_have] = 0;
    for (; *t; t++) if (lower_eq(t, "StreamTitle='", 13)) break; if (!*t) return; t += 13;
    for (e = t; *e && !(e[0] == '\'' && (e[1] == ';' || !e[1])); e++) {} *e = 0;
    { unsigned short tmp[96]; set_text(tmp, t); if (memcmp(tmp, ctl->title, sizeof tmp)) { memcpy(ctl->title, tmp, sizeof tmp); mlog("stream title %.100s", t); } } }
static void net_feed(const unsigned char *p, unsigned n) {   /* raw body bytes -> ring (+ metadata) */
    while (n) { unsigned k = n;
        if (ns.skip) { if (k > ns.skip) k = (unsigned)ns.skip; ns.skip -= k; ns.pos += k; p += k; n -= k; continue; }
        if (ns.in_meta) { if (k > ns.meta_want - ns.meta_have) k = ns.meta_want - ns.meta_have;
            memcpy(ns.meta + ns.meta_have, p, k); ns.meta_have += k;
            if (ns.meta_have == ns.meta_want) { icy_meta(); ns.in_meta = 0; ns.to_meta = ns.metaint; } }
        else if (ns.metaint && !ns.to_meta) { k = 1; ns.meta_want = *p * 16u; ns.meta_have = 0; if (ns.meta_want) ns.in_meta = 1; else ns.to_meta = ns.metaint; }
        else { if (ns.metaint && k > ns.to_meta) k = ns.to_meta; ring_put(p, k); if (ns.metaint) ns.to_meta -= k; }
        ns.pos += k; p += k; n -= k; } }
static void net_drop(const char *why, int err) { static const unsigned backoff[3] = {1000, 4000, 10000};
    if (ns.live) { ws.close(ns.sock); ns.live = 0; }
    if (err) ns.err = err;
    if (ns.fatal || ns.eof) return;
    if (ns.attempts >= 3) { ns.fatal = 1; mlog("stream: %s (error %d), out of reconnects", why, ns.err); return; }
    ns.retry_at = GetTickCount() + backoff[ns.attempts];
    mlog("stream: %s (error %d) after %u bytes; reconnect %d/3 in %u ms", why, ns.err, (unsigned)ns.pos, ns.attempts + 1, backoff[ns.attempts]); }
static int net_abort(void);
static int net_connect(void) {   /* 1 connected (headers read), 0 failed: net_drop decides whether to retry */
    struct { unsigned short family, port; unsigned addr; unsigned char zero[8]; } sa = { 2, 0x901f, 0x01004d0au, {0} };  /* 10.77.0.1:8080 */
    static char req[3072], hdr[4097]; unsigned one = 1, zero = 0, s, hl = 0, i, n = 0, body = 0; FDSET w, e; TIMEVAL tv = { 1, 0 };
    DWORD t0 = GetTickCount(); int k, status;
    ns.connects++; ns.live = 0;
    s = ws.socket(2, 1, 6); if (s == 0xffffffffu) { net_drop("no socket", ws.error()); return 0; }
    ns.sock = s; ns.live = 1;   /* so net_drop closes it */
    ws.ioctl(s, (long)0x8004667eu, &one);   /* FIONBIO: connect with a timeout */
    if (ws.connect(s, &sa, sizeof sa) && (k = ws.error()) != 10035) { net_drop("connect failed", k); return 0; }
    for (i = 0; ; i++) {   /* 1 s selects, 5 s in all: the heartbeat keeps going (G Market restarts a player silent for 4 s) */
        w.count = e.count = 1; w.fd[0] = e.fd[0] = s; ctl->heartbeat = GetTickCount();
        k = ws.select(0, 0, &w, &e, &tv);
        if (k < 0 || e.count) { net_drop("gateway unreachable", 10061); return 0; }
        if (k && w.count) break;
        if (i >= 4 || net_abort()) { net_drop("gateway unreachable", 10060); return 0; } }
    ws.ioctl(s, (long)0x8004667eu, &zero);
    memcpy(req, "GET /stream?url=", 16); n = 16;
    for (i = 0; ns.url[i] && n < 900; i++) { unsigned char c = (unsigned char)ns.url[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~') req[n++] = (char)c;
        else { req[n++] = '%'; req[n++] = "0123456789ABCDEF"[c >> 4]; req[n++] = "0123456789ABCDEF"[c & 15]; } }
    n += (unsigned)snprintf(req + n, sizeof req - n, " HTTP/1.0\r\nHost: 10.77.0.1:8080\r\nUser-Agent: AzeraMusic\r\nIcy-MetaData: 1\r\n");
    if (ns.key[0]) n += (unsigned)snprintf(req + n, sizeof req - n, "X-Car-Key: %s\r\n", ns.key);
    ns.ranged = ns.pos && ns.length && !ns.metaint;   /* resume a podcast where it dropped; live radio just rejoins */
    if (ns.ranged) n += (unsigned)snprintf(req + n, sizeof req - n, "Range: bytes=%u-\r\n", (unsigned)ns.pos);
    n += (unsigned)snprintf(req + n, sizeof req - n, "\r\n");
    for (i = 0; i < n; i += (unsigned)k) if ((k = ws.send(s, req + i, (int)(n - i), 0)) <= 0) { net_drop("send failed", ws.error()); return 0; }
    for (;;) {   /* response headers, 10 s at most */
        FDSET r; TIMEVAL t = { 1, 0 }; r.count = 1; r.fd[0] = s;
        for (i = 0; i + 1 < hl; i++) { if (hdr[i] == '\n' && hdr[i + 1] == '\n') { body = i + 2; break; } if (i + 3 < hl && hdr[i] == '\r' && hdr[i + 1] == '\n' && hdr[i + 2] == '\r' && hdr[i + 3] == '\n') { body = i + 4; break; } }
        if (body) break;
        if (hl >= sizeof hdr - 1) { net_drop("headers too long", 0); return 0; }
        if (GetTickCount() - t0 > 15000 || net_abort()) { net_drop("no answer", 10060); return 0; }
        ctl->heartbeat = GetTickCount();
        k = ws.select(0, &r, 0, 0, &t); if (k < 0) { net_drop("select failed", ws.error()); return 0; } if (!k) continue;
        k = ws.recv(s, hdr + hl, (int)(sizeof hdr - 1 - hl), 0); if (k <= 0) { net_drop("closed before headers", k ? ws.error() : 10054); return 0; }
        hl += (unsigned)k; }
    hdr[body - 1] = 0;
    for (i = 0; hdr[i] && hdr[i] != ' '; i++) {} status = (int)dec(hdr + i);   /* "HTTP/1.x 200 OK" or "ICY 200 OK" */
    mlog("stream: connection %u answered %d", ns.connects, status);
    if (status != 200 && status != 206) {
        if (status == 429 || status >= 500 || !status) { net_drop("gateway busy or upstream failed", status); return 0; }
        ns.err = status; ns.fatal = 1; mlog("stream: refused with %d, not retrying", status); net_drop("refused", 0); return 0; }
    {   char *l = hdr; unsigned metaint = 0;
        while ((l = strchr(l, '\n')) != 0) { char *v; l++;
            for (v = l; *v && *v != ':' && *v != '\n'; v++) {} if (*v != ':') continue; v++; while (*v == ' ') v++;
            if (lower_eq(l, "icy-metaint:", 12)) metaint = dec(v);
            else if (lower_eq(l, "icy-br:", 7)) ns.br = dec(v);
            else if (lower_eq(l, "content-length:", 15) && ns.connects == 1 && status == 200) ns.length = dec(v);
            else if (lower_eq(l, "content-type:", 13)) { for (i = 0; i < sizeof ns.type - 1 && v[i] > ' ' && v[i] != ';'; i++) ns.type[i] = (char)lower(v[i]); ns.type[i] = 0; }
            else if (lower_eq(l, "icy-name:", 9)) { char name[96]; for (i = 0; i < 95 && v[i] && v[i] != '\r' && v[i] != '\n'; i++) name[i] = v[i]; name[i] = 0;
                if (name[0]) { set_text(ctl->artist, name); set_text(ctl->file, name); } } }
        ns.metaint = metaint > 0 && metaint < 1000000 ? metaint : 0; ns.to_meta = ns.metaint; ns.in_meta = 0; }
    if (status == 200 && ns.ranged) { ns.skip = ns.pos; ns.pos = 0; mlog("stream: no Range support, skipping %u bytes", (unsigned)ns.skip); }
    ns.good_since = ns.last_data = GetTickCount();
    mlog("stream: metaint %u br %u length %u type %s", ns.metaint, ns.br, (unsigned)ns.length, ns.type);
    if (hl > body) net_feed((const unsigned char *)hdr + body, hl - body);
    return 1; }
/* Waits up to wait_ms for audio (or the reconnect time), filling the ring. */
static void net_pump(unsigned wait_ms) { DWORD now = GetTickCount(); unsigned rounds = 0;
    if (!ns.live) {
        if (ns.fatal || ns.eof) { Sleep(wait_ms); return; }
        if ((int)(now - ns.retry_at) < 0) { unsigned left = ns.retry_at - now; Sleep(left < wait_ms ? left : wait_ms); return; }
        ns.attempts++; mlog("stream: reconnect %d/3", ns.attempts);
        net_connect(); return; }
    if (ns.attempts && now - ns.good_since >= 60000) { mlog("stream: steady for 60 s, reconnect budget refilled"); ns.attempts = 0; }
    do { FDSET r; TIMEVAL tv; static unsigned char buf[4096]; unsigned room = RING - ring_len; int k;
        if (room < 512) { ns.last_data = now; Sleep(wait_ms); return; }   /* full: the decoder is behind, not the network */
        r.count = 1; r.fd[0] = ns.sock; tv.sec = (long)(wait_ms / 1000); tv.usec = (long)(wait_ms % 1000) * 1000;
        k = ws.select(0, &r, 0, 0, &tv);
        if (k < 0) { net_drop("select failed", ws.error()); return; }
        if (!k) { if (GetTickCount() - ns.last_data > 10000) net_drop("no data for 10 s", 10060); return; }
        k = ws.recv(ns.sock, (char *)buf, (int)(room < sizeof buf ? room : sizeof buf), 0);
        if (k <= 0) { if (ns.length && ns.pos >= ns.length) { ns.eof = 1; net_drop("ended", 0); } else net_drop(k ? "receive failed" : "dropped", k ? ws.error() : 10054); return; }
        ns.last_data = GetTickCount(); net_feed(buf, (unsigned)k);
        if (ns.length && ns.pos >= ns.length) { ns.eof = 1; net_drop("complete", 0); return; }
        wait_ms = 0; } while (++rounds < 8); }
/* A command the stream must give way to (anything but pause/resume/next/prev), or G Market gone. */
static int net_abort(void) { unsigned c = ctl->command;
    return viewer_gone() || (ctl->command_seq != ctl->done_seq && c != GM_MUSIC_CMD_PAUSE && c != GM_MUSIC_CMD_RESUME && c != GM_MUSIC_CMD_NEXT && c != GM_MUSIC_CMD_PREV); }
static int net_read(void *o, uint8_t *buf, int n) { (void)o;
    for (;;) {
        net_pump(ring_len ? 0 : 200);
        if (ring_len) return (int)ring_get(buf, (unsigned)n);
        if (ns.eof) return AVERROR_EOF;
        if (ns.fatal) return AVERROR(EIO);
        if (net_abort()) return AVERROR_EXIT;
        ctl->heartbeat = GetTickCount(); } }
static int64_t net_seek(void *o, int64_t off, int whence) { (void)o; (void)off; (void)whence; return -1; }   /* AVSEEK_SIZE too: unknown */
/* Connects and buffers ~2 s; 0 when the stream could not start (ctl->error set) or a command is waiting. */
static int net_open(const unsigned short *url) { unsigned i, target; HANDLE f; DWORD got = 0, t0;
    memset(&ns, 0, sizeof ns); ring_head = ring_len = 0;
    for (i = 0; url[i] && i < sizeof ns.url - 4; i++) { unsigned c = url[i];   /* UTF-16 -> UTF-8 */
        if (c < 0x80) ns.url[i] = (char)c; else break; }   /* station URLs are ASCII; anything else is cut (and logged) */
    ns.url[i] = 0; if (url[i]) mlog("stream: URL has non-ASCII at %u, cut", i);
    f = CreateFileW(W("\\DiskA3\\GMarket\\car-key.txt"), 0x80000000u, 1, 0, 3, 0x80, 0);
    if (f != (HANDLE)0xffffffffu) { char k[80]; unsigned o = 0; ReadFile(f, k, sizeof k - 1, &got, 0); CloseHandle(f);
        for (i = 0; i < got; i++) if (k[i] > ' ') ns.key[o++] = k[i]; ns.key[o] = 0; }
    if (!ns.key[0]) mlog("stream: no car key");
    mlog("stream open %.120s", ns.url);
    if (!ws_load()) { ctl->error = 10091; return 0; }
    if (!net_connect() && ns.fatal) { ctl->error = (unsigned)ns.err; return 0; }
    target = ns.br ? ns.br * 250u : 40000u; if (target < 8192) target = 8192; if (target > RING / 2) target = RING / 2;
    for (t0 = GetTickCount(); ring_len < target && !ns.eof && !ns.fatal && GetTickCount() - t0 < 8000; ) {
        if (net_abort()) return 0;
        ctl->heartbeat = GetTickCount(); net_pump(200); if (!ns.live) t0 = GetTickCount(); }
    mlog("stream: buffered %u of %u bytes in %u ms", ring_len, target, (unsigned)(GetTickCount() - t0));
    if (!ring_len && ns.fatal) { ctl->error = (unsigned)ns.err; return 0; }
    return 1; }
/* Format of the first buffered bytes: mp3 or ADTS-AAC by content, else the server's Content-Type, else FFmpeg probes. */
static const AVInputFormat *net_format(void) { static unsigned char probe[16384 + AVPROBE_PADDING_SIZE]; AVProbeData pd; const AVInputFormat *f; unsigned i, n = ring_len < 16384 ? ring_len : 16384;
    for (i = 0; i < n; i++) probe[i] = ring[(ring_head + i) % RING]; memset(probe + n, 0, AVPROBE_PADDING_SIZE);
    pd.filename = ""; pd.buf = probe; pd.buf_size = (int)n; pd.mime_type = 0;
    f = av_probe_input_format(&pd, 1);
    if (f && (!strcmp(f->name, "mp3") || !strcmp(f->name, "aac"))) return f;
    if (!strcmp(ns.type, "audio/mpeg") || !strcmp(ns.type, "audio/mp3")) return av_find_input_format("mp3");
    if (!strcmp(ns.type, "audio/aac") || !strcmp(ns.type, "audio/aacp") || !strcmp(ns.type, "audio/x-aac")) return av_find_input_format("aac");
    return f; }

static unsigned play_start_ms, play_flags;
/* Synthesize a brief (~260 ms) bandpass-filtered FM tuning static swoosh on wave device 0
 * when tuning a Decades radio station. Integer only (no floats/NEON). */
static void emit_tune_static(void) {
    unsigned total = out_rate * 260u / 1000u, att = out_rate * 25u / 1000u, rel = out_rate * 90u / 1000u, i;
    uint32_t lfsr = (GetTickCount() ^ 0x5a3c9e17u) | 1u;
    int lp = 0, hp = 0, prev_in = 0;
    for (i = 0; i < total; i++) {
        int raw, env, s;
        short *o = &pcm[fill_buf][fill_frames * out_ch];
        lfsr ^= lfsr << 13; lfsr ^= lfsr >> 17; lfsr ^= lfsr << 5;
        raw = (int)(int16_t)(lfsr & 0xffffu);
        /* simple 1-pole high-pass + low-pass for warm FM radio hiss */
        hp = ((hp + raw - prev_in) * 7) >> 3;
        prev_in = raw;
        lp += (hp - lp) >> 2;
        env = i < att ? (int)(i * 256u / (att ? att : 1u)) : (i + rel > total ? (int)((total - i) * 256u / (rel ? rel : 1u)) : 256);
        s = (lp * env) >> 11;
        if (s > 12000) s = 12000; else if (s < -12000) s = -12000;
        o[0] = (short)s;
        if (out_ch == 2) o[1] = (short)s;
        if (++fill_frames == BFRAMES) { while (queued() >= NBUF - 1) { ctl->heartbeat = GetTickCount(); Sleep(10); } if (!submit()) ctl->error = 33; }
    }
}

/* The command that interrupted a stream (QUIT when G Market is gone). */
static int stream_abort_result(void) { int c = command(); return c ? c : GM_MUSIC_CMD_QUIT; }
/* Play track `cur` (or the stream in ctl->path); returns the next action: 0 ended normally, else a command. */
static int play_track(void) {
    unsigned short path[360]; unsigned i, n = 0; AVFormatContext *fc = 0; AVIOContext *io = 0; AVCodecContext *cc = 0;
    AVPacket *pkt = av_packet_alloc(); AVFrame *fr = av_frame_alloc(); int stream, r, result = 0; unsigned char *iobuf;
    AVDictionaryEntry *t; const AVInputFormat *ifmt = 0;
    unsigned base_pos_ms = 0, loop_one = !streaming && (play_flags & GM_MUSIC_FLAG_LOOP_ONE) != 0;
    unsigned fade_total = 0, fade_pos = 0, decoded_since_seek = 0;
    unsigned file_size = 0, id3_size = 0;
    DWORD rate_at = 0; unsigned rate_pos = 0;
    for (i = 0; dir[i] && n < 258; i++) path[n++] = dir[i]; path[n++] = '\\'; for (i = 0; names[cur][i] && n < 358; i++) path[n++] = names[cur][i]; path[n] = 0;
    ctl->error = 0; ctl->duration_ms = 0; ctl->track = cur + 1; ctl->tracks = tracks;
    memcpy(ctl->file, names[cur], sizeof ctl->file); ctl->title[0] = ctl->artist[0] = 0;
    publish_pos(0, 0, GM_MUSIC_LOADING);
    ctl->heartbeat = GetTickCount();
    mlog("track %u/%u open (start %u ms flags %u)", cur + 1, tracks, play_start_ms, play_flags);
    if (streaming) {
        if (!net_open(ctl->path)) { if (net_abort()) result = stream_abort_result(); else publish_pos(0, 0, GM_MUSIC_ERROR); goto out; }
        iobuf = av_malloc(32768); io = iobuf ? avio_alloc_context(iobuf, 32768, 0, 0, net_read, 0, net_seek) : 0;
        if (io) io->seekable = 0;
        ifmt = net_format(); mlog("stream format %s (content-type %s)", ifmt ? ifmt->name : "probe", ns.type);
    } else {
        file = CreateFileW(path, 0x80000000u, 1, 0, 3, 0x80, 0);
        if (file == (HANDLE)0xffffffffu) { ctl->error = GetLastError(); publish_pos(0, 0, GM_MUSIC_ERROR); goto out; }
        file_size = (unsigned)GetFileSize(file, 0);
        { unsigned char h10[10]; DWORD got = 0;
          if (ReadFile(file, h10, 10, &got, 0) && got == 10 && h10[0] == 'I' && h10[1] == 'D' && h10[2] == '3') {
              id3_size = 10u + (((unsigned)(h10[6] & 0x7fu) << 21) | ((unsigned)(h10[7] & 0x7fu) << 14) | ((unsigned)(h10[8] & 0x7fu) << 7) | (unsigned)(h10[9] & 0x7fu));
              if (h10[5] & 0x10u) id3_size += 10u;
              if (id3_size >= file_size) id3_size = 0;
          }
          SetFilePointer(file, 0, 0, 0); }
        mlog("file opened, %u bytes (id3 %u)", file_size, id3_size);
        iobuf = av_malloc(32768); io = iobuf ? avio_alloc_context(iobuf, 32768, 0, 0, io_read, 0, io_seek) : 0;
    }
    fc = avformat_alloc_context();
    if (!io || !fc) { ctl->error = 8; publish_pos(0, 0, GM_MUSIC_ERROR); goto out; }
    fc->pb = io; mlog("probing");
    if (streaming) { fc->probesize = 32768; fc->max_analyze_duration = AV_TIME_BASE; }   /* do not wait on the network to analyse */
    else if (loop_one) { fc->probesize = 16384; fc->max_analyze_duration = AV_TIME_BASE / 2; }   /* fast open for CBR Decades MP3s */
    if (avformat_open_input(&fc, 0, ifmt, 0) < 0) { fc = 0; goto open_failed; }
    mlog("opened %s, finding stream info", fc->iformat ? fc->iformat->name : "?");
    if (avformat_find_stream_info(fc, 0) < 0) {
open_failed:
        if (streaming && net_abort()) { result = stream_abort_result(); goto out; }
        ctl->error = streaming && ns.err ? (unsigned)ns.err : 13; publish_pos(0, 0, GM_MUSIC_ERROR); goto out; }
    mlog("format %s streams %u", fc->iformat ? fc->iformat->name : "?", fc->nb_streams);
    stream = av_find_best_stream(fc, AVMEDIA_TYPE_AUDIO, -1, -1, 0, 0);
    if (stream < 0) { ctl->error = 50; publish_pos(0, 0, GM_MUSIC_ERROR); goto out; }
    {   const AVCodec *codec = 0;
        /* MP3: prefer FFmpeg's fixed-point decoder; "mp3float" (listed first) is
         * float/NEON-heavy, which costs far more CPU on the head unit. */
        if (fc->streams[stream]->codecpar->codec_id == AV_CODEC_ID_MP3) codec = avcodec_find_decoder_by_name("mp3");
        if (!codec) codec = avcodec_find_decoder(fc->streams[stream]->codecpar->codec_id);
        cc = codec ? avcodec_alloc_context3(codec) : 0;
        if (!cc || avcodec_parameters_to_context(cc, fc->streams[stream]->codecpar) < 0 || avcodec_open2(cc, codec, 0) < 0) { ctl->error = 50; publish_pos(0, 0, GM_MUSIC_ERROR); goto out; } }
    if ((t = av_dict_get(fc->metadata, "title", 0, 0))) copy_text(ctl->title, t->value);
    if ((t = av_dict_get(fc->metadata, "artist", 0, 0))) copy_text(ctl->artist, t->value);
    if (fc->duration > 0 && !streaming) ctl->duration_ms = (unsigned)(fc->duration / 1000);
    if (streaming && ns.length) { int64_t br = fc->bit_rate > 0 ? fc->bit_rate : cc->bit_rate; if (br > 0) ctl->duration_ms = (unsigned)(ns.length * 8000 / (uint64_t)br); }   /* podcast */
    ctl->rate = (unsigned)cc->sample_rate; ctl->channels = (unsigned)cc->ch_layout.nb_channels; mlog("decoder %s %d Hz %d ch fmt %d", cc->codec->name, cc->sample_rate, cc->ch_layout.nb_channels, cc->sample_fmt);
    if (!streaming && play_start_ms > 0) {
        unsigned target = ctl->duration_ms ? (loop_one ? play_start_ms % ctl->duration_ms : (play_start_ms < ctl->duration_ms ? play_start_ms : 0)) : play_start_ms;
        if (target > 0) {
            int seeked = 0;
            /* O(1) CBR byte-offset seek for Decades MP3s: avoids FFmpeg's linear timestamp
             * scan across tens of MB over USB 1.1 (which took up to 22 s and tripped the 4 s heartbeat). */
            if (loop_one && ctl->duration_ms > 0 && file_size > id3_size + 4096u && fc->streams[stream]->codecpar->codec_id == AV_CODEC_ID_MP3) {
                uint64_t audio_bytes = (uint64_t)(file_size - id3_size);
                uint64_t byte_off = (uint64_t)id3_size + (audio_bytes * (uint64_t)target) / (uint64_t)ctl->duration_ms;
                if (byte_off + 4096u > (uint64_t)file_size) byte_off = (uint64_t)id3_size;
                if (av_seek_frame(fc, -1, (int64_t)byte_off, AVSEEK_FLAG_BYTE) >= 0) {
                    avcodec_flush_buffers(cc);
                    base_pos_ms = target;
                    seeked = 1;
                    mlog("fast byte seek to %u ms (off %u / %u)", target, (unsigned)byte_off, file_size);
                }
            }
            if (!seeked && av_seek_frame(fc, -1, (int64_t)target * 1000LL, AVSEEK_FLAG_BACKWARD) >= 0) {
                avcodec_flush_buffers(cc);
                base_pos_ms = target;
                mlog("seeked to %u ms", target);
            }
        }
    }
    if (!wave_open((unsigned)cc->sample_rate)) { ctl->error = 32; publish_pos(0, 0, GM_MUSIC_ERROR); goto out; }
    clk_reset(base_pos_ms, (int)loop_one);
    /* Publish initial (position_ms, position_tick=0) BEFORE state=GM_MUSIC_PLAYING;
     * position_tick arms once playback actually advances past AUDIO_OUT_LATENCY_MS. */
    publish_pos(base_pos_ms, 0, GM_MUSIC_PLAYING);
    ctl->heartbeat = GetTickCount();
    if (!streaming && (play_flags & GM_MUSIC_FLAG_TUNE_STATIC)) {
        emit_tune_static();
        fade_total = out_rate * 120u / 1000u;
        fade_pos = 0;
    }
    clk.played_origin = frames_written + fill_frames;
    rate_at = GetTickCount(); rate_pos = base_pos_ms;
    mlog("playing");
    for (;;) {
        int c = command();
        if (c == GM_MUSIC_CMD_PAUSE && !clk.paused) {
            waveOutPause(wave);
            poll_playback_pos(GetTickCount(), 0);
            clk.paused = 1;
            clk.last_adv_tick = 0;
            publish_pos(clk.cur_pos_ms, 0, GM_MUSIC_PAUSED);
        } else if (c == GM_MUSIC_CMD_RESUME && clk.paused) {
            DWORD now;
            waveOutRestart(wave);
            reanchor_wave_sample();
            clk.paused = 0;
            now = GetTickCount();
            clk.last_adv_tick = now;
            ctl->heartbeat = now;
            publish_pos(clk.cur_pos_ms, now, GM_MUSIC_PLAYING);
        } else if ((streaming || loop_one) && (c == GM_MUSIC_CMD_NEXT || c == GM_MUSIC_CMD_PREV)) mlog("station: command %d ignored", c);
        else if (c && c != GM_MUSIC_CMD_PAUSE && c != GM_MUSIC_CMD_RESUME) { result = c; break; }
        if (viewer_gone()) { result = GM_MUSIC_CMD_QUIT; break; }
        {   DWORD now = GetTickCount();
            poll_playback_pos(now, 0);
            /* every 5 s: how fast playback really advances (100 = real time) */
            if (!rate_at || clk.cur_pos_ms < rate_pos) { rate_at = now; rate_pos = clk.cur_pos_ms; }
            else if (now - rate_at >= 5000) {
                mlog("speed %u%% (played %u ms in %u ms), queued %u of %u", (clk.cur_pos_ms - rate_pos) * 100u / (now - rate_at),
                     clk.cur_pos_ms - rate_pos, (unsigned)(now - rate_at), queued(), NBUF);
                rate_at = now; rate_pos = clk.cur_pos_ms; } }
        if (clk.paused || queued() >= NBUF - 1) { if (streaming) net_pump(20); else Sleep(clk.paused ? 20 : 10); continue; }
        r = av_read_frame(fc, pkt);
        if (r < 0 && streaming) {   /* AVERROR_EXIT: a command is waiting; else the stream ended or is lost */
            if (r == AVERROR_EXIT || net_abort()) { result = stream_abort_result(); break; }
            if (fill_frames) submit();
            while (queued() && !net_abort()) { poll_playback_pos(GetTickCount(), 0); Sleep(15); }
            if (net_abort()) { result = stream_abort_result(); break; }
            if (!ns.eof) { ctl->error = ns.err ? (unsigned)ns.err : 10054; publish_pos(clk.cur_pos_ms, 0, GM_MUSIC_ERROR); }
            result = 0; break; }
        if (r < 0 && loop_one && decoded_since_seek > 0) {
            int wrapped = (fc->streams[stream]->codecpar->codec_id == AV_CODEC_ID_MP3 && file_size > id3_size + 4096u)
                ? (av_seek_frame(fc, -1, (int64_t)id3_size, AVSEEK_FLAG_BYTE) >= 0)
                : (av_seek_frame(fc, -1, 0, AVSEEK_FLAG_BACKWARD) >= 0);
            if (wrapped) {
                avcodec_flush_buffers(cc);
                clk.base_pos_ms = 0;
                clk.played_origin = frames_written + fill_frames;
                clk.cur_pos_ms = 0;
                clk.last_adv_tick = 0;
                publish_pos(0, 0, 0xffffffffu);
                decoded_since_seek = 0;
                rate_at = GetTickCount(); rate_pos = 0;
                mlog("station loop wrap to 0 ms");
                continue;
            }
        }
        if (r < 0) {
            if (fill_frames) submit();
            result = 0;
            while (queued()) {
                int ec = command();
                if (ec == GM_MUSIC_CMD_PAUSE && !clk.paused) {
                    waveOutPause(wave);
                    poll_playback_pos(GetTickCount(), 0);
                    clk.paused = 1;
                    clk.last_adv_tick = 0;
                    publish_pos(clk.cur_pos_ms, 0, GM_MUSIC_PAUSED);
                } else if (ec == GM_MUSIC_CMD_RESUME && clk.paused) {
                    DWORD now;
                    waveOutRestart(wave);
                    reanchor_wave_sample();
                    clk.paused = 0;
                    now = GetTickCount();
                    clk.last_adv_tick = now;
                    ctl->heartbeat = now;
                    publish_pos(clk.cur_pos_ms, now, GM_MUSIC_PLAYING);
                } else if (loop_one && (ec == GM_MUSIC_CMD_NEXT || ec == GM_MUSIC_CMD_PREV)) {
                    mlog("station: command %d ignored", ec);
                } else if (ec && ec != GM_MUSIC_CMD_PAUSE && ec != GM_MUSIC_CMD_RESUME) {
                    result = ec;
                    break;
                }
                if (viewer_gone()) { result = GM_MUSIC_CMD_QUIT; break; }
                poll_playback_pos(GetTickCount(), 0);
                Sleep(clk.paused ? 20 : 10);
            }
            break;
        }
        if (pkt->stream_index != stream) { av_packet_unref(pkt); continue; }
        if (avcodec_send_packet(cc, pkt) < 0) { av_packet_unref(pkt); continue; }
        av_packet_unref(pkt);
        while (avcodec_receive_frame(cc, fr) == 0) {
            int ch = fr->ch_layout.nb_channels, k, s; unsigned f; int planar = av_sample_fmt_is_planar(fr->format), fmtc = av_get_packed_sample_fmt(fr->format);
            unsigned step = out_rate == (unsigned)fr->sample_rate ? 65536u : (unsigned)(((uint64_t)fr->sample_rate << 16) / out_rate), pos = 0;
            decoded_since_seek++;
            while ((f = pos >> 16) < (unsigned)fr->nb_samples) {
                short *o = &pcm[fill_buf][fill_frames * out_ch]; int mix[2];
                for (k = 0; k < 2; k++) { int c2 = k < ch ? k : 0; int v = 0;
                    if (fmtc == AV_SAMPLE_FMT_FLT) { float x = planar ? ((const float *)fr->extended_data[c2])[f] : ((const float *)fr->extended_data[0])[f * ch + c2]; v = (int)(x * 32767.0f); }
                    else if (fmtc == AV_SAMPLE_FMT_S16) v = planar ? ((const int16_t *)fr->extended_data[c2])[f] : ((const int16_t *)fr->extended_data[0])[f * ch + c2];
                    else if (fmtc == AV_SAMPLE_FMT_S32) v = (planar ? ((const int32_t *)fr->extended_data[c2])[f] : ((const int32_t *)fr->extended_data[0])[f * ch + c2]) >> 16;
                    else if (fmtc == AV_SAMPLE_FMT_DBL) v = (int)((planar ? ((const double *)fr->extended_data[c2])[f] : ((const double *)fr->extended_data[0])[f * ch + c2]) * 32767.0);
                    mix[k] = v; }
                if (fade_pos < fade_total) {
                    int gain = (int)(fade_pos * 256u / fade_total);
                    mix[0] = (mix[0] * gain) >> 8;
                    mix[1] = (mix[1] * gain) >> 8;
                    fade_pos++;
                }
                if (out_ch == 1) { s = (mix[0] + mix[1]) / 2; o[0] = (short)(s > 32767 ? 32767 : s < -32768 ? -32768 : s); }
                else for (k = 0; k < 2; k++) { s = mix[k] > 32767 ? 32767 : mix[k] < -32768 ? -32768 : mix[k]; o[k] = (short)s; }
                if (++fill_frames == BFRAMES) {
                    while (queued() >= NBUF - 1) {
                        poll_playback_pos(GetTickCount(), 0);
                        Sleep(10);
                    }
                    if (!submit()) { ctl->error = 33; }
                }
                pos += step;
            }
        }
    }
out:
    mlog("track end result %d state %u error %u frames %u", result, ctl->state, ctl->error, (unsigned)frames_written);
    if (result && wave) waveOutReset(wave);
    if (cc) avcodec_free_context(&cc);
    if (fc) avformat_close_input(&fc);
    if (io) { av_freep(&io->buffer); avio_context_free(&io); }
    if (file != (HANDLE)0xffffffffu) { CloseHandle(file); file = (HANDLE)0xffffffffu; }
    if (streaming && ns.live) { ws.close(ns.sock); ns.live = 0; }
    if (streaming) mlog("stream closed after %u connections, %u bytes", ns.connects, (unsigned)ns.pos);
    av_packet_free(&pkt); av_frame_free(&fr);
    if (ctl->state == GM_MUSIC_ERROR && !result && !streaming) { Sleep(1500); result = GM_MUSIC_CMD_NEXT; }  /* skip unplayable files */
    return result;
}

static void music_main(void) __attribute__((noreturn, used));
__attribute__((naked)) void CollectorEntry(void) { __asm__ volatile("bic sp, sp, #15\n\tb music_main"); }
static void music_main(void) {
    HANDLE single = CreateMutexW(0, 0, W("AzeraMusic.Player.v1")), m; int next = 0;
    if (!single || GetLastError() == 183) ExitThread(0);
    m = CreateFileMappingW((HANDLE)0xffffffffu, 0, 4, 0, sizeof(GM_MUSIC_SHARED), W("AzeraMusic.Control.v1"));
    ctl = m ? (GM_MUSIC_SHARED *)MapViewOfFile(m, 2, 0, 0, sizeof(GM_MUSIC_SHARED)) : 0;
    if (!ctl) ExitThread(2);
    ctl->magic = GM_MUSIC_MAGIC; ctl->size = sizeof *ctl; publish_pos(0, 0, GM_MUSIC_IDLE); ctl->heartbeat = GetTickCount();
    { unsigned short p[272]; DWORD n = GetModuleFileNameW(0, p, 240); static const char t[] = "AzeraMusic.device1"; unsigned i; HANDLE f;
      while (n && p[n - 1] != 92) n--; for (i = 0; i < sizeof t; i++) p[n + i] = (unsigned short)t[i];
      f = CreateFileW(p, 0x80000000u, 1, 0, 3, 0x80, 0); if (f != (HANDLE)0xffffffffu) { CloseHandle(f); wave_device = 1; } }
    /* No NEON on the car: CE enables the FP unit lazily and its trap does not know NEON
     * instructions (0xC000001D on vmov.i32 in the 1.5.0-1.8.0 crash dumps). C is built
     * VFP-only (ce_build --vfp-c); this keeps FFmpeg off its NEON assembly too. */
    av_force_cpu_flags(AV_CPU_FLAG_ARMV5TE | AV_CPU_FLAG_ARMV6 | AV_CPU_FLAG_ARMV6T2 | AV_CPU_FLAG_VFP | AV_CPU_FLAG_VFPV3);
    av_log_set_level(AV_LOG_ERROR); av_log_set_callback(quiet_log); log_open(wave_device == 1);
    mlog("player start t=%u build " __DATE__ " " __TIME__ " wave device %u", (unsigned)GetTickCount(), wave_device);
    for (;;) {
        int c = next ? next : command(); next = 0;
        ctl->heartbeat = GetTickCount();
        if (c > GM_MUSIC_CMD_PLAY) mlog("command %d", c);   /* logged here: a log branch in the chain below used to swallow Next / Previous */
        if (c == GM_MUSIC_CMD_QUIT || viewer_gone()) break;
        if (c == GM_MUSIC_CMD_PLAY) { const unsigned short *u = ctl->path; mlog_path("play", u);
            play_start_ms = ctl->start_ms; play_flags = ctl->flags;
            streaming = u[0] == 'h' && u[1] == 't' && u[2] == 't' && u[3] == 'p' && u[4] == ':' && u[5] == '/' && u[6] == '/';
            if (streaming) { unsigned i; for (i = 0; i < 95 && u[7 + i]; i++) names[0][i] = u[7 + i]; names[0][i] = 0; tracks = 1; cur = 0; }   /* no playlist for URLs */
            else if (play_flags & GM_MUSIC_FLAG_LOOP_ONE) { unsigned i, n = 0, cut = 0, k;
                while (u[n] && n < 259) { if (u[n] == '\\') cut = n; dir[n] = u[n]; n++; } dir[cut] = 0;
                for (i = 0, k = cut + 1; k < n && i < 95; k++) names[0][i++] = u[k]; names[0][i] = 0;
                tracks = 1; cur = 0; mlog("single station mode: start %u ms flags %u", play_start_ms, play_flags); }
            else { scan(ctl->path); mlog("scan: %u tracks, starting %u", tracks, cur + 1); }
            c = 1; }
        else if ((streaming || (play_flags & GM_MUSIC_FLAG_LOOP_ONE)) && (c == GM_MUSIC_CMD_NEXT || c == GM_MUSIC_CMD_PREV)) c = 0;   /* one station, G Market switches stations */
        else if (c == GM_MUSIC_CMD_NEXT && tracks) { cur = (cur + 1) % tracks; play_start_ms = 0; play_flags = 0; c = 1; }
        else if (c == GM_MUSIC_CMD_PREV && tracks) { cur = cur ? cur - 1 : tracks - 1; play_start_ms = 0; play_flags = 0; c = 1; }
        else if (c == GM_MUSIC_CMD_STOP) { wave_close(); publish_pos(0, 0, GM_MUSIC_IDLE); c = 0; }
        else c = 0;
        if (c) {
            int r = play_track();
            if (r == 0) { if (cur + 1 < tracks) { cur++; next = -1; } else { if (ctl->state != GM_MUSIC_ERROR) publish_pos(clk.cur_pos_ms, 0, GM_MUSIC_ENDED); wave_close(); } }
            else if (r == GM_MUSIC_CMD_QUIT) break;
            else if (r == GM_MUSIC_CMD_STOP) { wave_close(); publish_pos(0, 0, GM_MUSIC_IDLE); }
            else next = r;
            if (next == -1) { next = 0; r = play_track(); while (r == 0 && cur + 1 < tracks) { cur++; r = play_track(); }
                if (r == 0) { if (ctl->state != GM_MUSIC_ERROR) publish_pos(clk.cur_pos_ms, 0, GM_MUSIC_ENDED); wave_close(); } else if (r == GM_MUSIC_CMD_QUIT) break; else if (r == GM_MUSIC_CMD_STOP) { wave_close(); publish_pos(0, 0, GM_MUSIC_IDLE); } else next = r; }
            continue;
        }
        Sleep(50);
    }
    wave_close(); publish_pos(0, 0, GM_MUSIC_IDLE); ctl->heartbeat = GetTickCount();
    ExitThread(0);
    for (;;) {}
}
