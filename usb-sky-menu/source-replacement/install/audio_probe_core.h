/* Shared READ-ONLY register probe for audio_probe.exe (user mode) and
 * AzeraAudioProbe.dll (kernel-mode driver, audio_probe_drv.c).
 * Writes \DiskB\GMarketLogs\audio-hw-probe.txt (USB only) and OutputDebugString,
 * each step logged before it is tried.
 *
 * Reads only (no writes anywhere; data registers DRR/DXR are never touched,
 * reading DRR would pop a sample from the live factory driver):
 *  - OMAP3 CONTROL_PADCONF 0x48002100..0x480021BF (pin mux of the McBSP pins:
 *    mode bits [2:0], INPUTENABLE bit 8) and DEVCONF0 0x48002274;
 *  - the clock gates of the three ports (CM_ICLKEN1_CORE/CM_IDLEST1_CORE bit 9
 *    for McBSP1, CM_ICLKEN_PER/CM_IDLEST_PER bits 0/1 for McBSP2/3);
 *  - McBSP1/2/3 control registers, ONLY when that port's interface clock is on
 *    and the module reports accessible. Reading a clock-gated OMAP3 module is a
 *    bus error, which in kernel mode would restart the head unit.
 * Question it answers: is McBSP2's data-in pin (mcbsp2_dr) or a McBSP3 pin muxed
 * as an audio input, i.e. could the SAF7730 mix reach a CPU-readable port. */
typedef void *H; typedef unsigned U32; typedef unsigned short W;
#define L(s) ((const W *)u##s)
extern void *VirtualAlloc(void *, U32, U32, U32);
extern int VirtualCopy(void *, void *, U32, U32);
extern int VirtualFree(void *, U32, U32);
extern U32 GetLastError(void);
extern H CreateFileW(const W *, U32, U32, void *, U32, U32, H);
extern int WriteFile(H, const void *, U32, U32 *, void *);
extern U32 SetFilePointer(H, int, int *, U32);
extern int CloseHandle(H);
extern int CreateDirectoryW(const W *, void *);
extern void OutputDebugStringW(const W *);
static void out(const char *s) { H f; U32 n = 0, k = 0; while (s[k]) k++;
    { W w[160]; U32 i; const char *pre = "APROBE: "; for (i = 0; pre[i]; i++) w[i] = (W)pre[i]; for (n = 0; n < k && i < 156; n++) w[i++] = (W)(unsigned char)s[n]; w[i++] = 13; w[i++] = 10; w[i] = 0; OutputDebugStringW(w); n = 0; }
    CreateDirectoryW(L("\\DiskB\\GMarketLogs"), 0);
    f = CreateFileW(L("\\DiskB\\GMarketLogs\\audio-hw-probe.txt"), 0x40000000u, 1, 0, 4, 0x80, 0); if (f == (H)0xffffffffu) return;
    SetFilePointer(f, 0, 0, 2); WriteFile(f, s, k, &n, 0); WriteFile(f, "\r\n", 2, &n, 0); CloseHandle(f); }
static char *hex(char *o, U32 v, int digits) { static const char h[] = "0123456789abcdef"; int k; for (k = digits - 1; k >= 0; k--) *o++ = h[(v >> (k * 4)) & 15]; *o = 0; return o; }
static char *cat(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }
/* one physical page, uncached; 0 if CE refuses (logged). Only ever read. */
static volatile U32 *map(U32 phys) { void *v = VirtualAlloc(0, 4096, 0x2000, 1); char m[80], *o;   /* MEM_RESERVE, PAGE_NOACCESS */
    if (!v) { out("map: VirtualAlloc failed"); return 0; }
    /* read-only first; some CE builds only take PAGE_READWRITE for physical pages */
    if (!VirtualCopy(v, (void *)(phys >> 8), 4096, 0x02 | 0x200 | 0x400) && !VirtualCopy(v, (void *)(phys >> 8), 4096, 0x04 | 0x200 | 0x400)) {   /* PAGE_READONLY/PAGE_READWRITE | PAGE_NOCACHE | PAGE_PHYSICAL */
        o = cat(m, "map 0x"); o = hex(o, phys, 8); o = cat(o, ": VirtualCopy refused, error "); hex(o, GetLastError(), 8); out(m); VirtualFree(v, 0, 0x8000); return 0; }
    return (volatile U32 *)v; }
