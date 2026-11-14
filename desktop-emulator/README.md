# Azera desktop workbench

Double-click **Start-Azera-Workbench.bat** on this computer. It opens
http://127.0.0.1:8765. Keep the console open; Ctrl+C stops the server.
An already running workbench is reused. It only listens on your computer.

## Using it

- **Hyundai screens:** browse the original Navigation, Radio/media and Bluetooth
  screen catalog. Navigation has 106 recovered control layouts and one runtime
  map template. Radio/media's 57 templates and Bluetooth's 24 templates are empty
  roots: their controls must still be recovered from executable code.
- **Artwork:** browse all 1,792 original bitmaps. Use the system selector and search.
- **App project:** select a screen/control, edit its text and coordinates, add labels,
  buttons or screens, and set a button's destination. Click **Build & preview**.
  The compiler builds a real ARM Windows CE MatMessage.dll, and the preview
  executes that DLL's ARM callbacks. The sample app links Home → Settings → Back,
  and Return to Hyundai closes it.
- **Existing menu plugin:** choose this mode and restart the ARM app to preview the
  existing plugin's Homebrew button, app window and Return to Hyundai button.
- **Save screenshot:** exports the 800×480 preview as PNG.
- **Native animated sky menu:** the standalone HTML preview was removed. The
  actual ARM CE application is in `usb-sky-menu/AzeraSkyMenu/AzeraSkyMenu.exe`.
  It runs in your real booted firmware under CERF. `usb-sky-menu/Start-Native-Preview.bat`
  opens that native emulator preview. Its shared CE source also builds the OEM
  MatMessage.dll plugin. Buttons only select highlights; Close/Return exits.
- **Export project / Generated C:** keep the project JSON or inspect generated
  native source. Project JSON is also editable directly for additional screen IDs.

## What is accurate, and what remains

This is a **resource browser plus a homebrew ARM application emulator**, not a
completed whole-head-unit emulator. Original bitmap pixels and decoded navigation
control rectangles are recovered from your own files. Firmware changes numeric
template labels at runtime; their exact language bindings are not recovered.
These placeholders are hidden by default and can be shown using the checkbox.
OEM screen transitions, scrolling/list population, radio, audio, GPS and vehicle
communications are not emulated. Choosing a screen from the list is independent
of the original firmware's navigation logic.

Homebrew callbacks execute actual ARM machine code through Unicorn. A small,
explicit compatibility layer simulates the CE window/drawing/file APIs used by
our app. Browser rendering approximates native CE fonts and decorations. It is
useful for control placement and button navigation, but is not a pixel-perfect
proof of behavior on the car. Unsupported APIs stop with an error. Logging writes
to a virtual DiskB held in RAM, not a physical USB drive.

The full-machine CERF experiment boots your original Hyundai Windows CE firmware
to a visible 800x480 CE 6.0 desktop. Virtual DiskA mounts. Repairing UART1 TX IRQ72
now lets the original UComH_New.exe create its hidden controller window and enter
its message loop. With that controller running, HGAMedia.exe starts without the
previous UComH-not-found error and creates its original base/overlay windows.
Those windows remain hidden: visible OEM menus have not yet been reached.
The original navigation app now starts, and the existing DiskA2 files are exposed
read-only without copying through a virtual DiskA alias. The returned primary map
in Azera-map-backup/Run00000001 is verified against the device CRC32 and mapped
read-only. Navigation accepts its format and completes primary map initialization,
then creates SHOT_MAP, OSD and other navigation windows. Those windows remain
hidden; the latest screenshot still shows the CE desktop. NA_LE.haftlt is absent
and the older desktop copy of hafp03 is empty; neither is proved to cause the
current hidden-window state. Micom/DSP peer states and MMC backing remain incomplete. This experimental port lives under
analysis/emulator-tools. See analysis/firmware/desktop-emulation-findings.md for
evidence and the limits of each boot test.

Screen names use the exact identifiers recovered from firmware resources, including
numbered names. The naming evidence panel shows the original resource name, ID and
GUID. Runtime titles remain unverified where localization or executable-created
controls are missing. Firmware IDs, project IDs and compiled app symbols are unchanged.
Jev's cached review remains an offline analysis artifact; it is not loaded or displayed
by the workbench. The review tool does not store the API key in generated code.

## Outputs and development

The first original Hyundai radio screen has now been visibly verified in the
native emulator: `azera-original-radio-screen.png`, with evidence in
`original-radio-validation.json`. This runs the original HGAMedia binary and
ROM with read-only maps and an experimental simulated parked-car Micom peer.
Simulated Radio selection now restores it after navigation startup, and a native
touch on Sound opens the original Sound menu (`azera-original-sound-screen.png`).
Navigation and the remaining menus are still being investigated.

The original Caution/Agree screen is also visible after simulated Navigation
selection (`azera-original-caution-screen.png`). Starting Navigation before the
controller avoids the earlier priority-call suspension, but initialization then
returns -1015 because the configured `NA_LE.haftlt` is missing. The separate
`../usb-navigation-map-collector/AzeraNavMapGrab-USB.zip` retrieves only that
lookup file and verifies its USB copy; its README gives the physical launch path.
Returning this file may reveal additional initialization dependencies.

For the animated homebrew app, open
`http://127.0.0.1:8765/firmware.html?mode=homebrew` and choose **Start preview**.
This boots the original CE firmware and runs the compiled ARM app. The browser
shows captured native frames and forwards taps to the emulated touchscreen.
See `NATIVE-HOMEBREW-PREVIEW.md` for controls and preview limitations. Stop this
preview before starting the original Hyundai firmware mode.

- `project.json`: saved project, updated after a successful build and runtime load.
- `native/MatMessage.dll`: compiled development DLL. **It has not been installed or
  tested on the car.** The existing USB installer embeds a different DLL and
  deliberately refuses foreign replacement files; this is not an install package.
- `native/animated/MatMessage.dll`: separate animated prototype DLL; never replaces
  the project DLL or the installed USB package. Its real ARM callbacks handle
  WM_TIMER, touch selection and GDI painting with a persistent double buffer.
- `source/animated/scene.c`: editable native scene. Build with
  `python desktop-emulator/source/animated_build.py`; verify with
  `python desktop-emulator/source/verify_animated.py`. Verification covers actual
  ARM animation, all five inert selections, GDI cleanup and close/reopen.
- `../usb-sky-menu/AzeraSkyMenu-USB.zip`: native ARM Windows CE animated app,
  OEM plugin and matching installer. The standalone app has been tested inside
  the original CE firmware, including animation, five highlight selections and
  close/resource cleanup. The new version has not been installed on the car.
- `../usb-sky-menu/Start-Native-Preview.bat`: launch the native app inside CERF.
  The former standalone HTML/CSS/JS preview and its API routes were removed.
- `source/generated/plugin.c`: generated C. A new project build regenerates it.
- `web/data`: PNGs, Hyundai font copy and catalog decoded from original resources.
- `validation.json`: actual ARM instruction tests and resource/hash checks.

All original backups, My Device files, current USB packages, map files and the
physical head unit are left unchanged. Native Hyundai firmware mode exposes
DiskA2 map files read-only; homebrew mode does not mount the map backup.

The launcher uses this computer's existing Python, Flask, Pillow and pefile plus
the workspace's Unicorn/Zig tools in analysis/collector-tools. It is intended to
stay in this workspace. To regenerate resources:
`python desktop-emulator/source/resources.py` from the workspace root.
To verify the supplied sample app: `python desktop-emulator/source/verify.py`.
