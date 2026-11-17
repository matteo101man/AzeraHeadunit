/* AzeraMusic.exe: G Market's USB music player for Windows CE (head unit).
 * Plays MP3, AAC/M4A, ALAC, FLAC and WAV files with FFmpeg through wave device 0
 * (the factory music output, used by the OEM USB player once the car is on
 * the USB source; G Market requests that source before starting playback).
 * Controlled through the shared block AzeraMusic.Control.v1
 * (usb-sky-menu/source-replacement/runtime/music-shared.h). Exits when G Market
 * stops its viewer heartbeat or sends QUIT. One process, one thread. */
#include "libavformat/avformat.h"
#include "libavcodec/avcodec.h"
#include "libavutil/log.h"
#include "libavutil/mem.h"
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
static void log_open(void) { static const char tail[] = "AzeraMusic.log"; DWORD n = GetModuleFileNameW(0, log_path, 240), i; HANDLE f;
    while (n && log_path[n - 1] != 92) n--; if (!n) { log_path[0] = 0; return; }
    for (i = 0; i < sizeof tail; i++) log_path[n + i] = (unsigned short)tail[i];
    f = CreateFileW(log_path, 0x40000000u, 1, 0, 2, 0x80, 0); if (f != (HANDLE)0xffffffffu) CloseHandle(f); }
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
static int io_read(void *o, uint8_t *buf, int n) { DWORD got = 0; int ok; (void)o; ok = ReadFile(file, buf, (DWORD)n, &got, 0); if (!ok) return AVERROR(EIO); return got ? (int)got : AVERROR_EOF; }
static int64_t io_seek(void *o, int64_t off, int whence) { (void)o;
    if (whence == AVSEEK_SIZE) return (int64_t)GetFileSize(file, 0);
    whence &= ~AVSEEK_FORCE; if (off > 0x7fffffff) return -1;
    return (int64_t)SetFilePointer(file, (int)off, 0, whence == SEEK_CUR ? 1 : whence == SEEK_END ? 2 : 0); }

/* ---- wave output ---- */
typedef struct { unsigned short tag, channels; DWORD rate, bytes; unsigned short align, bits, extra; } FMT;
typedef struct { void *data; DWORD length, recorded, user; volatile DWORD flags; DWORD loops; void *next; DWORD reserved; } HDR;
#define NBUF 8
#define BFRAMES 8192          /* ~190 ms at 44.1 kHz; 8 buffers absorb decoder stalls */
static HANDLE wave; static FMT fmt; static HDR hdr[NBUF]; static short pcm[NBUF][BFRAMES * 2]; static unsigned fill_buf, fill_frames;
static uint64_t frames_written; static unsigned out_rate, out_ch = 2, wave_device;
static void wave_close(void) { unsigned b;
    if (!wave) return; waveOutReset(wave);
    for (b = 0; b < NBUF; b++) if (hdr[b].flags & 2) waveOutUnprepareHeader(wave, &hdr[b], sizeof hdr[b]);
    waveOutClose(wave); wave = 0; }
/* Wave device 0 is the factory music output. The emulator's model of device 0
 * crashes its host, so a marker file next to the exe (AzeraMusic.device1,
 * staged only by the emulator launcher) selects device 1 there. */
static int wave_try(unsigned rate, unsigned ch) {
    fmt.tag = 1; fmt.channels = (unsigned short)ch; fmt.rate = rate; fmt.bits = 16; fmt.align = (unsigned short)(ch * 2); fmt.bytes = rate * ch * 2; fmt.extra = 0;
    return waveOutOpen(&wave, wave_device, &fmt, 0, 0, 0) == 0; }
static int wave_open(unsigned rate) { unsigned b;
    if (wave && out_rate == rate) return 1; wave_close();
    /* Device 1 is the factory prompt output: its verified format is 22 kHz mono (other rates
     * come out pitch-shifted in the emulator's capture), so use that format there first. */
    if (wave_device == 1 && wave_try(22000, 1)) out_ch = 1, out_rate = 22000;
    else if (wave_try(rate, 2)) out_ch = 2, out_rate = rate;
    else if (wave_try(44100, 2)) out_ch = 2, out_rate = 44100;
    else if (wave_try(22000, 1)) out_ch = 1, out_rate = 22000;
    else { wave = 0; return 0; }
    for (b = 0; b < NBUF; b++) { hdr[b].data = pcm[b]; hdr[b].flags = 1; } fill_buf = 0; fill_frames = 0; ctl->device = wave_device;
    mlog("wave device %u: %u Hz, %u ch", wave_device, out_rate, out_ch); return 1; }
