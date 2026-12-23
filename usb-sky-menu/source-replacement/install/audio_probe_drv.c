/* AzeraAudioProbe.dll: kernel-mode stream driver that runs the READ-ONLY audio
 * register probe (audio_probe_core.h) once, inside APB_Init, and then refuses
 * to start (returns 0), so device manager unloads it straight away and nothing
 * stays loaded. audio_probe.exe registers HKLM\Drivers\AzeraAudioProbe (Flags 0
 * = kernel mode) and calls ActivateDeviceEx only after CE refused the same
 * reads from user mode. The registry key is removed again afterwards (and the
 * car's registry reverts at restart anyway). */
#include "audio_probe_core.h"
volatile U32 audio_probe_drv_tag = 0x41504b31u;
__attribute__((used)) U32 DllEntry(H h, U32 reason, void *unused) { (void)h; (void)unused;
    if (reason == 1) OutputDebugStringW(L("APROBE: kernel driver: DLL attached\r\n")); return 1; }
__attribute__((used)) U32 APB_Init(const W *context, const void *bus) { (void)context; (void)bus;
    audio_probe_drv_tag++;
    out("kernel driver: loaded, APB_Init running");
    if (!probe_registers("kernel mode (AzeraAudioProbe.dll)")) out("kernel driver: CE refused the reads in kernel mode too");
    out("kernel driver: done, refusing to start so it unloads");
    return 0; }
__attribute__((used)) int APB_Deinit(U32 context) { (void)context; return 1; }
/* never reached (APB_Init refuses to start); device manager only checks they exist */
__attribute__((used)) U32 APB_Open(U32 context, U32 access, U32 share) { (void)context; (void)access; (void)share; return 0; }
__attribute__((used)) int APB_Close(U32 open) { (void)open; return 1; }
__attribute__((used)) int APB_IOControl(U32 open, U32 code, void *in, U32 nin, void *outp, U32 nout, U32 *got) { (void)open; (void)code; (void)in; (void)nin; (void)outp; (void)nout; (void)got; return 0; }
