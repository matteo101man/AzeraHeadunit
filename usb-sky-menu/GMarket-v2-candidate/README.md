# G Market internal-install candidate

This is the current G Market v2 installation candidate. The older AzeraSafeMenu-v1 package is preserved separately. USB staging and physical-headunit validation are recorded independently.

October 13 update: [CAPTURE-UPDATE.md](CAPTURE-UPDATE.md) describes recent-call lists, camera/call foreground priority and the exact installed-hook upgrade. Radio presets and Bluetooth song metadata are out of scope. Use the separate AzeraCarCapture **InternalRecorder** with USB removed for Bluetooth speaker checks; future recording has nine focused steps and opaque `.azcap` snapshot files. Existing capture evidence is retained.

## Use this candidate

Native CE installation, internal scene loading, and reopening the recovery manager from internal storage passed. Physical-car validation is still pending.

1. Extract `GMarket-v2-candidate.zip` onto USB, preserving its folder name.
2. Enter the special CE recovery desktop. Run `\DiskB\GMarket-v2-candidate\GMarketManage.exe`.
3. Select **Install / Repair** and confirm. Wait for **Installed and verified internally**. On any failure, stay in CE and preserve the displayed message and files.
4. Close the manager and restart normally. Check Hyundai display/camera while parked, then open Homebrew and check the shifted touch layout.
5. Close Homebrew and stop the unit before unplugging USB. On subsequent starts, Homebrew and its helpers use internal storage.

For later maintenance, use the same special CE desktop and run `\DiskA3\GMarketRecovery\GMarketManage.exe`. No USB is needed for ordinary repair/quarantine/uninstall. The installer does not add a new way to bypass normal startup into CE.

## Copy-and-paste fallback

`ManualCopy/README.txt` gives exact source/destination paths for an Explorer installation without Install / Repair. The folder includes every app payload, both Bluetooth files, the original factory recovery copy and the manager. Keep the supplied `GMarketCopyCheck.exe` on USB and run **Check copied files** before enabling the startup hook. Copy `ManualCopy/LAST-STEP/DiskA3/Isv/MatMessage.dll` last, then check again and require **Manual installation verified** before restarting. The checker compares all installed bytes and saves diagnostics on USB; it cannot install, quarantine, uninstall or change logging. Read the complete fallback instructions before copying.

## Changes

- **CE Desktop button is now part of Install / Repair (helper v2).** In normal driving mode the car never starts the CE shell (HKLM Init Launch50 is empty), which is why helper v1 only flashed a message behind the Hyundai screen on 2026-10-12. Helper v2 (`AzeraDesktop.exe`, SHA256 758ab7df...) starts `explorer.exe` itself, hides the Hyundai window, and shows a large **Return to Hyundai** button; Return restores the same Hyundai screen and closes the shell it started, so no taskbar is left over Hyundai. Verified in the original-ROM emulator with the shell removed first (car-like). Messages are now large topmost panels instead of Windows boxes. Physical-car switching still needs your test.
- **No loose pictures or sounds on the USB.** The car's USB media scan treated the splash .bmp as a USB image and got stuck. The package no longer contains .bmp/.wav files; the ManualCopy splash is `HeronSplash.bmp.manualcopy` (rename after copying). The old `AzeraSafeMenu-v1` USB folder is not used by G Market v2.
- **Large touch dialogs.** Every manager question and notice uses a custom dark G Market panel with 248 x 90 Yes/No (or OK) buttons, placed at the left (x 24-584) so nothing falls into the headunit's clipped right edge. It replaces the small Windows Yes/No boxes. Closing it or pressing Esc answers No.
- Installation revision 3 replaces direct writes from executable-mapped payload memory with a writable, page-aligned RAM buffer and 4096-byte chunks. For the Bluetooth owner, a USB-launched manager first verifies `BluetoothOwner\btNeoP.exe` against its embedded intended bytes, copies it to a unique internal pending file using CE `CopyFile`, then flushes, closes and verifies every byte before activation. A missing USB source or offline recovery uses RAM staging; a present source with wrong/unreadable bytes is refused. Neither strategy bypasses readback, process checks, original backup or rollback. The car's earlier zero-filled staging failure is captured evidence; the precise driver/cache cause remains unproved. This changes the transfer path and still requires a headunit retry to confirm the outcome.
- Diagnostic revision 2 adds the first eight mismatch offsets and expected/actual bytes with nearby byte windows, full expected-length mismatch counts and FNV-1a fingerprints, requested/returned read lengths, file sizes/attributes, free space on DiskA/DiskA3/DiskB, running-process names, and embedded-data alignment/fingerprints before writing. Numeric fields are hexadecimal. Fingerprints are diagnostic summaries; activation still requires exact byte matching. A failed readback, write or activation rename also attempts to save uniquely named `.actual.bin` and `.expected.bin` evidence beside the report, up to four pairs per attempt. Diagnostic rereads and exports never retry or activate a failed installation. Bring back the USB with the report and both binary evidence files; the staged source remains preserved internally. If USB export is unavailable, the report records the failure and available mismatch details.
- Install / Repair always saves a unique `GMarket-install-XXXXXXXX.txt` report beside the running manager, independently of runtime Logging ON/OFF. If that location cannot be written and CE recovery checks pass, it tries `\DiskA3\GMarketRecovery`. The status shows the saved path or explicitly reports a save failure. Reports are UTF-16LE and include deployment paths, failing API/step, CE error code, the final outcome and Bluetooth rollback verification. The first failure is preserved through rollback; earlier reports are never overwritten. Return the new report after a failed installation. Short successful writes and byte mismatches have explicitly documented synthetic codes.
- Bluetooth Music includes Play/Pause/Stop through the verified owner interface. Phones provides live names, Connect, Add/Cancel pairing and the factory PIN. Calls adds dialing, selected-phone saved contacts, answer/hang-up, DTMF, microphone mute and audio transfer. Workers keep requests off the UI thread and never automatically retry an unknown timeout. See `BT-INTEGRATION.md` for capabilities, tests and remaining headunit validation.
- Install / Repair now backs up the exact original Bluetooth executable and installs the adapted owner at `\DiskA\application\BT\btNeoP.exe`, with `ABH.dll` beside it. The unchanged factory supervisor starts one owner at the same path. Quarantine and Uninstall restore the byte-identical original. This requires writable DiskA and the special CE recovery desktop with Bluetooth/supervisor and other OEM/helper processes stopped. Unknown owner, proxy or backup bytes are refused.
- The main screen has AM, FM and Bluetooth. SAT, fuel, music-sync text and Wi-Fi check have been removed. Bluetooth occupies the former SAT row. Opening Bluetooth hides the main controls, title and K.K.; background taps and source shortcuts stay blocked until Back.
- K.K.'s experimental internal decoder spectrum drives smooth eased guitar strokes from copied playback PCM, with a fixed elbow and an arcing wrist. His head independently nods in a gentle loop while the body and guitar stay planted. Idle sway and idle strumming remain removed. The microphone remains for voice commands. Bluetooth and radio still have no verified PCM feed. See `MUSIC-SPECTRUM.md` for source coverage, validation and physical-test limits.
- Runtime logging defaults **ON when USB is connected at startup**, and **OFF without USB**. Removing USB stops runtime writes. The manager's **Logging OFF** saves a manual override; **Logging ON** restores the USB default. Restart normally after changing it or reconnecting USB. Existing logs remain in `\DiskA3\GMarket-v2\Logs`; **Collect report** exports them to USB. This controls Homebrew, voice, Bluetooth, splash and Wi-Fi diagnostics, not Hyundai's independent facilities.
- App, voice, splash image/helper and Wi-Fi helper install under `\DiskA3\GMarket-v2`. Normal use no longer needs USB. Factory voice resources remain at their original read-only locations.
- `\DiskA3\GMarketRecovery\GMarketManage.exe` carries verified repair copies of every app component. It remains after uninstall, so reinstall/repair does not require USB as long as internal storage and the recovery manager remain readable.
- Logging OFF skips the runtime writer thread and Bluetooth diagnostic timer. Bluetooth diagnostics stop when Homebrew closes. Hidden Homebrew windows stop repainting/animating while audio, voice and status servicing continue. The splash caches its scaled background instead of rescaling the bitmap every frame.
- Homebrew opens 16 pixels farther left and reapplies that position on reopen/foreground restoration. Touch coordinates remain relative to the window. The recovery manager is a 740 x 440 panel at screen (8,8), with large controls and Close; dragging is unnecessary. Actual head-unit positioning still needs a parked check.

