/*
 * AzeraBootSplash.exe — Lightweight Real-Time G.Market AI Boot Animation +
 *                       Synced Dreamcast-Inspired Stereo Startup Theme for WinCE 6.0
 *
 * Renders the pure-C 3D halftone heron (ported from gmarketsite heron.ts) +
 * fast pixel-by-pixel fly-in "G.Market AI" into an 800x480 RGB565 DIBSection,
 * synchronized 1:1 with a synthesized 44.1 kHz stereo Dreamcast-style harmonic chime
 * on wave device 0 (clean SAF7730 stereo path, zero startup static).
 *
 * Zero Three.js, zero libc, only verified WinCE 6.0 coredll.dll imports.
 */
#include "../logo/azera_heron_boot.h"
#include "../logo/azera_boot_chime.h"

typedef unsigned char  U8;
typedef unsigned short W;
typedef unsigned int   U32;
typedef int            I32;
typedef void*          H;

#define WS_POPUP       0x80000000u
#define WS_VISIBLE     0x10000000u
#define WS_EX_TOPMOST  0x00000008u
#define WM_DESTROY     0x0002u
#define WM_PAINT       0x000Fu
#define WM_ERASEBKGND  0x0014u
#define WM_TIMER       0x0113u
#define WM_LBUTTONDOWN 0x0201u
#define SRCCOPY        0x00CC0020u
#define MEM_COMMIT_RES 0x00003000u
#define MEM_RELEASE    0x00008000u
#define PAGE_READWRITE 0x00000004u

typedef struct { I32 left, top, right, bottom; } RECT;
typedef struct {
    H hdc; I32 fErase; RECT rcPaint; I32 fRestore; I32 fIncUpdate; U8 rgbReserved[32];
} PAINTSTRUCT;
typedef struct {
    H hwnd; U32 message; U32 wParam; I32 lParam; U32 time; I32 pt_x; I32 pt_y;
} MSG;
typedef I32 (*WNDPROC)(H, U32, U32, I32);
typedef struct {
    U32 style; WNDPROC lpfnWndProc; I32 cbClsExtra; I32 cbWndExtra;
    H hInstance; H hIcon; H hCursor; H hbrBackground;
    const W* lpszMenuName; const W* lpszClassName;
} WNDCLASSW;

/* Top-down 16-bit RGB565 BITMAPINFO with BI_BITFIELDS masks */
typedef struct {
    U32 biSize; I32 biWidth; I32 biHeight; unsigned short biPlanes; unsigned short biBitCount;
    U32 biCompression; U32 biSizeImage; I32 biXPels; I32 biYPels; U32 biClrUsed; U32 biClrImportant;
    U32 masks[3];
} BMI_RGB565;

typedef struct {
    unsigned short wFormatTag;
    unsigned short nChannels;
    U32 nSamplesPerSec;
    U32 nAvgBytesPerSec;
    unsigned short nBlockAlign;
    unsigned short wBitsPerSample;
    unsigned short cbSize;
} WAVEFMT_EX;

typedef struct {
    void* lpData;
    U32 dwBufferLength;
    U32 dwBytesRecorded;
    U32 dwUser;
    volatile U32 dwFlags;
    U32 dwLoops;
    void* lpNext;
    U32 reserved;
} WAVEHDR_CE;

