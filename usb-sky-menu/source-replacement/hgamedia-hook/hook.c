/* \DiskA3\Isv\MatMessage.dll: two buttons inside the factory HGaMedia, for the
 * times HGaMedia runs instead of G Market (it won the start-up race, the
 * launcher fell back to it, or Information > Open HGaMedia).
 *
 * HGAMedia.exe WinMain loads \DiskA3\Isv\MatMessage.dll once (0x119E0) and
 * calls its MatM_WndProc(MSG*) before dispatching every message of its GUI
 * thread; the return value is ignored (analysis/HGAMedia.exe.named.arm.txt ~600).
 * On the Sound screen (shot window "IDC_SHOT_HMISOUND") this DLL puts:
 *  - "Open G Market" over the Variable EQ / Surround button (item 0x10/3 at
 *    469,5; HGAMedia 0x64A34): starts the G Market launcher
 *    (\DiskA3\Isv\MatWindowsCE_ha.exe), which closes HGaMedia and starts G Market;
 *  - "Copy logs to USB" at the bottom left: GMarketSetup.exe /collect-logs.
 * It also stops HGaMedia resuming USB music by itself at start-up: during the
 * first 45 s, if LibUSB reports playing (lUSBmmGetPlayStatus() == 2) before the
 * screen was touched, it calls lUSBmmPause() once (LibUSB 0x10DEC4; 3 = paused).
 * \DiskA3\GMarket\usb-autoplay.txt switches this off.
 * Rules (it runs on HGaMedia's only GUI thread, before every message): nothing
 * slow or blocking here, same-process windows only, DllEntry does nothing. */