static unsigned queued(void) { unsigned b, q = 0; for (b = 0; b < NBUF; b++) if (!(hdr[b].flags & 1)) q++; return q; }
/* AzeraAudio.Tap.v1: what is being played, for G Market's K.K. visualizer. */
#include "../../usb-sky-menu/source-replacement/runtime/audio-tap.h"
static AZERA_TAP *tap_view(void) { static AZERA_TAP *t; static HANDLE m;
    if (!t) { if (!m) m = CreateFileMappingW((HANDLE)0xffffffffu, 0, 4, 0, sizeof(AZERA_TAP), W("AzeraAudio.Tap.v1")); if (m) t = (AZERA_TAP *)MapViewOfFile(m, 2, 0, 0, sizeof(AZERA_TAP)); }
    return t; }
static int submit(void) { HDR *h = &hdr[fill_buf];
    if (h->flags & 2) waveOutUnprepareHeader(wave, h, sizeof *h);
    h->length = fill_frames * out_ch * 2; h->flags = 0; h->recorded = h->user = h->loops = 0;
    if (waveOutPrepareHeader(wave, h, sizeof *h) || waveOutWrite(wave, h, sizeof *h)) { h->flags = 1; return 0; }
    azera_tap_write(tap_view(), pcm[fill_buf], fill_frames, out_ch, out_rate, queued() * BFRAMES, GetTickCount());
    frames_written += fill_frames; fill_frames = 0; fill_buf = (fill_buf + 1) % NBUF; return 1; }

static void copy_text(unsigned short *dst, const char *src) { unsigned i = 0, o = 0; /* UTF-8 -> UTF-16 (BMP) */
    while (src && src[i] && o < 95) { unsigned c = (unsigned char)src[i++];
        if (c >= 0xe0 && src[i] && src[i + 1]) { c = (c & 15) << 12 | ((unsigned char)src[i] & 63) << 6 | ((unsigned char)src[i + 1] & 63); i += 2; }
        else if (c >= 0xc0 && src[i]) { c = (c & 31) << 6 | ((unsigned char)src[i] & 63); i++; }
        dst[o++] = (unsigned short)c; }
    dst[o] = 0; }
static int command(void) { unsigned seq = ctl->command_seq; if (seq == ctl->done_seq) return 0; ctl->done_seq = seq; return (int)ctl->command; }
static int viewer_gone(void) { unsigned v = ctl->viewer; return !v || (int)(GetTickCount() - v) > 5000; }  /* signed: v may be 1 ms ahead */

