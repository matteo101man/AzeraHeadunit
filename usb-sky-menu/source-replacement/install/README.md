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

- **Writing `\DiskA\Application\systemCfg.xml` with `\DiskA3\writable.cgf`.** Earlier car writes to DiskA failed, which fits the boot-time read-only flag that `writable.cgf` skips. If it still fails, Setup changes nothing and says so. The fallback is the `\DiskA3\Isv\MatWindowsCE_ha.exe` slot UComH launches, or the proven MatMessage.dll hook.
- **UComH launching `GMarketBoot.exe` as PATH_Av, and forwarding the command line.**
- **G Market running as UComH's "Media"** (its own phase).
- **First log line:** the emulator's shared folder lost the CRLF after the first log line; check this on a real FAT volume.
- **Car link after the update restart:** after the restart in the emulator, the simulated car link showed "no car link" for the relaunched G Market.