typedef unsigned int U32; typedef unsigned short W; typedef void *H;
void __aeabi_memclr4(void *p, U32 n) { volatile unsigned char *s = p; while (n--) *s++ = 0; }
#define L(s) ((const W *)L##s)
extern U32 RegisterClassW(const void *);
extern H CreateWindowExW(U32, const W *, const W *, U32, int, int, int, int, H, H, H, void *);
extern int DefWindowProcW(H, U32, U32, U32);
extern int IsWindow(H);
extern int IsWindowVisible(H);
extern H GetParent(H);
extern U32 GetWindowThreadProcessId(H, U32 *);
extern int GetWindowTextW(H, W *, int);
extern H BeginPaint(H, void *);
extern int EndPaint(H, const void *);
extern int DrawTextW(H, const W *, int, void *, U32);
extern int SetBkMode(H, int);
extern int SetTextColor(H, U32);
extern int GetClientRect(H, void *);
extern int FillRect(H, const void *, H);
extern H CreateSolidBrush(U32);
extern int InvalidateRect(H, const void *, int);
extern int CreateProcessW(const W *, W *, void *, void *, int, U32, void *, const W *, void *, void *);
extern int CloseHandle(H);
extern int DeleteFileW(const W *);
extern U32 GetTickCount(void);
extern H GetModuleHandleW(const W *);
extern void *GetProcAddressW(H, const W *);
extern U32 GetFileAttributesW(const W *);
typedef struct { U32 style; void *proc; int cls, win; H instance, icon, cursor, brush; const W *menu, *name; } WC;
typedef struct { int left, top, right, bottom; } RECT;
typedef struct { H hwnd; U32 msg, wp, lp, time; int x, y; } MSG;
static H instance, shot, open_button, logs_button, fill; static U32 registered, failed, busy_until;
__attribute__((used)) volatile U32 gm_hook_version = 2;
static int same(const W *a, const W *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int start(const W *exe, W *args) { U32 pi[4] = { 0, 0, 0, 0 }; if (!CreateProcessW(exe, args, 0, 0, 0, 0, 0, 0, 0, pi)) return 0; CloseHandle((H)pi[0]); CloseHandle((H)pi[1]); return 1; }
static int buttonproc(H h, U32 m, U32 w, U32 l) {
    if (m == 0x202) {                                   /* tap */
        if ((int)(busy_until - GetTickCount()) > 0) return 0;
        busy_until = GetTickCount() + 3000; InvalidateRect(h, 0, 0);
        if (h == open_button) {
            DeleteFileW(L("\\DiskA3\\GMarket\\boot.pending"));   /* the user asked: give G Market a fresh start */
            DeleteFileW(L("\\DiskA3\\GMarket\\factory-mode.txt"));
            start(L("\\DiskA3\\Isv\\MatWindowsCE_ha.exe"), 0);      /* closes HGaMedia (and this DLL) and starts G Market */
        } else {
            static W args[] = { '/', 'c', 'o', 'l', 'l', 'e', 'c', 't', '-', 'l', 'o', 'g', 's', 0 };
            start(L("\\DiskA3\\GMarket\\GMarketSetup.exe"), args);
        }
        return 0;
    }
    if (m == 0xf) { unsigned char ps[64] __attribute__((aligned(8))); RECT r; H dc = BeginPaint(h, ps); int busy = (int)(busy_until - GetTickCount()) > 0;
        GetClientRect(h, &r); if (!fill) fill = CreateSolidBrush(0x00f0e6d2u); if (fill) FillRect(dc, &r, fill);
        SetBkMode(dc, 1); SetTextColor(dc, 0x00633d1du);
        DrawTextW(dc, h == open_button ? (busy ? L("Starting G Market...") : L("Open G Market")) : (busy ? L("Copying logs...") : L("Copy logs to USB")), -1, &r, 0x25);
        EndPaint(h, ps); return 0; }
    if (m == 2) { if (h == open_button) open_button = 0; if (h == logs_button) logs_button = 0; return 0; }
    return DefWindowProcW(h, m, w, l);
}
/* The Sound shot this message belongs to (parent chain, same process), or 0. */
static H sound_shot(const MSG *m) { H h = m->hwnd; U32 n, pid = 0, me = 0; W title[40];
    /* GetMessage only returns this (HGaMedia) thread's messages, so m->hwnd is HGaMedia's (CE has no GetCurrentProcessId export) */
    if (!GetWindowThreadProcessId(h, &me) || !me) return 0;
    for (n = 0; h && n < 16; n++, h = GetParent(h)) {
        if (!IsWindow(h) || !GetWindowThreadProcessId(h, &pid) || pid != me) return 0;
        title[0] = 0; GetWindowTextW(h, title, 40); if (same(title, L("IDC_SHOT_HMISOUND"))) return IsWindowVisible(h) ? h : 0;
    }
    return 0; }
__attribute__((used)) U32 DllEntry(H h, U32 reason, void *unused) { (void)unused; if (reason == 1) instance = h; return 1; }
static U32 guard_start, guard_done, guard_polled;
static void autoplay_guard(const MSG *m) { U32 now = GetTickCount(); H usb; U32 (*status)(void); U32 (*pause)(void);
    if (guard_done) return;
    if (!guard_start) { guard_start = now | 1; if (GetFileAttributesW(L("\\DiskA3\\GMarket\\usb-autoplay.txt")) != 0xffffffffu) { guard_done = 1; return; } }
    if (m && (m->msg == 0x201 || m->msg == 0x100)) { guard_done = 1; return; }   /* the user touched the screen or a key: their choice from now on */
    if (now - guard_start > 45000u) { guard_done = 1; return; }
    if (now - guard_polled < 250u) return; guard_polled = now;
    usb = GetModuleHandleW(L("LibUSB.dll")); if (!usb) return;
    status = (U32 (*)(void))GetProcAddressW(usb, L("lUSBmmGetPlayStatus")); pause = (U32 (*)(void))GetProcAddressW(usb, L("lUSBmmPause"));
    if (!status || !pause) { guard_done = 1; return; }
    if (status() == 2) { pause(); guard_done = 1; } }
__attribute__((used)) int MatM_WndProc(const MSG *m) { H s; WC c = { 0 };
    autoplay_guard(m);
    if (!m || !m->hwnd || failed) return 0;
    if (m->hwnd == open_button || m->hwnd == logs_button) return 0;
    s = sound_shot(m); if (!s) return 0;
    if (s == shot && open_button && IsWindow(open_button)) return 0;
    if (!registered) { c.instance = instance; c.name = L("GMarketHgaButton"); c.proc = (void *)buttonproc;
        if (!RegisterClassW(&c)) { failed = 1; return 0; } registered = 1; }
    shot = s;
    open_button = CreateWindowExW(0, L("GMarketHgaButton"), L("Open G Market"), 0x50800000, 469, 5, 239, 50, s, 0, instance, 0);   /* WS_CHILD|WS_VISIBLE|WS_BORDER */
    logs_button = CreateWindowExW(0, L("GMarketHgaButton"), L("Copy logs to USB"), 0x50800000, 16, 418, 220, 50, s, 0, instance, 0);
    if (!open_button) failed = 1;
    return 0; }
