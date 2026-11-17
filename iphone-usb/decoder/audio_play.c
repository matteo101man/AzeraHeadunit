/* iPhone mirror audio player, inside AzeraIPhoneVideo.exe on its own thread
 * (normal priority, so slow video decoding never starves it).
 * Reads the driver's PCM ring (AzeraIPhone.Audio.v1, normally 48 kHz stereo),
 * downmixes and resamples it to the car's prompt-audio format (22000 Hz mono,
 * wave device 1: the factory TTS path, made audible by the route lease G Market
 * holds while the mirror is open) and keeps ~250 ms queued. Runs above normal
 * priority: it needs little CPU, and the video decoder must never starve it. */
#include <stdint.h>
typedef void *HANDLE;typedef unsigned DWORD;
#define W(s) ((const unsigned short *)u##s)
#include "../ce/audio.h"
extern HANDLE CreateFileMappingW(HANDLE, void *, DWORD, DWORD, DWORD, const unsigned short *);
extern void *MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, DWORD);
extern HANDLE CreateThread(void *, DWORD, DWORD (*)(void *), void *, DWORD, DWORD *);
extern DWORD waveOutGetNumDevs(void);
extern DWORD waveOutOpen(HANDLE *, DWORD, const void *, DWORD, DWORD, DWORD);
extern DWORD waveOutPrepareHeader(HANDLE, void *, DWORD);
extern DWORD waveOutUnprepareHeader(HANDLE, void *, DWORD);
extern DWORD waveOutWrite(HANDLE, void *, DWORD);
extern DWORD waveOutReset(HANDLE);
extern DWORD waveOutClose(HANDLE);
extern DWORD GetTickCount(void);
extern void Sleep(DWORD);
extern void ExitThread(DWORD);
extern int SetThreadPriority(HANDLE, int);

#define OUT_RATE 22000
#define BLOCK 1100                    /* 50 ms per buffer */
#define BUFFERS 8
#define QUEUE 5                       /* blocks kept queued: 250 ms */
typedef struct { unsigned short tag, channels; DWORD rate, bytes; unsigned short align, bits, extra; } FMT;
typedef struct { void *data; DWORD length, recorded, user; volatile DWORD flags; DWORD loops; void *next; DWORD reserved; } HDR;
static const FMT fmt = {1, 1, OUT_RATE, OUT_RATE * 2, 2, 16, 0};
static HDR hdr[BUFFERS]; static short pcm[BUFFERS][BLOCK];
static IPAudio *ring; static HANDLE wave; static volatile int quit; static HANDLE thread;
volatile unsigned audio_played_blocks, audio_resyncs, audio_state, audio_underruns;

/* AzeraAudio.Tap.v1: what is being played, for G Market's K.K. visualizer. */
#include "../../usb-sky-menu/source-replacement/runtime/audio-tap.h"
static AZERA_TAP *tap_view(void) { static AZERA_TAP *t; static HANDLE tm;
    if (!t) { if (!tm) tm = CreateFileMappingW((HANDLE)0xffffffffu, 0, 4, 0, sizeof(AZERA_TAP), W("AzeraAudio.Tap.v1")); if (tm) t = (AZERA_TAP *)MapViewOfFile(tm, 2, 0, 0, sizeof(AZERA_TAP)); }
    return t; }