/* Verified WinCE 6.0 coredll.dll imports */
extern H    GetModuleHandleW(const W*);
extern H    FindWindowW(const W*, const W*);
extern U32  RegisterClassW(const WNDCLASSW*);
extern H    CreateWindowExW(U32, const W*, const W*, U32, I32, I32, I32, I32, H, H, H, void*);
extern I32  ShowWindow(H, I32);
extern I32  UpdateWindow(H);
extern I32  GetMessageW(MSG*, H, U32, U32);
extern I32  TranslateMessage(const MSG*);
extern I32  DispatchMessageW(const MSG*);
extern I32  DefWindowProcW(H, U32, U32, I32);
extern void PostQuitMessage(I32);
extern I32  DestroyWindow(H);
extern U32  SetTimer(H, U32, U32, void*);
extern I32  KillTimer(H, U32);
extern H    BeginPaint(H, PAINTSTRUCT*);
extern I32  EndPaint(H, const PAINTSTRUCT*);
extern H    GetDC(H);
extern I32  ReleaseDC(H, H);
extern H    CreateCompatibleDC(H);
extern I32  DeleteDC(H);
extern H    CreateDIBSection(H, const void*, U32, void**, H, U32);
extern H    SelectObject(H, H);
extern I32  DeleteObject(H);
extern I32  BitBlt(H, I32, I32, I32, I32, H, I32, I32, U32);
extern U32  GetTickCount(void);
extern void Sleep(U32);
extern H    CreateThread(void*, U32, U32 (*)(void*), void*, U32, U32*);
extern U32  WaitForSingleObject(H, U32);
extern I32  CloseHandle(H);
extern I32  CeSetThreadPriority(H, I32);
extern void* VirtualAlloc(void*, U32, U32, U32);
extern I32  VirtualFree(void*, U32, U32);
extern U32  waveOutGetNumDevs(void);
extern U32  waveOutOpen(H*, U32, const void*, U32, U32, U32);
extern U32  waveOutPrepareHeader(H, void*, U32);
extern U32  waveOutUnprepareHeader(H, void*, U32);
extern U32  waveOutWrite(H, void*, U32);
extern U32  waveOutReset(H);
extern U32  waveOutClose(H);
extern void ExitThread(U32);

static HB_STATE g_hb;
static H g_mem_dc = (H)0;
static H g_dib = (H)0;
static H g_old_bmp = (H)0;
static unsigned short* g_fb = (unsigned short*)0;
static U32 g_last_tick = 0u;
static U32 g_start_tick = 0u;
static U32 g_gmarket_seen_at = 0u;
static U32 g_fade_start_at = 0u;
static volatile I32 g_audio_abort = 0;
static H g_audio_thread = (H)0;

/* Hold completed Heron + "G.Market AI" 0.5s longer (3250 ms minimum), wait until
 * GMarket + background car services are completely up (max 6500 ms), then slowly
 * fade out over 800 ms directly into the already-painted GMarket home screen! */
#define SPLASH_MIN_HOLD_MS   3250u
#define SPLASH_READY_SETTLE  650u
#define SPLASH_MAX_WAIT_MS   6500u
#define SPLASH_FADE_MS       800u

static void splash_zero(void* p, U32 n) {
    volatile U8* b = (volatile U8*)p;
    while (n--) *b++ = 0;
}

/* Background thread: synthesizes and plays the Dreamcast-inspired stereo chime in sync */
static U32 splash_audio_thread(void* unused) {
    U32 ndevs;
    U32 pcm_bytes = (U32)(BC_FRAMES * 2 * sizeof(short));
    U32 mix_bytes = (U32)(BC_FRAMES * sizeof(int));
    short* pcm;
    int* mix_l;
    int* mix_r;
    WAVEFMT_EX fmt;
    WAVEHDR_CE hdr;
    H hwo = (H)0;
    U32 dev, r, waited;
    (void)unused;

    ndevs = waveOutGetNumDevs();
    if (ndevs == 0u) return 0u;

    pcm   = (short*)VirtualAlloc((void*)0, pcm_bytes, MEM_COMMIT_RES, PAGE_READWRITE);
    mix_l = (int*)VirtualAlloc((void*)0, mix_bytes, MEM_COMMIT_RES, PAGE_READWRITE);
    mix_r = (int*)VirtualAlloc((void*)0, mix_bytes, MEM_COMMIT_RES, PAGE_READWRITE);
    if (!pcm || !mix_l || !mix_r) {
        if (pcm)   VirtualFree(pcm,   0u, MEM_RELEASE);
        if (mix_l) VirtualFree(mix_l, 0u, MEM_RELEASE);
        if (mix_r) VirtualFree(mix_r, 0u, MEM_RELEASE);
        return 0u;
    }

    bc_synthesize_dreamcast_theme(pcm, mix_l, mix_r);
    VirtualFree(mix_l, 0u, MEM_RELEASE);
    VirtualFree(mix_r, 0u, MEM_RELEASE);

    /* Open wave device 0 (clean 44.1 kHz stereo SAF7730 music route); fallback to device 1 */
    splash_zero(&fmt, sizeof(fmt));
    fmt.wFormatTag      = 1u;
    fmt.nChannels       = 2u;
    fmt.nSamplesPerSec  = BC_RATE;
    fmt.wBitsPerSample  = 16u;
    fmt.nBlockAlign     = 4u;
    fmt.nAvgBytesPerSec = BC_RATE * 4u;
    fmt.cbSize          = 0u;

    r = 1u;
    for (dev = 0u; dev < ndevs && dev < 2u; dev++) {
        r = waveOutOpen(&hwo, dev, &fmt, 0u, 0u, 0u);
        if (r == 0u && hwo) break;
        hwo = (H)0;
    }

    if (r == 0u && hwo) {
        splash_zero(&hdr, sizeof(hdr));
        hdr.lpData         = (void*)pcm;
        hdr.dwBufferLength = pcm_bytes;
        if (waveOutPrepareHeader(hwo, &hdr, sizeof(hdr)) == 0u) {
            if (waveOutWrite(hwo, &hdr, sizeof(hdr)) == 0u) {
                for (waited = 0u; waited < BC_DURATION_MS + 250u; waited += 25u) {
                    if (g_audio_abort || (hdr.dwFlags & 1u)) break;
                    Sleep(25u);
                }
            }
            waveOutReset(hwo);
            waveOutUnprepareHeader(hwo, &hdr, sizeof(hdr));
        }
        waveOutClose(hwo);
    }

    VirtualFree(pcm, 0u, MEM_RELEASE);
    return 0u;
}

