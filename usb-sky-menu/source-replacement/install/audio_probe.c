/* audio_probe.exe: READ-ONLY check for a hardware path from the car's audio DSP
 * (SAF7730) back to the CPU. Run by Information > Audio path test and once by
 * Setup > Copy logs. The probe itself is audio_probe_core.h.
 *
 * 1. Try the reads from user mode (the original ROM refuses: error 87).
 * 2. Then load AzeraAudioProbe.dll (same folder) as a kernel-mode driver, which
 *    runs the same reads in APB_Init and unloads itself (audio_probe_drv.c).
 *    Not done if the stick holds AZERA-NO-KERNEL-PROBE.txt.
 * (install/README: analysis of saf7730wav.dll says only McBSP1 RX = AK5701 mic is used.) */
#include "audio_probe_core.h"
extern void ExitThread(U32);
extern U32 GetModuleFileNameW(H, W *, U32);
extern U32 GetFileAttributesW(const W *);
extern int RegCreateKeyExW(H, const W *, U32, W *, U32, U32, void *, H *, U32 *);
extern int RegSetValueExW(H, const W *, U32, U32, const void *, U32);
extern int RegCloseKey(H);
extern int RegDeleteKeyW(H, const W *);
extern H ActivateDeviceEx(const W *, const void *, U32, void *);
extern int DeactivateDevice(H);
volatile U32 audio_probe_tag = 0x41505232u;
#define HKLM ((H)0x80000002u)
static U32 wlen(const W *s) { U32 n = 0; while (s[n]) n++; return n; }
static void kernel_probe(void) { W dll[280]; H key = 0, dev; U32 n, disp = 0, zero = 0, idx = 1; char m[120], *o;
    if (GetFileAttributesW(L("\\DiskB\\AZERA-NO-KERNEL-PROBE.txt")) != 0xffffffffu) { out("kernel probe skipped (AZERA-NO-KERNEL-PROBE.txt on the stick)"); return; }
    n = GetModuleFileNameW(0, dll, 260); while (n && dll[n - 1] != '\\') n--;
    if (!n) { out("kernel probe: own folder unknown"); return; }
    { const W *f = L("AzeraAudioProbe.dll"); U32 i; for (i = 0; f[i]; i++) dll[n + i] = f[i]; dll[n + i] = 0; }
    if (GetFileAttributesW(dll) == 0xffffffffu) { out("kernel probe: AzeraAudioProbe.dll missing (run Setup > Repair)"); return; }
    out("kernel probe: registering HKLM\\Drivers\\AzeraAudioProbe (kernel mode)");
    if (RegCreateKeyExW(HKLM, L("Drivers\\AzeraAudioProbe"), 0, 0, 0, 0, 0, &key, &disp)) { out("kernel probe: registry key refused"); return; }
    RegSetValueExW(key, L("Dll"), 0, 1, dll, (wlen(dll) + 1) * 2);
    RegSetValueExW(key, L("Prefix"), 0, 1, L("APB"), 8);
    RegSetValueExW(key, L("Flags"), 0, 4, &zero, 4);
    RegSetValueExW(key, L("Index"), 0, 4, &idx, 4);
    RegCloseKey(key);
    out("kernel probe: ActivateDeviceEx (the driver logs its own lines next)");
    dev = ActivateDeviceEx(L("Drivers\\AzeraAudioProbe"), 0, 0, 0);
    if (dev) { out("kernel probe: driver stayed loaded (unexpected), deactivating"); DeactivateDevice(dev); }
    else { o = cat(m, "kernel probe: ActivateDeviceEx returned, error 0x"); hex(o, GetLastError(), 8); out(m); }
    RegDeleteKeyW(HKLM, L("Drivers\\AzeraAudioProbe")); }
static void probe_main(void) __attribute__((noreturn, used));
__attribute__((naked)) void CollectorEntry(void) { __asm__ volatile("bic sp, sp, #15\n\tb probe_main"); }
static void probe_main(void) {
    audio_probe_tag++;
    out("audio-hw-probe v2: start (read-only)");
    if (!probe_registers("user mode (audio_probe.exe)")) kernel_probe();
    out("audio-hw-probe: done");
    ExitThread(0); for (;;) {} }
