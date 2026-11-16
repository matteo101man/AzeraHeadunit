/* CE harness for the mirror-audio path: stands in for the iPhone driver by
 * writing a 48 kHz stereo 440 Hz tone (left) / 660 Hz (right) into the shared
 * AzeraIPhone.Audio.v1 ring in real time, keeps the mirror viewer lease on
 * AzeraIPhone.Frame.v1 fresh, and starts \DiskA3\GMarket\AzeraIPhoneVideo.exe,
 * whose audio thread downmixes/resamples it to wave device 1. Runs 20 s. */
#include <stdint.h>
typedef void *HANDLE;typedef unsigned DWORD;typedef unsigned short WC;
#define W(s) ((const WC *)u##s)
#include "../ce/audio.h"
#include "../ce/frame.h"
extern HANDLE CreateFileMappingW(HANDLE, void *, DWORD, DWORD, DWORD, const WC *);
extern void *MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, DWORD);
extern int CreateProcessW(const WC *, WC *, void *, void *, int, DWORD, void *, const WC *, void *, void *);
extern DWORD GetTickCount(void);
extern void Sleep(DWORD);
extern void ExitThread(DWORD);
extern HANDLE CreateFileW(const WC *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
extern int WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
extern int CloseHandle(HANDLE);
volatile int mirror_audio_test_runs = 1; /* keeps a .data section for ce_build.py */
static int16_t sine(uint32_t phase) {    /* phase: 32-bit turn; parabolic sine approximation */
    int32_t x = (int32_t)(phase >> 16) - 32768;            /* -32768..32767 = -pi..pi */
    int32_t y = (int32_t)(((int64_t)x * (32768 - (x < 0 ? -x : x))) >> 13);
    return (int16_t)(-y / 2);
}
void CollectorEntry(void) {
    HANDLE ma = CreateFileMappingW((HANDLE)0xffffffffu, 0, 4, 0, sizeof(IPAudio), IP_AUDIO_NAME);
    HANDLE mf = CreateFileMappingW((HANDLE)0xffffffffu, 0, 4, 0, sizeof(IPFrame), IP_FRAME_NAME);
    IPAudio *a = ma ? (IPAudio *)MapViewOfFile(ma, 2, 0, 0, sizeof(IPAudio)) : 0;
    IPFrame *f = mf ? (IPFrame *)MapViewOfFile(mf, 2, 0, 0, sizeof(IPFrame)) : 0;
    DWORD pi[4] = {0, 0, 0, 0}, start, written = 0; uint32_t pl = 0, pr = 0;
    const uint32_t dl = (uint32_t)(440ull * 4294967296ull / 48000), dr = (uint32_t)(660ull * 4294967296ull / 48000);
    mirror_audio_test_runs++; if (!a || !f) ExitThread(1);
    a->state = 0; a->magic = IP_AUDIO_MAGIC; a->size = sizeof(IPAudio); a->session++; a->rate = 48000; a->channels = 2; a->bits = 16; a->state = 1;
    f->viewer = GetTickCount() | 1;
    CreateProcessW(W("\\DiskA3\\GMarket\\AzeraIPhoneVideo.exe"), 0, 0, 0, 0, 0, 0, 0, 0, pi);
    start = GetTickCount();
    while (GetTickCount() - start < 20000) {
        DWORD due = (GetTickCount() - start) * 48;       /* frames that should exist by now */
        f->viewer = GetTickCount() | 1;
        while (written < due) {                           /* one 1024-frame packet, like an EAT */
            uint32_t w = a->write, i;
            for (i = 0; i < 1024; i++) {
                uint32_t pos = (w + i * 4) % IP_AUDIO_RING; int16_t l = sine(pl), r = sine(pr); pl += dl; pr += dr;
                a->ring[pos] = (uint8_t)l; a->ring[(pos + 1) % IP_AUDIO_RING] = (uint8_t)(l >> 8);
                a->ring[(pos + 2) % IP_AUDIO_RING] = (uint8_t)r; a->ring[(pos + 3) % IP_AUDIO_RING] = (uint8_t)(r >> 8);
            }
            a->packets++; a->heartbeat = GetTickCount(); a->write = w + 4096; written += 1024;
        }
        Sleep(20);
    }
    a->state = 0; f->viewer = 0;
    { DWORD n = 0; HANDLE h = CreateFileW(W("\\DiskA3\\mirror-audio-test.txt"), 0x40000000u, 0, 0, 2, 0x80, 0);
      if (h != (HANDLE)0xffffffffu) { WriteFile(h, "done", 4, &n, 0); CloseHandle(h); } }
    ExitThread(0);
}
