# Recovered CE ARM thread context ABI

Read-only research for the private SpeechPAK helper worker. No thread was suspended, no registers were written, and CERF was not launched.

## Result from this device's kernel

The recovered `analysis/firmware/os-extracted/fs/Windows/kernel.dll` has preferred image base `0x8401C000`. Its context getter at `0x84020134` accepts the thread pointer in r0 and the context buffer in r1. The function pointer appears at `0x84042358`, index 7 in the 32-bit method table starting `0x8404233C`. This matches recovered `k.coredll.dll` GetThreadContext export ordinal 1148 at `0xC0066938`: its dispatch wrapper selects API set 1, method 7. User `coredll.dll` ordinal 1148 is `0x40028B54` and translates the supplied thread handle before invoking the kernel API.

The getter loads `ContextFlags` from offset zero at `0x8402014C`. `BICS ip,r2,#0x47` at `0x84020150` rejects any bits outside `0x47`; failure returns FALSE and sets last error 87. Therefore modern Windows NT ARM flags such as `0x200001` are invalid for this firmware.

| Field | Byte offset | Original copy evidence |
| --- | --- | --- |
| ContextFlags | 0x00 | load at 0x8402014C |
| R0..R12 | 0x04..0x34 | 0x840201A0..0x84020240 |
| Sp | 0x38 | 0x84020198..0x8402019C |
| Lr | 0x3C | 0x8402018C..0x84020190 |
| Pc | 0x40 | 0x84020180..0x84020184 |
| Psr | 0x44 | 0x84020174..0x84020178 |
| Fpscr | 0x48 | 0x8402026C..0x84020270 |
| FpExc | 0x4C | 0x84020278..0x8402027C |
| 33 floating words | 0x50..0xD3 | size 0x84 at 0x84020268 / 0x84020350 |
| 8 extra control words | 0xD4..0xF3 | offset 0xD4, size 0x20 at 0x8402035C..0x84020368 |

The original getter tests control with `TST flags,#0x41`, integer with `TST flags,#0x42`, and floating with `TST flags,#0x44`. Use `0x41` for the requested control snapshot; `0x43` includes integer request and `0x47` includes floating request. There is a material implementation detail: these TST masks share bit 0x40. A request of 0x41 also satisfies the integer and floating tests. Floating copies additionally depend on the device VFP support flag being one. Accordingly, allocate at least the complete **0xF4-byte buffer**, even for a control request. An oversized zeroed buffer aligned to 16 bytes is suitable; a 0x48-byte control prefix is unsafe.

An equivalent layout is 61 DWORDs: flags, R0..R12, Sp, Lr, Pc, Psr, Fpscr, FpExc, S[33], FpExtra[8]. The firmware itself proves these offsets and full written extent; no SDK layout guess is necessary. Always treat FALSE as no valid snapshot.

## Private worker sampling boundary

Use only the stored handle returned when creating the helper's own worker. Suspend that handle once, check for 0xFFFFFFFF failure, request the context, then resume exactly once if suspension succeeded, including when the context getter fails. Format and write diagnostic logs after resuming. Do not enumerate or suspend OEM threads, change register values, call SetThreadContext, or terminate the worker as part of this snapshot. Log PC/SP/LR/PSR only if GetThreadContext succeeded. Preserve and report resume failure rather than presenting the worker as running.

## Source distinction

Microsoft's [archived CE CONTEXT documentation](https://learn.microsoft.com/en-us/previous-versions/ms938951(v=msdn.10)) says the CE ARM definition is architecture specific and refers to WinNT.h, but does not publish this layout. The [modern Microsoft Arm32 CONTEXT page](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-context-r1) describes NT, including NEON/debug fields, and must not be substituted for the recovered CE structure.

The [Free Pascal WinCE runtime](https://github.com/alrieckert/freepascal/blob/master/rtl/wince/system.pp) independently corroborates the register order and CPU bit 0x40. Its older floating flag definitions differ from the actual recovered kernel, so the kernel evidence above takes precedence.