/* Play track `cur`; returns the next action: 0 ended normally, else a command. */
static int play_track(void) {
    unsigned short path[360]; unsigned i, n = 0; AVFormatContext *fc = 0; AVIOContext *io = 0; AVCodecContext *cc = 0;
    AVPacket *pkt = av_packet_alloc(); AVFrame *fr = av_frame_alloc(); int stream, r, result = 0, paused = 0; unsigned char *iobuf;
    AVDictionaryEntry *t;
    for (i = 0; dir[i] && n < 258; i++) path[n++] = dir[i]; path[n++] = '\\'; for (i = 0; names[cur][i] && n < 358; i++) path[n++] = names[cur][i]; path[n] = 0;
    ctl->state = GM_MUSIC_LOADING; ctl->error = 0; ctl->position_ms = ctl->duration_ms = 0; ctl->track = cur + 1; ctl->tracks = tracks;
    memcpy(ctl->file, names[cur], sizeof ctl->file); ctl->title[0] = ctl->artist[0] = 0;
    mlog("track %u/%u open", cur + 1, tracks);
    file = CreateFileW(path, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (file == (HANDLE)0xffffffffu) { ctl->state = GM_MUSIC_ERROR; ctl->error = GetLastError(); goto out; }
    iobuf = av_malloc(32768); io = iobuf ? avio_alloc_context(iobuf, 32768, 0, 0, io_read, 0, io_seek) : 0;
    fc = avformat_alloc_context();
    if (!io || !fc) { ctl->state = GM_MUSIC_ERROR; ctl->error = 8; goto out; }
    fc->pb = io; mlog("probing");
    if (avformat_open_input(&fc, 0, 0, 0) < 0) { fc = 0; ctl->state = GM_MUSIC_ERROR; ctl->error = 13; goto out; }
    mlog("opened %s, finding stream info", fc->iformat ? fc->iformat->name : "?");
    if (avformat_find_stream_info(fc, 0) < 0) { ctl->state = GM_MUSIC_ERROR; ctl->error = 13; goto out; }
    mlog("format %s streams %u", fc->iformat ? fc->iformat->name : "?", fc->nb_streams);
    stream = av_find_best_stream(fc, AVMEDIA_TYPE_AUDIO, -1, -1, 0, 0);
    if (stream < 0) { ctl->state = GM_MUSIC_ERROR; ctl->error = 50; goto out; }
    {   const AVCodec *codec = 0;
        /* MP3: prefer FFmpeg's fixed-point decoder; "mp3float" (listed first) is
         * float/NEON-heavy, which costs far more CPU on the head unit. */
        if (fc->streams[stream]->codecpar->codec_id == AV_CODEC_ID_MP3) codec = avcodec_find_decoder_by_name("mp3");
        if (!codec) codec = avcodec_find_decoder(fc->streams[stream]->codecpar->codec_id);
        cc = codec ? avcodec_alloc_context3(codec) : 0;
        if (!cc || avcodec_parameters_to_context(cc, fc->streams[stream]->codecpar) < 0 || avcodec_open2(cc, codec, 0) < 0) { ctl->state = GM_MUSIC_ERROR; ctl->error = 50; goto out; } }
    if ((t = av_dict_get(fc->metadata, "title", 0, 0))) copy_text(ctl->title, t->value);
    if ((t = av_dict_get(fc->metadata, "artist", 0, 0))) copy_text(ctl->artist, t->value);
    if (fc->duration > 0) ctl->duration_ms = (unsigned)(fc->duration / 1000);
    ctl->rate = (unsigned)cc->sample_rate; ctl->channels = (unsigned)cc->ch_layout.nb_channels; mlog("decoder %s %d Hz %d ch fmt %d", cc->codec->name, cc->sample_rate, cc->ch_layout.nb_channels, cc->sample_fmt);
    if (!wave_open((unsigned)cc->sample_rate)) { ctl->state = GM_MUSIC_ERROR; ctl->error = 32; goto out; }
    frames_written = 0; ctl->state = GM_MUSIC_PLAYING;
    for (;;) {
        int c = command();
        if (c == GM_MUSIC_CMD_PAUSE && !paused) { waveOutPause(wave); paused = 1; ctl->state = GM_MUSIC_PAUSED; }
        else if (c == GM_MUSIC_CMD_RESUME && paused) { waveOutRestart(wave); paused = 0; ctl->state = GM_MUSIC_PLAYING; }
        else if (c && c != GM_MUSIC_CMD_PAUSE && c != GM_MUSIC_CMD_RESUME) { result = c; break; }
        if (viewer_gone()) { result = GM_MUSIC_CMD_QUIT; break; }
        ctl->heartbeat = GetTickCount();
        {   /* every 5 s: how fast playback really advances (100 = real time) */
            static DWORD rate_at; static unsigned rate_pos;
            if (!rate_at || ctl->position_ms < rate_pos) { rate_at = ctl->heartbeat; rate_pos = ctl->position_ms; }
            else if (ctl->heartbeat - rate_at >= 5000) {
                mlog("speed %u%% (played %u ms in %u ms), queued %u of %u", (ctl->position_ms - rate_pos) * 100u / (ctl->heartbeat - rate_at),
                     ctl->position_ms - rate_pos, (unsigned)(ctl->heartbeat - rate_at), queued(), NBUF);
                rate_at = ctl->heartbeat; rate_pos = ctl->position_ms; } }
        { uint64_t played = frames_written > (uint64_t)queued() * BFRAMES ? frames_written - (uint64_t)queued() * BFRAMES : 0;
          ctl->position_ms = out_rate ? (unsigned)(played * 1000 / out_rate) : 0; }
        if (paused || queued() >= NBUF - 1) { Sleep(20); continue; }
        r = av_read_frame(fc, pkt);
        if (r < 0) { if (fill_frames) submit(); while (queued() && !command() && !viewer_gone()) Sleep(30); result = 0; break; }
        if (pkt->stream_index != stream) { av_packet_unref(pkt); continue; }
        if (avcodec_send_packet(cc, pkt) < 0) { av_packet_unref(pkt); continue; }
        av_packet_unref(pkt);
        while (avcodec_receive_frame(cc, fr) == 0) {
            int ch = fr->ch_layout.nb_channels, k, s; unsigned f; int planar = av_sample_fmt_is_planar(fr->format), fmtc = av_get_packed_sample_fmt(fr->format);
            unsigned step = out_rate == (unsigned)fr->sample_rate ? 65536u : (unsigned)(((uint64_t)fr->sample_rate << 16) / out_rate), pos = 0;
            while ((f = pos >> 16) < (unsigned)fr->nb_samples) {
                short *o = &pcm[fill_buf][fill_frames * out_ch]; int mix[2];
                for (k = 0; k < 2; k++) { int c2 = k < ch ? k : 0; int v = 0;
                    if (fmtc == AV_SAMPLE_FMT_FLT) { float x = planar ? ((const float *)fr->extended_data[c2])[f] : ((const float *)fr->extended_data[0])[f * ch + c2]; v = (int)(x * 32767.0f); }
                    else if (fmtc == AV_SAMPLE_FMT_S16) v = planar ? ((const int16_t *)fr->extended_data[c2])[f] : ((const int16_t *)fr->extended_data[0])[f * ch + c2];
                    else if (fmtc == AV_SAMPLE_FMT_S32) v = (planar ? ((const int32_t *)fr->extended_data[c2])[f] : ((const int32_t *)fr->extended_data[0])[f * ch + c2]) >> 16;
                    else if (fmtc == AV_SAMPLE_FMT_DBL) v = (int)((planar ? ((const double *)fr->extended_data[c2])[f] : ((const double *)fr->extended_data[0])[f * ch + c2]) * 32767.0);
                    mix[k] = v; }
                if (out_ch == 1) { s = (mix[0] + mix[1]) / 2; o[0] = (short)(s > 32767 ? 32767 : s < -32768 ? -32768 : s); }
                else for (k = 0; k < 2; k++) { s = mix[k] > 32767 ? 32767 : mix[k] < -32768 ? -32768 : mix[k]; o[k] = (short)s; }
                if (++fill_frames == BFRAMES) { while (queued() >= NBUF - 1) Sleep(10); if (!submit()) { ctl->error = 33; } }
                pos += step;
            }
        }
    }
out:
    mlog("track end result %d state %u error %u frames %u", result, ctl->state, ctl->error, (unsigned)frames_written);
    if (result) waveOutReset(wave), (void)0;
    if (cc) avcodec_free_context(&cc);
    if (fc) avformat_close_input(&fc);
    if (io) { av_freep(&io->buffer); avio_context_free(&io); }
    if (file != (HANDLE)0xffffffffu) { CloseHandle(file); file = (HANDLE)0xffffffffu; }
    av_packet_free(&pkt); av_frame_free(&fr);
    if (ctl->state == GM_MUSIC_ERROR && !result) { Sleep(1500); result = GM_MUSIC_CMD_NEXT; }  /* skip unplayable files */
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
    ctl->magic = GM_MUSIC_MAGIC; ctl->size = sizeof *ctl; ctl->state = GM_MUSIC_IDLE; ctl->heartbeat = GetTickCount();
    av_log_set_level(AV_LOG_ERROR); av_log_set_callback(quiet_log); log_open(); mlog("player start");
    { unsigned short p[272]; DWORD n = GetModuleFileNameW(0, p, 240); static const char t[] = "AzeraMusic.device1"; unsigned i; HANDLE f;
      while (n && p[n - 1] != 92) n--; for (i = 0; i < sizeof t; i++) p[n + i] = (unsigned short)t[i];
      f = CreateFileW(p, 0x80000000u, 1, 0, 3, 0x80, 0); if (f != (HANDLE)0xffffffffu) { CloseHandle(f); wave_device = 1; } }
    for (;;) {
        int c = next ? next : command(); next = 0;
        ctl->heartbeat = GetTickCount();
        if (c == GM_MUSIC_CMD_QUIT || viewer_gone()) break;
        if (c == GM_MUSIC_CMD_PLAY) { scan(ctl->path); c = 1; }
        else if (c == GM_MUSIC_CMD_NEXT && tracks) { cur = (cur + 1) % tracks; c = 1; }
        else if (c == GM_MUSIC_CMD_PREV && tracks) { cur = cur ? cur - 1 : tracks - 1; c = 1; }
        else if (c == GM_MUSIC_CMD_STOP) { wave_close(); ctl->state = GM_MUSIC_IDLE; c = 0; }
        else c = 0;
        if (c) {
            int r = play_track();
            if (r == 0) { if (cur + 1 < tracks) { cur++; next = -1; } else { ctl->state = GM_MUSIC_ENDED; wave_close(); } }
            else if (r == GM_MUSIC_CMD_QUIT) break;
            else if (r == GM_MUSIC_CMD_STOP) { wave_close(); ctl->state = GM_MUSIC_IDLE; }
            else next = r;
            if (next == -1) { next = 0; r = play_track(); while (r == 0 && cur + 1 < tracks) { cur++; r = play_track(); }
                if (r == 0) { ctl->state = GM_MUSIC_ENDED; wave_close(); } else if (r == GM_MUSIC_CMD_QUIT) break; else if (r == GM_MUSIC_CMD_STOP) { wave_close(); ctl->state = GM_MUSIC_IDLE; } else next = r; }
            continue;
        }
        Sleep(50);
    }
    wave_close(); ctl->state = GM_MUSIC_IDLE; ctl->heartbeat = GetTickCount();
    ExitThread(0);
    for (;;) {}
}