static void splash_apply_fade(unsigned short* fb, int num, int den) {
    int i;
    if (num >= den) return;
    if (num <= 0) {
        for (i = 0; i < 800 * 480; i++) fb[i] = 0u;
        return;
    }
    for (i = 0; i < 800 * 480; i++) {
        unsigned short px = fb[i];
        if (px) {
            int r = ((px >> 11) & 31) * num / den;
            int g = ((px >> 5) & 63) * num / den;
            int b = (px & 31) * num / den;
            fb[i] = (unsigned short)((r << 11) | (g << 5) | b);
        }
    }
}

static void splash_render_now(U32 now) {
    U32 dt_ms = now - g_last_tick;
    if (!g_fb) return;
    if (dt_ms > 50u) dt_ms = 50u;
    g_last_tick = now;
    hb_step(&g_hb, (float)dt_ms * 0.001f);
    hb_render_frame(&g_hb, g_fb, 800);
    if (g_fade_start_at) {
        U32 fade_el = now - g_fade_start_at;
        int rem = (fade_el >= SPLASH_FADE_MS) ? 0 : (int)(SPLASH_FADE_MS - fade_el);
        /* Smooth ease-out curve for gentle slow fade into GMarket */
        int eased = (rem * rem) / (int)SPLASH_FADE_MS;
        splash_apply_fade(g_fb, eased, (int)SPLASH_FADE_MS);
    }
}