static int16_t sample(uint32_t at, unsigned channels) {           /* mono sample of the frame at byte offset `at` */
    const uint8_t *p = ring->ring + at % IP_AUDIO_RING; int l = (int16_t)(p[0] | p[1] << 8);
    if (channels == 2) { const uint8_t *q = ring->ring + (at + 2) % IP_AUDIO_RING; l = (l + (int16_t)(q[0] | q[1] << 8)) / 2; }
    return (int16_t)l;
}
static void audio_run(void *unused) __attribute__((used, noreturn));
static void audio_run(void *unused) {
    uint32_t pos = 0, session = 0, phase = 0, step; unsigned i, b, queued; (void)unused;
    HANDLE m = CreateFileMappingW((HANDLE)0xffffffffu, 0, 4, 0, sizeof(IPAudio), IP_AUDIO_NAME);
    ring = m ? (IPAudio *)MapViewOfFile(m, 2, 0, 0, sizeof(IPAudio)) : 0;
    if (!ring) { audio_state = 9; ExitThread(1); }
    while (!quit) {
        uint32_t w, frame, have, need;
        if (ring->magic != IP_AUDIO_MAGIC || !ring->rate || !ring->channels) { Sleep(50); continue; }
        if (ring->session != session) { session = ring->session; pos = ring->write; phase = 0; }
        if (!wave) {
            DWORD dev = waveOutGetNumDevs() > 1 ? 1 : 0;
            if (waveOutOpen(&wave, dev, &fmt, 0, 0, 0)) { wave = 0; audio_state = 8; Sleep(500); continue; }
            for (b = 0; b < BUFFERS; b++) { hdr[b].data = pcm[b]; hdr[b].length = BLOCK * 2; hdr[b].flags = 1; }  /* "done" = free */
            audio_state = 1;
        }
        frame = ring->channels * 2u; w = ring->write;
        if (w - pos > (uint32_t)ring->rate * frame / 2) { pos = w - (uint32_t)ring->rate * frame / 10; pos -= pos % frame; audio_resyncs++; } /* >0.5 s behind: jump to 100 ms */
        step = (uint32_t)(((uint64_t)ring->rate << 16) / OUT_RATE);    /* source frames per output sample, 16.16 */
        for (queued = 0, b = 0; b < BUFFERS; b++) if (!(hdr[b].flags & 1)) queued++;
        for (b = 0; b < BUFFERS && queued < QUEUE; b++) {
            if (!(hdr[b].flags & 1)) continue;
            have = (w - pos) / frame; need = (uint32_t)(((uint64_t)BLOCK * step + phase) >> 16) + 1;
            if (have < need) { if (!queued) audio_underruns++; break; }  /* wait for more PCM */
            if (hdr[b].flags & 2) waveOutUnprepareHeader(wave, &hdr[b], sizeof hdr[b]);
            for (i = 0; i < BLOCK; i++) {                               /* linear-interpolated resample */
                uint32_t f = phase >> 16, frac = phase & 0xffff; int a = sample(pos + f * frame, ring->channels), c = sample(pos + (f + 1) * frame, ring->channels);
                pcm[b][i] = (short)(a + (((c - a) * (int)frac) >> 16)); phase += step;
            }
            pos += (phase >> 16) * frame; phase &= 0xffff;
            hdr[b].flags = 0; hdr[b].recorded = hdr[b].user = hdr[b].loops = 0;
            if (waveOutPrepareHeader(wave, &hdr[b], sizeof hdr[b]) || waveOutWrite(wave, &hdr[b], sizeof hdr[b])) { hdr[b].flags = 1; audio_state = 7; break; }
            queued++; audio_played_blocks++;
            azera_tap_write(tap_view(), pcm[b], BLOCK, 1, OUT_RATE, queued * BLOCK, GetTickCount());   /* K.K. visualizer */
        }
        Sleep(15);
    }
    if (wave) { waveOutReset(wave); for (b = 0; b < BUFFERS; b++) if (hdr[b].flags & 2) waveOutUnprepareHeader(wave, &hdr[b], sizeof hdr[b]); waveOutClose(wave); wave = 0; }
    audio_state = 0; ExitThread(0);
}
/* CE starts threads with SP 4-byte aligned; realign before compiled code runs. */
__attribute__((naked)) static DWORD audio_entry(void *p) { __asm__ volatile("bic sp, sp, #15\n\tb audio_run"); }
void audio_start(void) { DWORD id; if (!thread) { quit = 0; thread = CreateThread(0, 0, audio_entry, 0, 0, &id); if (thread) SetThreadPriority(thread, 2); } }
/* Driver-side counters for the decoder log: bytes written so far, packets, rate, channels. */
void audio_stats(unsigned *write, unsigned *packets, unsigned *rate, unsigned *channels) {
    if (!ring || ring->magic != IP_AUDIO_MAGIC) { *write = *packets = *rate = *channels = 0; return; }
    *write = ring->write; *packets = ring->packets; *rate = ring->rate; *channels = ring->channels;
}
void audio_stop(void) { int i; quit = 1; for (i = 0; i < 50 && audio_state; i++) Sleep(20); }
