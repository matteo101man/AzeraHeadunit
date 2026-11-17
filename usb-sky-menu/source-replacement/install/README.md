# G Market install, recovery and Wi-Fi updates

| File | What it is |
|---|---|
| `boot.c` → `GMarketBoot.exe` | What UComH starts as the AV app once installed (`systemCfg.xml` `PATH_Av`). It launches G Market and falls back to the untouched factory `HGaMedia.exe`. It also applies signed updates and rolls them back. |
| `setup.c` → `GMarketSetup.exe` | Installer window. It sits at x=0, is 700 px wide and uses 216x88 buttons: Install/Repair, Restore factory HGaMedia, Uninstall, Back up / Restore USB driver, Close. |
| `common.h` | File helpers, SHA-256, `manifest.txt`. |
| `update.h` | `.azup` bundles: Ed25519 (TweetNaCl-derived), staging, apply, rollback. |
| `syscfg.h` | Changes only the `PATH_Av` value in `systemCfg.xml`. |
| `ops-startup.h` | Switches the startup between factory and G Market, including the `writable.cgf` + one-restart flow. |
| `ops-files.h` | Install/repair/uninstall of files and the iPhone driver backup/restore. |
| `make_update.py` | `keygen` (once), `build`, `verify` for signed update bundles. |
| `package_usb.py` | Makes the USB folder `GMarketSetup\` (with README.txt) and optionally a `.azup`. |
| `build_install.py` | Builds both exes and checks every import against the car's ROM `coredll.dll`. |

The signing key is at `%USERPROFILE%\.azera\update-signing-key.pem`, outside the repo. Back it up. `update-key.h` holds its public half.

```
python build.py                               (G Market, from source-replacement)
python install/build_install.py
python install/package_usb.py --version 1.0.0 [--bundle]
python install/tests/test_install.py          (47 host checks)
```

## Verified

**Host (Windows-native builds of the same C):**
- Ed25519 + SHA-256: the RFC 8032 vectors and 900+ generated cases.
- Boot scenarios:
  - healthy start, USB restore flag, two crashes leading to factory, corrupted exe;
  - signed update; tampered, wrong-key and self-replacing bundles rejected;
  - crashing update rolled back, update applied through the restart exit code, power cut mid-apply undone.
- `systemCfg` switch against the real factory file, byte-exact both ways.
- Read-only DiskA restart flow.
- Install/repair/uninstall and driver backup/restore.

**Emulator (original ROM, CERF), 2026-11-16:**
- Setup installed the package from `\DiskA3`. All files were byte-identical, and the driver backup was saved automatically.
- With no `\DiskA` in this emulator, the startup switch correctly stopped with "systemCfg.xml is missing".
- GMarketBoot started G Market, which marked itself healthy after 12 s.
- A signed 1.0.1 bundle dropped into `GMarketInbox` while G Market was running:
  1. Info showed "Restart to install update" and the tap sent exit code 0x4155.
  2. The ARM signature check passed (about 2.5 s) and the update was applied.
  3. G Market relaunched, the update was committed, and Info showed "G Market 1.0.1".

## Not verified (car)

- **Writing `\DiskA\Application\systemCfg.xml` (car, 2026-11-17): did not survive a restart.** Setup 1.1.0 wrote and read the file back in one pass, but after the restart the factory HGaMedia still started. That matches earlier car results, where `\DiskA` writes went back to their old contents at power-off. Install no longer touches `\DiskA`.
- **Start through the factory ISV slot (since 2026-11-17).** The factory `systemCfg.xml` has `isv="true"` and `PATH_Isv="\DiskA3\Isv\MatWindowsCE_ha.exe"`. UComH 0x162A0 starts it at every boot right after HGaMedia, without waiting. Setup copies GMarketBoot.exe there (backing up any program already in the slot).
  - Started from the slot, the launcher waits until HGaMedia has run for 6 s, closes it (toolhelp + TerminateProcess), starts G Market with `/ucomh-media`, and closes HGaMedia again if it reappears.
  - Factory = leave HGaMedia running, or start it again if the launcher closed it. `\DiskA3\GMarket\factory-mode.txt` (Restore factory / Uninstall) turns it off even while the slot file is in use.
  - Host tests: 10 ISV boot scenarios and 18 Setup ISV/log checks.
  - Emulator, original ROM (`tests/run_isv_native.py`, 9/9 checks, 2026-11-17):
    1. The original UComH with the factory systemCfg started the real HGaMedia and then `\DiskA3\Isv\MatWindowsCE_ha.exe`.
    2. The launcher closed HGaMedia about 8 s after it appeared.
    3. G Market started, and UComH logged `Complete Register process -- PATH_Av in CStateRun`, accepting G Market as Media.
    4. G Market marked itself healthy.
  - **Car, 1.2.0 (2026-11-17): G Market started at boot, but every car feature showed as unavailable, app sounds were silent, and Karaoke crashed.**
    - Cause: the launcher closed HGaMedia 6 s after it appeared, but HGaMedia registers with UComH as Media (70) within about 0.5 s. UComH 0x17D70 never replaces a registered entry whose window is still recorded (0x182FC returns "Complete Register process" and changes nothing). The car's traffic therefore kept going to HGaMedia's closed window.
    - Fix in 1.3.0: close HGaMedia as soon as it appears, before verification. Emulator: seen after 41 ms, closed by 399 ms, then exactly one registration (G Market's, in StandBy) with initOfAvApp and "Change current APP".
    - Fallbacks: a Run-state registration becomes READY after 1.5 s and sends the three status queries itself. If no traffic arrives within 45 s, logs are copied with the reason "HGaMedia registered first?".
  - The emulator's RAM drive cannot hold the install, so that run used `tests/boot_emulator.c`, the same launcher reading `\DiskA3` from the shared folder. Not yet run on the car.
- **Setup > Copy logs to USB** writes `state.txt` (slot state, factory mode, systemCfg, writable.cgf, processes, folder listings) plus the recovery/G Market logs and systemCfg.xml to `\DiskB\GMarketLogs`. Pairing records are not copied.
- **UComH launching `GMarketBoot.exe` as PATH_Av, and forwarding the command line.**
- **G Market running as UComH's "Media"** (its own phase).
- **First log line:** the emulator's shared folder lost the CRLF after the first log line; check this on a real FAT volume.
- **Car link after the update restart:** after the restart in the emulator, the simulated car link showed "no car link" for the relaunched G Market.