static I32 splash_wnd_proc(H hwnd, U32 msg, U32 wp, I32 lp) {
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        H dc = BeginPaint(hwnd, &ps);
        if (g_mem_dc && g_fb) {
            BitBlt(dc, 0, 0, 800, 480, g_mem_dc, 0, 0, SRCCOPY);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_TIMER) {
        static const W cls_gmarket[] = u"AzeraMenuAppWindow";
        U32 now = GetTickCount();
        U32 elapsed = now - g_start_tick;
        if (!g_gmarket_seen_at && FindWindowW(cls_gmarket, (const W*)0)) {
            g_gmarket_seen_at = now | 1u;
        }
        if (!g_fade_start_at) {
            I32 min_done = (elapsed >= SPLASH_MIN_HOLD_MS);
            I32 services_ready = (g_gmarket_seen_at != 0u) && ((now - g_gmarket_seen_at) >= SPLASH_READY_SETTLE);
            if ((min_done && services_ready) || elapsed >= SPLASH_MAX_WAIT_MS) {
                g_fade_start_at = now | 1u;
            }
        } else if ((now - g_fade_start_at) >= SPLASH_FADE_MS) {
            KillTimer(hwnd, 1u);
            DestroyWindow(hwnd);
            return 0;
        }
        splash_render_now(now);
        {
            H dc = GetDC(hwnd);
            if (dc) {
                if (g_mem_dc && g_fb) BitBlt(dc, 0, 0, 800, 480, g_mem_dc, 0, 0, SRCCOPY);
                ReleaseDC(hwnd, dc);
            }
        }
        return 0;
    }
    if (msg == WM_LBUTTONDOWN) {
        g_audio_abort = 1;
        KillTimer(hwnd, 1u);
        DestroyWindow(hwnd);
        return 0;
    }
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void AzeraBootSplashEntry(void) {
    static const W cls_name[] = u"AzeraBootSplashWnd";
    static const W wnd_title[] = u"G.Market AI";
    WNDCLASSW wc;
    BMI_RGB565 bmi;
    MSG msg;
    H hInst = GetModuleHandleW((const W*)0);
    H hwnd, sdc;

    /* Boost splash UI thread priority well above background daemons (235 vs 251)
     * using WinCE SH_CURTHREAD pseudo-handle (0x41) so animation starts immediately
     * at full frame rate without stalling on audio synthesis or BT init! */
    CeSetThreadPriority((H)0x00000041u, 235);

    splash_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = splash_wnd_proc;
    wc.hInstance = hInst;
    wc.lpszClassName = cls_name;
    RegisterClassW(&wc);

    hwnd = CreateWindowExW(WS_EX_TOPMOST, cls_name, wnd_title, WS_POPUP | WS_VISIBLE,
                           0, 0, 800, 480, (H)0, (H)0, hInst, (void*)0);
    if (!hwnd) { ExitThread(0u); return; }

    splash_zero(&bmi, sizeof(bmi));
    bmi.biSize = 40u;
    bmi.biWidth = 800;
    bmi.biHeight = -480; /* top-down DIB matching framebuffer scanlines */
    bmi.biPlanes = 1;
    bmi.biBitCount = 16;
    bmi.biCompression = 3u; /* BI_BITFIELDS */
    bmi.biSizeImage = 800u * 480u * 2u;
    bmi.masks[0] = 0x0000F800u;
    bmi.masks[1] = 0x000007E0u;
    bmi.masks[2] = 0x0000001Fu;

    sdc = GetDC(hwnd);
    if (sdc) {
        g_mem_dc = CreateCompatibleDC(sdc);
        if (g_mem_dc) {
            void* bits = (void*)0;
            g_dib = CreateDIBSection(g_mem_dc, &bmi, 0u, &bits, (H)0, 0u);
            if (g_dib && bits) {
                g_old_bmp = SelectObject(g_mem_dc, g_dib);
                g_fb = (unsigned short*)bits;
            }
        }
        ReleaseDC(hwnd, sdc);
    }

    hb_init(&g_hb);
    /* Start from perched heron (seamless handoff from static ebootinand LOGO @ 0x300)
     * with wings immediately beginning to lift so there is zero dead pause. */
    g_hb.reveal_x = 0.96f;
    g_hb.elapsed_s = 0.14f;
    g_start_tick = GetTickCount();
    g_last_tick = g_start_tick;
    splash_render_now(g_start_tick);

    /* Launch synced Dreamcast-style stereo startup chime at slightly lower priority
     * than the UI thread so frame 1-5 animation stays silky-smooth. */
    g_audio_thread = CreateThread((void*)0, 0u, splash_audio_thread, (void*)0, 0u, (U32*)0);
    if (g_audio_thread) CeSetThreadPriority(g_audio_thread, 245);

    ShowWindow(hwnd, 5);
    UpdateWindow(hwnd);
    SetTimer(hwnd, 1u, 33u, (void*)0);

    while (GetMessageW(&msg, (H)0, 0u, 0u) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_audio_thread) {
        WaitForSingleObject(g_audio_thread, 400u);
        CloseHandle(g_audio_thread);
        g_audio_thread = (H)0;
    }

    if (g_mem_dc && g_old_bmp) SelectObject(g_mem_dc, g_old_bmp);
    if (g_dib) DeleteObject(g_dib);
    if (g_mem_dc) DeleteDC(g_mem_dc);
    ExitThread(0u);
}
