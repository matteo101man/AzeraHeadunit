# Azera native firmware screens — handoff

Updated: 2026-10-06. Project: `C:\Users\Matteo\Desktop\AzeraHeadunit`.

## Where we stopped

The latest completed portion is opening and interacting with Hyundai's original
**Clock Setting** screen in the native firmware emulator. The browser preview now
has a **Clock** button, and that button was tested through the full input path.
Radio, Sound, Clock Setting and Caution / Agree have visibly rendered. The broader
goal of navigating all firmware menus remains incomplete.

This is the owner's original ARM Windows CE firmware running under CERF. The
browser displays its 800 × 480 framebuffer and forwards input. It does not
recreate the Hyundai screens in HTML. The animated Homebrew application is also
native ARM code; its browser preview uses the same compiled application.

## How we reached Clock Setting

1. We first tapped the displayed time on Radio at approximately `(390,35)`.
   The emulator delivered real pen-down/up events, but no new menu opened.
2. We traced the original AV binaries instead of assuming the clock display was
   a button. `LibSystem.dll` handles MCU opcode `0x75` at original address
   `0x103460`, calling the parser at `0x10297C`.
3. Payload byte `0x02` produces event `0x7D`, subject to the original power-state
   checks. The original `HGAMedia.exe` event handler at `0x2A4C4` handles that
   event and reaches `ShowClockSetup` at `0x25E50` in the tested state.
4. We added a `CLOCK` action to the emulator's explicitly enabled MCU preview.
   It sends **E0:75:02** through the virtual UART, allowing the original controller
   and media applications to process the event normally. No original firmware
   instructions were patched, and no OEM window was forcibly shown.
5. The actual boot log records input sequence 2 at about 76.53 seconds followed
   by `ShowClockSetup ... option 1`. The framebuffer shows Clock Setting.
6. We added Clock to the browser toolbar. Browser Radio and Clock clicks produced
   native sequences 14 and 15, and the original Clock Setting screen appeared
   with the Homebrew header entry.

Static analysis files: `analysis/LibSystem.dll.arm.txt`,
`analysis/HGAMedia.exe.named.arm.txt`, and `analysis/UComH_New.exe.named.arm.txt`.
Addresses above refer to the original binaries, not relocated runtime addresses.

## What we actually verified

| Action | Observation |
| --- | --- |
| CLOCK input | Original Clock Setting opens |
| GPS Time at `(629,344)` | GPS Time switches off; manual controls become enabled |
| Hour up at `(622,129)` | Displayed hour changes from 12 to 1 |
| 24h at `(393,200)` | 24h becomes selected |
| Done at `(630,435)` | Original Radio returns |
| Reopen Clock | 24h selection remains visible |
| Browser toolbar Radio → Clock | Native Clock Setting opens through the browser input route |

The emulated RTC does **not** retain the edited hour after reopening; the clock
returns to zero. These experiments changed emulator state, not the car's clock.
Other clock controls, time-zone screens, power-off clock display, all remaining
firmware menus and physical clock behavior have not been verified.

Evidence:

- `desktop-emulator/original-clock-validation.json` — screenshot hashes, input
  sequences, observations and limitations.
- `desktop-emulator/azera-original-clock-setting-screen.png` — initial screen.
- `desktop-emulator/azera-original-clock-manual-screen.png` — manual time enabled.
- `desktop-emulator/azera-original-clock-24h-screen.png` — reopened 24h screen.
- `desktop-emulator/azera-original-clock-toolbar-screen.png` — final toolbar test.
- `analysis/emulator-tools/azera-original-clock-live-boot.log` — preserved native
  input and OEM log evidence.
- Earlier screens: `desktop-emulator/original-radio-validation.json`,
  `original-sound-validation.json`, and `original-caution-validation.json`.

## Files changed for this portion

- `analysis/emulator-tools/cerf-source/cerf/socs/omap3530/omap3530_uart.cpp`:
  `CLOCK` maps to the virtual MCU packet E0:75:02.
- `analysis/emulator-tools/test_azera_boot.py`: scheduled input accepts CLOCK;
  controller input still requires explicit MCU-preview mode.
- `desktop-emulator/source/native_preview.py`: accepts CLOCK in firmware mode,
  rejects controller actions in standalone Homebrew mode, and adds Clock Setting
  to the verified-screen metadata.
- `desktop-emulator/web/firmware.html`: Clock toolbar button and updated screen
  status text. This page remains a framebuffer viewer.
- Evidence and context notes listed above.