## Recovery controls

Run GMarketManage from the **special CE recovery desktop**, with Hyundai media/controller and Homebrew helpers absent. The manager checks this before modifying files; it does not kill them.

**Install / Repair** saves and verifies the internal recovery manager, quarantines a recognized active hook, stages each app file, flushes/closes and reads it back byte-for-byte, and installs the small boot hook last. Changed app files and interrupted stages are retained under unique names. A failed installation must not be treated as success.

**Quarantine** renames the recognized optional boot hook out of the startup path. App files remain. **Install / Repair** restores it.

**Uninstall** disables the hook and deletes only byte-identical managed app files. Recovery manager, changed files, settings, logs and quarantines remain. This deliberate retention permits offline reinstall and preserves evidence.

Unknown or damaged active hooks are refused. Existing SplashCheck recovery is still needed to collect/identify such hooks. A damaged or unreadable recovery manager/internal volume can still require the USB copy; offline repair is not a guarantee against storage failure.

## Splash limitation

The existing G Market / heron overlay now runs from internal storage. It retains the verified navigation Caution/Agree lifecycle and foreground/timeout guards.

**It does not replace the earliest Hyundai/BlueLink boot image.** The verified firmware dump places that bitmap at flash offset `0x060000`; see `analysis/firmware/successful-dump-findings.md`. No validated flash-write and rollback mechanism exists in this candidate. ROM, bootloader, firmware bitmap and maps remain unchanged. Normal installation replaces the recognized Bluetooth executable with its three-byte import-name variant and adds the HMI forwarding proxy. If DiskA writes still fail after guarded remount/retry, the manager verifies a relocated startup chain on DiskA3, backs up HKLM Init Launch100 and redirects it last. GMarketRelocate.exe selects that route directly. See DISKA-WRITE-ACCESS.md for verification and restoration behavior.

## Validation

`arm-validation.json`, `loader-validation.json`, `voice-ui-validation.json` and `position-validation.json` record actual compiled ARM instruction tests with simulated CE APIs. `native-validation.json` separately records the original-ROM emulator result, including its passed/failed status and exact manager hash. Neither proves physical-car behavior.

Do not infer successful installation from a build or a dialog opening. Native deployment and a parked car check (normal Hyundai display, reversing camera, touch alignment, voice and Bluetooth audio) are separate gates.

Build: `python usb-sky-menu/source-local/build.py`

ARM checks: `python usb-sky-menu/source-local/validate.py` and `python usb-sky-menu/source-local/validate-regression.py`

Original CE test: `python usb-sky-menu/source-local/run-native.py`

GMarketRelocate.exe now includes Collect report for startup/failure evidence and Logging ON to clear a manual OFF override for the next normal boot. Install/Repair saves before/after snapshots automatically. After a failed boot, use Collect report while remaining factory processes are still visible, and retain the report with its uniquely named collected files. See DISKA-WRITE-ACCESS.md for collection bounds.