static void unmap(volatile U32 *p) { if (p) VirtualFree((void *)p, 0, 0x8000); }
static void reg_line(const char *what, U32 v) { char m[100], *o = cat(m, "  "); o = cat(o, what); o = cat(o, " = 0x"); hex(o, v, 8); out(m); }
static void port(const char *name, U32 phys) { static const U32 regs[] = { 0x10, 0x14, 0x18, 0x1C, 0x20, 0x24, 0x28, 0x2C, 0x48, 0x8C, 0x90, 0xB8 };
    static const char *names[] = { "SPCR2", "SPCR1", "RCR2", "RCR1", "XCR2", "XCR1", "SRGR2", "SRGR1", "PCR", "SYSCONFIG", "THRSH2", "RBUFFSTAT" };
    char m[120], *o; volatile U32 *p; U32 i;
    o = cat(m, "reading "); o = cat(o, name); o = cat(o, " control registers"); out(m);
    if (!(p = map(phys))) return;
    for (i = 0; i < sizeof regs / 4; i++) { o = cat(m, name); o = cat(o, " "); cat(o, names[i]); reg_line(m, p[regs[i] / 4]); }
    unmap(p); }
/* Returns 1 when the pin mux could be read (CE let this mode map physical pages). */
static int probe_registers(const char *mode) { volatile U32 *c, *cm; char m[120], *o; U32 a, ick1, idl1, fck1, ickp, idlp, fckp;
    o = cat(m, "probing from "); cat(o, mode); out(m);
    out("reading CONTROL_PADCONF 0x48002100-0x480021BF and DEVCONF0");
    if (!(c = map(0x48002000u))) return 0;
    for (a = 0x100; a < 0x1C0; a += 4) { U32 v = c[a / 4]; o = cat(m, "  pad 0x"); o = hex(o, 0x48002000u + a, 8); o = cat(o, " lo 0x"); o = hex(o, v & 0xffff, 4);
        o = cat(o, " (mode "); o = hex(o, v & 7, 1); o = cat(o, v & 0x100 ? ", in" : ", out"); o = cat(o, ")  hi 0x"); o = hex(o, v >> 16, 4);
        o = cat(o, " (mode "); o = hex(o, (v >> 16) & 7, 1); cat(o, (v >> 16) & 0x100 ? ", in)" : ", out)"); out(m); }
    reg_line("DEVCONF0", c[0x274 / 4]); unmap(c);
    out("reading clock gates (CM_*_CORE, CM_*_PER)");
    if (!(cm = map(0x48004000u))) { out("clock gates unreadable: McBSP registers skipped (safe)"); return 1; }
    fck1 = cm[0xA00 / 4]; ick1 = cm[0xA10 / 4]; idl1 = cm[0xA20 / 4];
    reg_line("CM_FCLKEN1_CORE", fck1); reg_line("CM_ICLKEN1_CORE", ick1); reg_line("CM_IDLEST1_CORE", idl1); unmap(cm);
    if (!(cm = map(0x48005000u))) { out("PER clock gates unreadable: McBSP registers skipped (safe)"); return 1; }
    fckp = cm[0x000 / 4]; ickp = cm[0x010 / 4]; idlp = cm[0x020 / 4];
    reg_line("CM_FCLKEN_PER", fckp); reg_line("CM_ICLKEN_PER", ickp); reg_line("CM_IDLEST_PER", idlp); unmap(cm);
    if ((ick1 & 0x200) && !(idl1 & 0x200)) port("McBSP1", 0x48074000u); else out("McBSP1: clock off, not read");
    if ((ickp & 1) && !(idlp & 1)) port("McBSP2", 0x49022000u); else out("McBSP2: clock off, not read");
    if ((ickp & 2) && !(idlp & 2)) port("McBSP3", 0x49024000u); else out("McBSP3: clock off, not read");
    return 1; }