The CERF incremental build passed. Browser reload and real toolbar clicks passed.
The live server still has its previous verified-screen metadata in memory; the
updated metadata will load on the next server restart. The Clock command itself
already works in the current server. We left the live preview intact rather than
interrupting it solely for a metadata reload.

## Resume the preview

1. Run `desktop-emulator/Start-Azera-Workbench.bat` if the local server is stopped.
2. Open `http://127.0.0.1:8765/firmware.html` for the original Hyundai interface.
3. Start preview. Allow roughly 65 seconds for controller/media startup and the
   automatic Radio input, then select Clock.
4. Click the native screen to send pen-down/up at the corresponding coordinates.
   Input acknowledgement proves peripheral delivery; wait for the displayed
   screen and OEM logs to verify the application's response.

Runs are bounded to 600 seconds. A deadline exit is not automatically a firmware
crash. Check `/api/firmware/status` and the exact live CERF process before deciding
whether a run has stopped. Do not start overlapping runs sharing this device
checkout, and do not restart solely because an observation timed out.

Useful local API endpoints:

```text
GET  /api/firmware/status
GET  /api/firmware/screen.png
POST /api/firmware/start  {"mode":"firmware"}
POST /api/firmware/input  {"action":"CLOCK"}
POST /api/firmware/input  {"action":"TAP","x":629,"y":344}
POST /api/firmware/stop   {}
```

The current framebuffer and live log are under
`analysis/emulator-tools/cerf-source/build/Release/Win32/`:
`devices/azera-test/live_state.png` and `azera-boot.log`. They are overwritten by
later runs, so preserve evidence before starting another test.

If changing CERF, stop the preview and run:

```powershell
& .\analysis\emulator-tools\build_azera_preview.ps1
```

The build helper selects Release/Win32, disables the vcpkg manifest, enables
`CerfOffline=true`, and includes `CERF_AZERA_OAT`. These settings are required for
the existing local Azera port. Do not use the default manifest build: it triggered
unnecessary dependency downloads. The Python runtime already used by this project
is `C:\Users\Matteo\AppData\Local\Programs\Python\Python310\Scripts\python.exe`.

## Remaining navigation work

The returned `Azera-map-backup/Run00000001/NA_LE.hafp` is accepted by original
navigation code. It is 806,759,196 bytes, with CRC32 `4B541A58`. DiskA2 and the
primary map override are exposed read-only; bulky maps are not copied into the
Homebrew installer.

The next missing file is **`/DiskA2/MAP/MAPDATA/NA_LE.haftlt`**. It is absent from
the backups currently available. `Azera-navigation-map-backup` was not present
when this note was written. The targeted collector is ready at
`usb-navigation-map-collector/AzeraNavMapGrab-USB.zip`.

The definitive navigation-controller-agree trace returns `FFFFFC09` (-1015) at
original address `0x12648` after InitNavi_Step1, then exits that initialization
path before InitMapStep2/Step3. The navigation process still enters its message
loop and can show Caution / Agree. That does not establish successful map startup.
Earlier notes suggesting the missing lookup did not block initialization are
superseded by this later trace. Evidence is in
`analysis/emulator-tools/azera-navigation-controller-agree-boot.log`.

Next useful steps are to validate the returned lookup file if it arrives, expose
it through the existing read-only map mechanism, and rerun original navigation
startup. Separately, trace the genuine hardware Setup route to determine whether
any NAV settings can open despite incomplete map initialization. Main navigation
Setup is a separate process from the media app; the current Homebrew hook does
not integrate that menu. Do not mistake internal application acknowledgements
for MCU key inputs, inject fabricated HMI messages, or count resource previews
as proof that the original runtime screen works.

## Preserve the installable Homebrew package

The user may be installing the current package. This clock investigation did not
change its binaries or ZIP. Keep it unchanged unless a new revision is requested:

`usb-sky-menu/AzeraSkyMenu-USB.zip`

SHA256: `57a7a9cb45a3e5150b5d8b66b52782d16d9f18045704099e8fdd31feabff67bd`.

The three superseded Homebrew ZIPs were deleted after preserving exact old removal
tools in the new ZIP's `PreviousVersionRemoval` folder. On the CE desktop, the
matching old tool removes the old plugin with NO, then YES confirmation. The
current `AzeraSkyMenu/AzeraMenuInstall.exe` installs with YES and later uninstalls
the current matching plugin with NO, then YES confirmation. Keep the package for
removal. Exact-byte checks refuse foreign or altered plugins; a loaded DLL may
require the established CE-desktop startup method before removal. No map edits or
OS flashing are involved.

Original ROM SHA256 remains
`3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c`.
Physical playback of the new chiptunes and the new launcher still need car testing.
