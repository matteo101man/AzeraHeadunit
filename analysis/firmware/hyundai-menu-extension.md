# Optional Hyundai menu hook: evidence and candidate

Goal: an app accessible on the actual Hyundai menus. The earlier desktop
proof does not satisfy this goal. Current deliverable is a menu plugin
candidate; its physical appearance and touch handling are not yet verified.

## Original OEM evidence

Original HGAMedia.exe, under My Device/DiskA/application/AV, contains:

- 0x119E0: LoadLibraryW on `\DiskA3\Isv\MatMessage.dll`.
- 0x119F0: saves the handle at its application global +0x64.
- 0x11A1C..0x11A24: GetProcAddressW of `MatM_WndProc`.
- 0x11A28..0x11A34: if nonnull, calls that function with one argument,
  a pointer to the pending message on its stack.
- 0x11A38..0x11A40: calls hmiDispatchMessage on that same pointer,
  unconditionally. The extension's return value is not a consume flag.

The hook is present in original supplied OEM bytes, not a patched application.
The supplied DiskA3 backup has no Isv folder or MatMessage.dll. systemCfg.xml
also contains PATH_Isv pointing to MatWindowsCE_ha.exe, but this candidate
does not rely on that separate startup application or change its config.

hmi.dll hmiGetMessage at 0x10002000 forwards to GetMessageW (thunk
0x1000723C). hmiDispatchMessage at 0x1000207C calls TranslateMessage then
DispatchMessageW (thunks 0x1000729C and 0x1000728C). The extension argument
therefore has the standard 28-byte CE MSG layout, not an invented protocol.

osapi.dll exports osGetMainFrameWnd at 0x10001D0C, returning the HWND stored
at 0x10005154. The plugin resolves it from the already loaded osapi module
and requires a live window with at least a 400x240 client area. It registers
its own control classes and adds a native child window to that frame.

Sources: HGAMedia.exe.named.arm.txt, hmi.dll.arm.txt, osapi.dll.arm.txt and
their original PE imports/exports. All addresses are analysis PE virtual
addresses. No device flash addresses or controller protocols are used.

## Implementation

usb-menu-app/source/plugin.c implements a CE DLL exporting MatM_WndProc.
DllEntry does no GUI work during load. On a valid OEM callback, the plugin
adds a 140x44 Homebrew control at client (width-150,height-52). Its custom
WndProc handles touch release, paints its label, and opens a custom app
window. The app has a Return to Hyundai button. Repeated taps reuse the
window; closing it does not quit or destroy the OEM parent.

The callback does not modify the incoming MSG, subclass an OEM control,
consume OEM messages, change display modes, send controller commands,
replace OEM files, write registry settings or access map storage. A native
child button is a menu integration candidate, not a new GCF menu tile or
a claim of appearance on all settings/navigation screens.

AzeraMenuInstall.exe embeds the DLL and uses the earlier tested installer
mechanism to create a fresh DiskA3/Isv directory, CREATE_NEW its sole DLL,
flush and verify every byte. It refuses existing directories. Removal checks
the entire file, including EOF, before deletion and removes only an empty
directory. Foreign files are retained. Loaded-DLL locks may prevent removal;
physical behavior remains to be tested from the existing CE desktop method.

## Verification and outstanding evidence

Plugin tests execute the **original OEM ARM instructions** from 0x119E0 to
0x11A58 together with the candidate DLL, at two relocated addresses. Mocked
LoadLibrary/GetProcAddress return the actual candidate export, and the
original OEM loop calls its machine code and then dispatches the unchanged
MSG. Native control callbacks are executed for paint, tap, open, close and
reopen. Missing modules/exports/parent, small parent, class/window failures,
null input and absence of USB logging are covered. Strict alignment is checked.

Ten plugin scenarios and 23 installer scenarios passed. These are CE API
emulations, not screenshots or physical-device tests. Every imported DLL
API name is checked against the recovered COREDLL export list. Structural
PE import/export/relocation checks pass; the export name is exact.

The owner must install this candidate, restart normally, show the actual
Hyundai radio/media screen, tap Homebrew, close the app, and return runtime
logs and appearance/input observations. If the control is covered by another
OEM window or misses input, its placement/parenting needs revision based on
that evidence. Runtime logs distinguish callback invocation, valid parent,
button creation and app opening. Original source backups remain unchanged.

Goal remains active pending that real menu result. The optional hook is a
verified route in the original OEM code; the requested on-unit end state is
not yet proved.


## V2 parent-window audit

Further tracing finds osSetMainFrameWnd is called by the exported hmiSetMainFrameWnd wrapper (0x100026D0), with no other direct internal call to its import thunk in the linear hmi disassembly. HGAMedia does not import hmiSetMainFrameWnd. Dynamic callers are still possible; this means population of that getter is unproven, not proof it is always zero. V1 sole reliance on it could therefore produce no button.

V2 accepts that getter only for a live, visible, sufficiently large window matching the queued message HWND process. Otherwise it walks up to 16 GetParent links from the queued HWND, selects a visible large window of that same process, and leaves the original MSG unchanged. Thread messages without HWND defer creation. Hidden windows and foreign ancestors are refused. GetWindowThreadProcessId is documented in the primary CE API reference: https://learn.microsoft.com/en-us/previous-versions/windows/embedded/aa453185(v=msdn.10). All actual imported names were checked against the dumped COREDLL; GetCurrentProcessId is not imported (it is not a named export on this unit).

V2 has 17 plugin cases and 23 installer cases passing. Artifact: usb-menu-app/AzeraMenuApp-v2-USB.zip. V1 ZIP preserved to support exact-file uninstall if already installed. The installer still refuses replacing a differing existing DLL or directory. No new device logs/photos were present when audited; physical appearance/touch behavior remain missing evidence. Goal remains active.
