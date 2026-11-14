# 2013 US Hyundai Azera head unit: Codex handoff

Latest October 7 (supersedes earlier v7-removal assumption): splash still occurs; FM/AM startup-button method reaches CE. Owner says v7 removal was assumed from choosing No/logs, not verified; second Yes confirmation is required. No v10/CE helper installed. Built AzeraSplashCheck-v1: actual plugin file check, read-only process/window/startup/registry/storage evidence, 90-second snapshots, confirmed exact known v7-v10 plugin USB backup/read-back and same-folder quarantine rename (only when HGAMedia absent), optional asynchronous show of an existing verified HGAMedia window. 27 actual ARM cases, 44 original COREDLL imports, corrected native original-ROM collection passed; no physical display recovery proven. See Azera-Splash-Recovery-Handoff.md. First native test caught unused unresolved GetCurrentProcessId; declaration removed, subsequent test passed.

V2 ASR car collection was explicitly stopped after unresponsive DAT copy. Expected font 61,348,187 bytes, saved 9,306,112; REQUIRED VOICE FONT NOT COPIED. Preserve under analysis/device-results/asr-backup-stopped-20261007 with hashes. No complete factory voice font or native initialization success. Resource validator now refuses collector-reported incomplete nonempty fonts (10 cases). V3 collector uses worker copy thread and separate GUI, stage/wait-time display, cooperative Stop pending until storage call returns; 28 actual ARM interleaving/error cases and native original CE thread/critical-section/join on missing-ASR path passed. Local ZIPs built for both tools. E: again stalled writing diagnostic package/manifest despite reformat; do not claim full USB staging until package-and-stage.py completes and usb-copy-validation.json passed. Diagnostic EXE was read back fully matching local hash on retry, but tiny subsequent metadata writes stalled. User asked whether another USB is available via pending async question. Prior car results were not modified; no tool installed in the headunit by us.

October 7 USB restoration supersedes the failed staging below: owner reformatted E: successfully as FAT32 and authorized restoring necessary files. Restored AzeraSkyMenu-v7 (exact v7 app/plugin with v7.1 USB-fix installer), AzeraSkyMenu-v10 plus exact v7 remover inside it, AzeraASRBackup-v2, AzeraTouchRead, optional AzeraCEAccess-v1, Wi-Fi results and prior runtime/install logs. Interrupted v1 ASR run preserved under AzeraASRBackup-v2/PreviousIncompleteResults/Run00000001; no obsolete v1 executable copied. READ-ME-FIRST.txt and USB-FILES-SHA256.json added. 33 unique files (~6.92 MB) verified against local SHA-256; initial copy took 7.55 seconds, subsequent complete verification passed. Evidence: analysis/usb-cleanup/restored-20261007/copy-validation.json. No deletions or installs. PreviousVersionRemoval folders omitted. Normal OEM display/camera still require check after v7 removal before reinstallation. V2 helper ready for physical collection; voice recognition remains uninitialized because prior required font is empty.

October 7 latest physical update: owner confirms the FM/AM startup-button method reached CE and v7 was removed; normal OEM display and reversing camera have not been checked afterward. V1 ASR backup was laggy/busy on a DAT and interrupted. Seven-file run preserved with hashes under analysis/device-results/asr-backup-interrupted-20261007; essential ps_vf font is zero bytes and report has BOM only, so it cannot initialize the recognizer and does not prove an empty factory source. Collector v2 is built/packaged (26 ARM validation cases; all 25 imports including GetTickCount resolve in recovered COREDLL). It reduces per-chunk repaints, shows byte counts and flushes log checkpoints; synchronous driver stalls remain possible. Empty fonts now rejected by collector and native resource validator (9 adaptation tests pass). USB E: is FAT32 with ~31.39 billion bytes free, but writes are unusually slow; staging v2 currently needs verified completion. Do not reinstall homebrew before display/camera recovery check. PreviousVersionRemoval folders redundant: installers offer removal and exact v7 remover saved in v10. Owner will manually clean up; automated deletion remains paused.

Updated: October 6, 2026, approximately 2:31 PM America/New_York.

## Read this first

Continue this existing investigation. The owner has reached the stock head unit's Windows CE desktop and copied its application files to USB without removing the unit. The immediate next task is offline inspection of those files when provided, not flashing an unverified image.

Ultimate goals: understand the unit, obtain/update maps if possible, explore custom software/firmware, and assess whether CarPlay could be added. CarPlay is not implemented or established as feasible on this unit. No compatible update package or reliable recovery procedure has been validated.

The owner does not want to remove the head unit, go through Hyundai/dealers, or rely on the old update vendor. They reported the old vendor was defunct and Hyundai's US website only listed 2015–2017 Azera. Do not keep recommending those same routes as though they are new findings. Treat vendor status and catalog observations as the owner's reports unless independently rechecked.

Preserve original files. Inspect backups offline first. Do not substitute Korean firmware, firmware from another Hyundai, or the Linux hack described below. Do not rename/delete the original launcher, create recovery trigger files, or flash anything merely because a developer menu offers USB upgrade.

## Current state and what remains to confirm

- Windows CE desktop and Explorer access: confirmed by owner photographs.
- USB drive is **DiskB**: confirmed by unplugging it and seeing DiskB disappear.
- DiskA contains **Application**, **Shared**, and **Model**: confirmed photograph.
- Owner followed instructions to copy all three DiskA items to DiskB and said **“Ok done.”** No file-count/hash verification has yet occurred.
- DiskA2 and DiskA3 backups were suggested afterward. Completion has NOT been explicitly confirmed.
- Application Data backup was also suggested. Completion and its original path have NOT been confirmed.
- Application binaries/backups have NOT yet been uploaded or analyzed in this conversation.
- Only the diagnostic text log was analyzed earlier.
- No software was deliberately installed, modified, or flashed during this process.
- Touchscreen calibration succeeded, but tapping near the upper edge and double-tapping remain awkward.
- Current USB capacity/model/partition layout has not been confirmed. Do not infer it from purchase recommendations.

## Vehicle and physical interface

Vehicle: US-market 2013 Hyundai Azera, HG generation. Korean counterpart is Grandeur HG, but same car platform does not establish head-unit or firmware compatibility.

Factory integrated navigation/audio unit, Dimension badge, Bluetooth, HD Radio/XM, integrated CD slot. Top physical keys: FM/AM, XM, MEDIA, PHONE, DISP, INFO. Navigation keys: MAP/VOICE, DEST, ROUTE. Large PWR/VOL control. Settings gear button at far right. Left keys include SEEK/TRACK, TUNE/FILE, ENTER.

First Phone information screenshot showed **TMU NA, version 11.02**. This is information on the phone/telematics screen, not an established main head-unit model identifier.

### Normal System Information screen

| Field | Observed value |
|---|---|
| S/W VER. | HG.USA.SOP.00.016 |
| FIRMWARE VER. | HG.USA.SOP.120723.019 |
| NAVI APP VER. | HG.USA.SOP.001.120611 |
| MAP VER. | USA.05.04.13 |
| Device ID | 5404993380 |

This screen has a globe/satellites illustration and a Map Upgrade button. The owner previously got **“USB disconnected”** when pressing Map Upgrade. That error did not prove a compatible update package was available or loaded.

### Developer Version Information (HG_AVN)

| Component | Observed value |
|---|---|
| Rel | HG.USA.SOP.001.121012 |
| Navi | HG.USA.SOP.001.120611 |
| DrFish | V2.30 10.17.15 |
| M/M | HG.USA.SOP.029.120919 |
| M/H | HG.USA.00.072.110228 |
| Micom | HG.USA.SOP.120723.019 |
| XMH | ALL.USA.00.001.110924 |
| LCD | 000.2010.03.16.01 |
| EBT | 000.2011.11.17.00 |
| O/S | 000.2011.11.17.00 |
| V/H | HG.USA.00.355.120927 |
| VDE | USA.2012.07.21.00 |
| BT | HG.USA.SOP.01.121011(3.30.6) |
| AMP | V1.31.06 (05.24) |
| PGS | FF.FF 06 (spacing as photographed) |
| Cubis | Blank |

Map-format entries visible below these fields:

- Hafp: FORMAT_VERSION_03.01.02(DATA_VERSION_2012.04.13.22)
- Hafr: FORMAT_VERSION_02.02.00(DATA_VERSION_2012.03.15.19)
- Hafs: FORMAT_VERSION_03.13.00(DATA_VERSION_2012.04.11.18)
- Haft: FORMAT_VERSION_01.01.00
- Haftlt: FORMAT_VERSION_01.02.00(DATA_VERSION_2011.12.27.10)

The ordinary Firmware value matches **Micom**. Do not assume it represents the entire Windows CE OS image.

## How we got this far

### 1. Map/custom-firmware research

The owner initially asked about USB/SSD updates, custom firmware, and porting CarPlay. No verified downloadable US 2013 Azera update package was found during the conversation. Research expanded to Korean-language Grandeur HG sources and older Hyundai Windows CE systems.

### 2. Touchscreen recalibration

Hyundai TechNet Times documentation provided a calibration button sequence. The document lists several other models, not Azera, but the owner actually tried it and said **“That worked!”**

Sequence described after acknowledging the navigation caution screen:

1. MAP/VOICE twice.
2. DEST twice.
3. ROUTE twice.
4. MAP/VOICE once.
5. DEST twice.
6. ROUTE twice.
7. Repeat the latter MAP once / DEST twice / ROUTE twice group as needed until the calibration crosshair appears.

Follow the crosshair targets accurately; the published procedure includes tapping to save within 30 seconds after the final target disappears. Consult the source if repeating rather than relying on a paraphrase.

Source: https://static.nhtsa.gov/odi/tsbs/2013/MC-10061028-2273.pdf (PDF pages 5–6, printed pages 6–7).

### 3. Developer menu

Confirmed access path on this unit:

**Settings gear → Main → System Info → hold the center of the touchscreen. Release when DEV_MODE appears.**

The owner first saw the menu briefly and then successfully entered it. No password was reported.

DEV_MODE buttons:

- GPS/DR
- Version Info
- AMOS
- Replace Car Pos.
- GCF INFO
- Memory View
- Copy log to USB
- Debug Msg Log
- RP_TEST (greyed out)
- USB upgrade

Memory View toggled a small overlay: Phys 37,648 KB / Virt 985,536 KB. It was not a file manager. These values do not establish installed RAM or storage capacity.

Copy log to USB produced the diagnostic log below. Debug Msg Log appears related to enabling/disabling logging; exact behavior is not fully established. AMOS, RP_TEST, GCF INFO, and USB upgrade semantics are unverified. Do not invent acronym expansions or call these recovery/backup features without evidence.

### 4. Diagnostic log established the platform

Filename: **debug0_2000-3-13-3-56.txt**.

Earlier uploaded-file identifier: file_000000000f8081f5808bf14b0c10bc4d.
ChatGPT file identity: libfile_93df3c4018a881919cd7773bbd5e3fdd.
Earlier scratch path: /workspace/scratch/9cedaa5930af/upload/debug0_2000-3-13-3-56.txt. This path may no longer exist in another session; obtain the actual supplied log rather than assuming access.

Important lines extracted:

```text
Windows CE Kernel for ARM (Thumb Enabled) Built on Jul 16 2008 at 12:33:56
Hyundai Autonet Windows CE Kernel for EVM 3530,Built Nov 17 2011 at 16:07:19
OEMGetExtensionDRAM: returning 0x0b400000 bytes of ram at 0x88800000
GPS I2COpen OK!! (OMAP_DEVICE_I2C3)
+I2COpen(OMAP_DEVICE_I2C2)
moviNAND protection succeed.
Run \DiskA\Application\UComH_New.EXE
```

Other observed paths:

```text
/DiskA2/MAP/MAPDATA/NA_LE.hafp
/DiskA2/MAP/MAPDATA/NA_LE.haft
/DiskA2/MAP/MAPDATA/NA_LE.haftlt
/DiskA2/MAP/MAPDATA/NA_LE.hafr
/DiskA3/DrFish/RTCT.bak
/DiskA3/DrFish/GPNV.bak
```

Also present: OMAP surface allocations, HGAMedia/HGCMedia messages, WM_COPYDATA, IOCTL_USB_STATUS, USB detach messages, RTC warnings, and log save start/off messages.

**Confirmed:** Windows CE, ARM executable platform, Hyundai Autonet kernel, the launcher path and map/navigation paths.
**Strong inference:** TI OMAP3530-family platform, based on EVM 3530 and OMAP device references. Exact PCB/model and full hardware specifications are still unknown. Windows CE 6 is plausible from related BSPs, but do not present the exact OS release as proven by the quoted log lines alone.

The log's year-2000 filename is related to incorrect initial RTC state; it is not a firmware build date. It contains location/device data. Avoid posting the full log publicly unnecessarily.

An earlier tentative identification using an FCC AN241HGAN candidate and i.MX51 photos was superseded by the direct log evidence. Do not carry forward an i.MX51 identification for this unit.

### 5. Windows CE desktop / file explorer

A firsthand 2012 Genesis owner report described a hidden key sequence for a unit also using UComH_New.exe:

1. Insert USB.
2. Turn on car/head unit.
3. **MAP/VOICE once → ROUTE twice → DEST twice → MAP/VOICE once → ROUTE twice → DEST twice → MAP/VOICE once.**

Source: https://genesisowners.com/genesis-forum/threads/need-files-from-2012-genesis-please-ucomh_new-exe-error.46195/

This was initially given as a related-model lead, not a verified Azera procedure. We suggested starting at the Agree screen, although the source does not explicitly specify whether to dismiss it. The owner subsequently supplied photos of the Windows CE desktop and Explorer. **Desktop access is now confirmed on this Azera; the owner did not explicitly narrate which exact variation they used.** The file-explorer sequence is different from the calibration sequence above: note ROUTE before DEST.

Desktop has My Device in the upper-left and Start in the bottom-left. In My Device, observed items:

Application Data (first root folder, initially hard to read), CD Disk, DiskA, DiskA2, DiskA3, DiskB, Documents and Settings, My Documents, Program Files, Temp, Windows.

DiskA photograph: Application, Shared, Model.

DiskA\Application photograph: ASR, AV, BT, NAVI, XMDA, systemCfg, UComH_… (name truncated in icon view). The log supplies the full launcher name UComH_New.EXE; the photo alone does not show its complete filename or extensions.

### 6. Touch interaction workarounds

Slow double-taps on names triggered rename. Advice was to tap empty space to cancel and use faster double-taps on icons, File → Open, or press-and-hold context menu if available. File menu at the top edge was difficult for the owner to touch. They eventually opened DiskA and Application successfully; exact successful workaround was not reported.

Explorer toolbar observed: Back, Forward, yellow Up-folder, X/Delete, Properties, view dropdown. Avoid X/Delete. Yellow Up-folder is useful to navigate without the high menu bar.

### 7. USB identified and application copy completed

Owner unplugged USB with no transfer running: **DiskB disappeared**. This establishes DiskB as the removable drive in this session.

Instructions performed and reported complete:

1. Open DiskA.
2. Edit → Select All (Application, Shared, Model).
3. Edit → Copy, not Cut.
4. Up to My Device.
5. Open DiskB.
6. Edit → Paste.

Therefore these three items should currently be at the USB root unless the owner later reorganized them. Verify actual contents and completeness on the computer.

Additional suggested copies, not confirmed complete:

- DiskA2 contents into DiskB\DiskA2_backup.
- DiskA3 contents into DiskB\DiskA3_backup.
- Application Data into DiskB\ApplicationData_backup, while recording its original source path.

DiskA2 maps may be large; DiskA3 was prioritized if space/time is limited. A locked-file error should be recorded/skipped, not fixed by changing original files.

## Storage recommendations already discussed

A plain 32GB USB-A USB 2.0 drive, FAT32, single MBR partition was recommended as a conservative starting choice. SanDisk Cruzer Blade 32GB was an example, not a tested guarantee. Hyundai manuals list FAT12/16/32 support; MBR and 32GB were practical recommendations, not established hard requirements or a proven maximum.

64GB could work but has not been verified, may arrive as exFAT, and provides no flashing benefit unless an eventual compatible package requires its space. SSD support is untested and depends on USB storage recognition, filesystem/partition layout, enclosure behavior and available power. Do not confuse the ordinary navigation updater's current requirements with this older unit's requirements.

Manufacturer drive source: https://www.sandisk.com/products/usb-flash-drives/sandisk-cruzer-blade-usb-2-0
Manufacturer manual mirror consulted: https://manualzz.com/doc/56092763/hyundai-2013-azera-user-manual

## Research leads and applicability limits

### User-linked custom firmware guide

https://programmingwithstyle.com/posts/howihackedmycarguidescreatingcustomfirmware/

That guide concerns a newer Linux DAudioGen2V system. Its firmware formats, signing/encryption work, and installation procedure have not been shown applicable to this Windows CE unit. Do not transplant keys, payloads, or flashing instructions.

### TI platform sources

- https://www.ti.com/product/OMAP3530
- https://software-dl.ti.com/sdoemb/sdoemb_public_sw/wince_sdk/latest_1_x/exports/BSP_WINCE_ARM_A8_01_02_00_Release_Notes.pdf

These support investigating an ARM Cortex-A8 / OMAP Windows CE platform, but do not prove this car's exact RAM, clock, board or installed BSP.

### Korean Grandeur sources

Official Korean software list consulted:
https://update.hyundai.com/KR/KO/updateNoticeView/software-version

Reported research observations: older HG Gen2 identifiers HG.KOR.SOP.00.079 / HGAVM.KOR.SOP.00.077; 2013 HG Gen3 identifiers HG.KOR.SOP.14.054 / HG_MTS; later HG Gen4 identifiers ST.HGNT.KOR.E553… . The owner's USA SOP.00 pattern suggests the older family, but is not sufficient for a firmware match. Recheck exact source dates/versions if needed.

https://hwsw00.tistory.com/42 describes a later Android 2.3.4 head-unit APK extraction method, with screen tap/password techniques. It is not a method established for this Windows CE unit.

A Korean firsthand older Mohave account on kurapa.com described related button sequences reaching Windows CE and also destructive repair/deletion steps. Those deletion instructions were NOT applied and should not be imported into this investigation.

### Other Windows CE reverse-engineering leads

- https://4pda.to/forum/index.php?showtopic=344008 (Hyundai Mobis AVN-100xxD, OMAP3530 discussion; fetching sometimes returned 403).
- https://4pda.to/forum/index.php?showtopic=217910 (other Motrex/HAVN Windows CE units).

Other units mention DocFolder paths, Autostartup.exe, AVNRecovery.exe, install.a triggers, launcher substitution and watchdog restarts. These are research leads from other hardware, NOT validated procedures for this Azera. This car directly uses DiskA\Application in its log and photographs.

### CarPlay leads

- https://www.carlinkit.com/products_support/9240178.html (old manufacturer WinCE compatibility discussion; product-specific and not verified on Azera).
- https://reiaudio.com.br/projeto-apple-carplay-e-android-auto-em-central-multimidia-original-antiga/ (firsthand WinCE retrofit work on other units; explicitly excludes Azera; reported audio/performance limitations).

Do not recommend buying a generic USB CarPlay adapter as though this unit already supports it. Android APK dongles and adapters requiring existing wired CarPlay are different product categories. Having ARM/Windows CE and a USB socket does not establish driver, decoding, audio or protocol compatibility.

## Immediate next work for Codex

1. Ask for the actual USB backup if it is not attached. The owner was instructed to copy the USB to a computer folder named Azera-original-backup, preserve both copies, ZIP Application + Shared + Model, and include DiskA3_backup/ApplicationData_backup if available. The large map data can be omitted from the initial upload.
2. Confirm exactly which extra folders were copied and their original paths. List file counts/sizes and record copy errors. Do not claim a full firmware dump.
3. Work on a separate analysis copy. Hash original supplied files and retain directory structure. If necessary, use an external local workspace for files too large for the chat attachment limit.
4. Inspect file types, PE/ARM headers, imports, exports, resources, version information, readable ASCII/UTF-16 strings and configuration files. Start with UComH_New.EXE, systemCfg, Model, Shared, and relevant binaries under AV/NAVI/BT.
5. Look for updater/recovery filenames and paths, accepted package manifests, checksums/signatures, USB scanning behavior, startup/launcher behavior and CE API dependencies. Separate observed strings from proven reachable code paths.
6. Determine whether a harmless standalone CE program could run from DiskB without replacing the factory launcher. Do not introduce an autorun file or run foreign binaries before checking compatibility and what the program does.
7. Identify recovery limitations before proposing persistent modifications. File Explorer copies do not include a raw flash image, bootloader, partition metadata, registry hives in every configuration, Micom firmware, or necessarily the CE OS image.
8. For CarPlay, establish USB/audio/video/input support and a compatible client/adapter path before claiming feasibility. It may remain impractical despite desktop access.

There is no need to repeat general vehicle identification or send the owner back to Hyundai. The major progress is direct access to the Windows CE filesystem and a reported successful copy of the installed application files. Continue from those files.

## Suggested opening instruction for a new Codex session

> Read this context file and inspect the attached original head-unit backup. Continue the 2013 US Hyundai Azera Windows CE investigation. First inventory and analyze the backup offline, identify updater/startup mechanisms and assess nonpersistent software execution. Keep original files unchanged. Clearly separate evidence, inference, and unverified related-model procedures. Do not propose flashing or claim CarPlay works without a compatible package, hardware/software evidence, and a recovery plan.

## October 6, 2026: completed offline analysis and USB collector

The owner supplied `My Device` with DiskA, DiskA2, DiskA3 and Application Data folders. Offline inventory, hashing and ARM updater/launcher analysis are under `analysis`; read `analysis/USB-update-research.md` for the evidence and limits. The original backup remains unchanged. No verified complete firmware/bootloader dump or bootable replacement package was found. Windows/driver files and platform metadata remain missing.

At the owner's request, a native ARM Windows CE read-only collector was built and packaged at `usb-collector/AzeraCollector-USB.zip`. Extract its AzeraCollector folder to USB root and manually launch `\DiskB\AzeraCollector\AzeraCollector.exe` from the CE desktop. It gathers readable Windows and Program Files files, selected HKLM driver/startup/storage registry branches, OS and volume information, and optional Storage Manager metadata. All output goes to a fresh `\DiskB\Azera-platform-backup\RunXXXXXXXX` folder. It does not flash or install anything and must not be renamed install.exe.

Read `usb-collector/BUILD-NOTES.md` and the packaged README for implementation and limits. The actual ARM code passed six mocked-API emulator cases, including relocation, locked files, cancellation, existing output, a full USB, and refusal to launch from an internal drive. **It has not run on the physical head unit.** Continue by inspecting the resulting report and collected platform files, or the exact loader error if it cannot launch. Do not claim these file copies constitute a raw flash backup.

### Subsequent physical run: collector succeeded

The owner has now returned `Azera-platform-backup/Run00000001`. This supersedes the preceding untested status: the collector executed on the physical head unit, reporting Windows CE 6.0, 85 copied files, 189 failed opens, and no stop. DiskA2 map files were excluded. The report decoded to 1,096 registry values. Read `analysis/platform-backup-findings.md` for current evidence, limitations, and next steps.

The copied Windows/moviDisk.dll is the actual DSK1 storage driver; DiskA, DiskA3, and DiskA2 are its Part00/Part01/Part02 partitions. Static tracing ties updater IOCTL 0xBBD to the driver's stateful firmware read/write handler. A tagged address path strips 0xF0000000 whereas ordinary sectors gain 0x1FFFE, suggesting a roughly 64 MiB reserved firmware prefix that a future bounded dumper could read without the bulky maps. Request status, side effects and the lower read chain still need verification before such a dumper is built. No raw dump or firmware flash has happened. Startup registry identifies AVNSysInit.exe and AutoStartUp.exe, both among failed copies likely due to ROM-module storage. Console/cmd components and a Command Prompt shortcut exist; batch execution remains untested.

### Actionable reserved-prefix reader

Further tracing found standard disk-read command 2 routes directly to DoDiskRead, providing BOOL and SG_REQ.status without the vendor handler's shared cursor. A new tool is packaged at `usb-firmware/AzeraFirmwareRead-USB.zip`; see its README and `usb-firmware/BUILD-NOTES.md`. It gates on exact driver bytes, CE 6.0, USB free space, and a twice-read config probe at physical sector 0xBFF. GFCB is at config **offset 4**, and the 512-byte additive DWORD checksum must sum to zero. It reads only marked physical sectors 0..0x1FFFD, comparing two reads before saving each block. Full size is 67,107,840 bytes; map sectors are excluded by the traced translation/bounds. No vendor/write/format IOCTL is used.

The actual utility ARM code passed a full-prefix relocated emulator run and error cases; actual recovered driver dispatcher code passed read-success/failure routing tests with mocked low-level primitives. **This new raw reader has not run on hardware yet.** The owner should copy AzeraFirmwareRead to DiskB, launch AzeraFirmwareRead.exe manually and return Azera-firmware-backup, including probe/log/partial files if gates fail. Preserve all earlier backups. This remains a candidate firmware-area backup, not proof of complete recovery or readiness to flash.

### First firmware reader run: valid probe, exception, repaired v2

The owner returned Azera-firmware-backup/Run00000001 and reported a truncated exception dialog. Its config-sector.bin is a valid 512-byte sector with GFCB at offset 4 and zero DWORD checksum. It identifies image start 0x80001000, span 0x014F5814, entry 0x8000AADC. No prefix file exists; report.txt is only hex 3200, so the diagnostic record did not survive usefully.

The v1 ELF places buffer at unaligned address 0x2D20D, causing its next configuration word access at 0x2D211. A strict-alignment ARM-code regression test reproduces that defect immediately after saving the probe. Version 2 uses explicitly aligned disk buffers, immediate log flushing, write-through USB output and shorter dialogs. It passes full-prefix/error tests and a strict-alignment regression using the actual returned probe. The original image is preserved in analysis/samples/AzeraFirmwareRead-v1.exe. Deliverable for the next physical run: usb-firmware/AzeraFirmwareRead-v2-USB.zip. V2 hardware operation is still unverified. Original returned backups are preserved.

The owner's subsequent pre-retry audit produced **v3**, now the latest deliverable: usb-firmware/AzeraFirmwareRead-v3-USB.zip. It adds distinct buffer sentinels to catch partial/no-op transfers, SG_REQ invariant checks and explicit final flush/close failure handling. The current binary passed 17 ARM emulator scenarios, strict load/store alignment checking with the returned probe, and a GUI Stop callback test. Hardware operation of v3 remains unverified; retain original returned files and earlier packages.

### Successful v3 physical dump returned

The owner replaced Azera-firmware-backup with a successful v3 run. **This supersedes v3's untested hardware status:** report records completion, and firmware-prefix.bin has the exact 67,107,840 bytes. All 1,024 block CRCs and final CRC32 423A9E25 verified independently. SHA256 is 2ac7698fdcb0c4bc9dbcab8ac4d4037bf82545422e2ed1408ac56b27768a6355. The config probe matches prefix offset 0x17FE00 and the previous probe hash. The OS at 0x180000 spans 21,977,108 bytes; all three configuration word checksums match. No maps were copied.

Read **analysis/firmware/successful-dump-findings.md** and verified-manifest.json. analysis/inspect_firmware.py reproduces validation and derives original-os.nb0, original-config.bin, early-boot-region.bin and the boot logo. ROMHDR has 189 modules/75 files, base 0x84001000, end 0x854F6814, ARM 0x1C2. Boot config image start is 0x80001000 and entry 0x8000AADC. Preserve that address distinction in future image work.

ROM extraction is under analysis/firmware/os-extracted; raw reconstructed PEs are offline analysis artifacts, not ready-to-install binaries. 74 of 75 ordinary ROM files match the previous Windows backup exactly; live initobj.dat was zero bytes whereas ROM has its contents. Newly recovered modules include AutoStartUp.exe, AVNSysInit.exe, AVNRecovery.exe, cmd.exe, coredll.dll and the kernel.

The recovered COREDLL exports prove #1043 is memcmp; isolated ARM emulation confirms equal headers return zero. The supplied Gen20 factory updater's previously suspicious equal-header rejection is therefore a real issue in the traced path, not an unresolved export-name guess. Do not use it as an assumed reliable unmodified flasher. AVNRecovery delegates to install.exe with /emergency and Explorer fallback; full path-selection/side effects and USB installer contract still need tracing. A valid OS backup is now available; complete recovery and a homebrew flash package are not yet established. Original returned files remain unmodified.


### First reversible USB application proof prepared

Owner chose "Prove a reversible USB update works first." New offline OEM startup tracing is documented in analysis/firmware/oem-startup-and-proof.md. Startup protects Part00/DiskA and Part02/DiskA2, excluding Part01/DiskA3; no protection bypass is needed or included for the proof. AVNRecovery sends MIM1 factory-mode bytes E0 01 64, so it is not a harmless launch probe. UCom .up promotion deletes the current EXE without a backup in the traced helper. The seven-byte install.nfo contract and complete normal OEM updater handshake remain unresolved.

Prepared usb-update-proof/AzeraUsbProof-USB.zip: manually launch AzeraUsbProof.exe from DiskB, YES installs an embedded message-only ARM app into a newly created DiskA3/AzeraHomebrewProof folder, NO uninstalls only the byte-identical proof. No overwrite, OEM replacement, raw flash, startup/registry/partition changes or map-drive access. Fresh USB logs and read-back verification; error cleanup confined to newly created proof files. Actual native code passed the ARM emulator/error/alignment/write-confinement scenarios; all imported APIs exist in recovered COREDLL. **Not physically tested yet.** Owner must install, restart normally, launch DiskA3/AzeraHomebrewProof/Proof.exe, then uninstall and return root USB Azera-proof-log-*.txt files. This is a reversible persistent application installation proof, not an OS flash or OEM update-screen proof. Original backups remain unchanged.


### Actual Hyundai menu integration candidate v1

New explicit active goal: "work until you can find a way to get an app showing on the actual hyundai menus". Desktop proof is not that goal. Discovered ORIGINAL HGAMedia.exe optional hook: loads DiskA3/Isv/MatMessage.dll at analysis VA 0x119E0, resolves MatM_WndProc, calls it with standard MSG pointer before unconditional hmiDispatchMessage. hmiGetMessage maps GetMessageW; dispatch maps TranslateMessage/DispatchMessageW. osapi.dll exports osGetMainFrameWnd, giving the OEM AV frame. See analysis/firmware/hyundai-menu-extension.md.

Built usb-menu-app/AzeraMenuApp-v1-USB.zip with native installer and optional ARM CE plugin exporting exact MatM_WndProc. Plugin adds Homebrew native child button inside existing AV frame, bottom right (140x44); tapping opens custom app window with Return to Hyundai. No OEM bytes replaced, config/registry/protection/controller changes, firmware flash or maps touched. DLL runtime writes only optional fresh USB logs. Installer uses NEW DiskA3/Isv only, CREATE_NEW and entire byte read-back, exact-file uninstall; refuses existing directory and foreign/changed files. Loaded-DLL removal may require existing desktop boot method with media app not running.

10 plugin emulator cases passed, including original OEM ARM loader/callback/dispatch calling actual candidate machine code, GUI paint/tap/open/close/reopen, two relocation bases and strict alignment. 23 installer cases passed; imports verified against actual recovered COREDLL exports. **Not physically tested:** button visibility, overlap, touch handling and rollback on unit need confirmation. Goal remains active; this turn made evidence/build progress. User should install via DiskB/AzeraMenuApp/AzeraMenuInstall.exe YES, restart normally into Hyundai radio/media UI with USB present, tap Homebrew/Return, return Azera-menu-install-*.txt and Azera-menu-runtime-*.txt plus photos/observations. NO then YES uninstalls exact plugin; restart afterward. Do not mark goal complete from emulator tests alone.


### Menu plugin v2: parent-window audit

Continuation revalidated workspace: no returned menu runtime logs/photos yet. Prior goal turn was progress (built v1 from real OEM hook). Audit found the OEM frame getter may be unset: the only direct hmi import-thunk call is its public hmiSetMainFrameWnd wrapper, which HGAMedia does not import; dynamic callers remain possible. V2 corrects reliance on that getter with visible, sufficiently sized, same-process queued-HWND ancestor selection, bounded to 16 parents. It does not touch MSG or foreign processes.

Latest deliverable usb-menu-app/AzeraMenuApp-v2-USB.zip. 17 plugin +23 installer ARM cases passed, including absent getter/module/export, child-to-frame traversal, hidden windows, foreign ancestor rejection, cycles, and original OEM dispatch/GUI callbacks. V1 ZIP retained; if already installed it must be removed using its own installer before v2 (fresh-folder/exact-file policy). The goal remains active: actual Hyundai-screen rendering/touch result still unverified. This turn is progress, not a blocked audit turn.

### Physical Homebrew button confirmed; desktop development workbench

Owner returned menu install/runtime logs and confirms Homebrew appears at bottom right of the agreement screen after a car restart, nowhere else. Logs are preserved under analysis/device-results. Button creation is physically supported; app-window opening and radio/media integration are not yet verified. The owner now wants desktop firmware/menu navigation and homebrew development previews.

Built desktop-emulator/Start-Azera-Workbench.bat: local browser resource explorer, graphical app-project editor, ARM CE DLL compiler and actual ARM callback emulator with simulated CE APIs. 188 original GCF shots and 1792 images decoded; 106 navigation layouts are recoverable, 82 root-only templates are runtime-created. OEM transitions and localization bindings remain unresolved. Radio/BT menus are not fully emulated. Existing/native sample app callbacks and rebuild-while-running pass; see desktop-emulator/validation.json and README. Native output is development-only, not an installation package. Original backups, maps and USB packages remain unchanged. Shared offline PE loader now releases file mappings to allow Windows rebuilds.

Full-machine CERF stock OMAP3530 EVM attempt parsed original OS then failed at PA 0x8FF00000. Recovered exact Azera OEMAddressTable at ROM offset 0x9B7C proves 256 MiB contiguous RAM, unlike stock EVM split banks. A conditional mapping port is being built in analysis/emulator-tools/cerf-source, with networking omitted for this offline experiment. Read analysis/firmware/desktop-emulation-findings.md and latest build/boot logs before claiming any successful firmware boot.

User proposed Jev by TypeSafe. Documentation reviewed: useful optional text classification/candidate selection; no image input or code/free-text generation. It does not replace binary/numeric validation or hardware emulation. API key supplied in chat has not been used/stored; do not reproduce it in logs, documentation or generated app code.

Latest full-machine result: experimental offline CERF build succeeded and executes the unchanged original Hyundai Windows CE kernel past its banner and Micom thread startup. Boot fails during moviDisk/MMC card initialization, then CERF rejects an SDMA halfword write at PA 0x48056164. No CE desktop or OEM menus yet. Evidence is analysis/emulator-tools/azera-ported-boot.log and azera-ported-boot-result.json. MMC card backing/responses and SDMA access behavior remain required; do not describe this as a complete firmware emulator.

### 2026-10-06: Jev review, readable names and additional boot progress

The owner authorized Jev use. source/jev_review.py submitted only screen identifiers,
candidate categories and selected boot events to api.typesafe.ai. All 188 screen
reviews succeeded (jev-1.13.0); request/response evidence is under
analysis/firmware/jev-review and the offline cache is desktop-emulator/web/data/jev-review.json.
The key was used transiently and was not persisted in files or browser code.

Display names now expand recovered IDs (for example IDC_SHOT_VERINFO becomes
Version information). Numbered/unknown screens retain distinguishing IDs/numbers;
these are descriptive names, not proof of exact OEM runtime titles. Jev classifications
are kept in collapsed naming evidence. Internal IDs and compiler symbols are unchanged.
Six ARM application/resource validation cases passed.

The offline CERF port now supports SDMA halfword accesses, MMC reset and no-card
command completion/timeouts, stride-2 external UARTs, GPTIMER4, and two four-word
DSP mailbox queues. Latest test: python analysis/emulator-tools/test_azera_boot.py
--tag fifo-ga --guest-additions --application. It runs for the configured 40 seconds
without a CERF fatal MMIO error, but moviDisk still has a null-pointer abort after
card initialization fails, gyro I2C writes time out, and no DSP peer is modeled.
No CE desktop or Hyundai menus appeared. Original ROM SHA256 remains
3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c.
Evidence: analysis/emulator-tools/azera-fifo-ga-boot.log and result JSON.
Guest application files are copied only from My Device/DiskA into virtual-DiskA;
DiskA2 maps and all original backups are unchanged.

### Active full-firmware goal: device initialization progress (2026-10-06)

Objective remains reaching actual Hyundai menus. Previous turn was progress (labels,
Jev cached review, boot state improvements); this continuation also made progress.
The 120-second long-fifo test proved the unchanged boot stayed before graphics.
Fixed missing address-phase NACK and interrupt wiring on the empty I2C2/3 buses:
the gyro driver now fails immediately instead of repeatedly waiting 5 seconds.
Added IVA DPLL lock status (mode 7 locked; stop/bypass unlocked); this removes
an infinite poll in dsp_bridge.dll at RVA 0x25745C. Added only the two DSP memory
windows explicitly initialized by that driver, PA 0x5C7F8000/0x8000 and
0x5CF04000/0xC000. The actual embedded DSP image is now copied into guest memory.
Added MPU-facing IVA MMU initialization/reset and eight-entry CAM/RAM TLB at
PA 0x5D000000, without any DSP execution engine or fabricated DSP acknowledgement.

Latest test is azera-iva-mmu-boot.log/result.json. It programs six TLB entries,
reaches the shared DSP boot handshake (request ABCD5678, response 00000000),
retries three times, logs DSP alive timeout, then continues to another device.
It fails at PA 0x20000018, PC C08A23D4: ISP1582Function.dll USB function controller.
Recovered driver uses byte accesses on a stride-2 register bus at PA 0x20000000.
Next action: model disconnected ISP1582 initialization registers (Mode 0x0C,
Interrupt 0x18 W1C, Chip ID 0x70 value 0x158230), using NXP ISP1582 datasheet.
No USB host peer is attached; do not fabricate USB traffic. DSP peer and MMC
backing remain incomplete, but DSP failure no longer holds up all device startup.
Full GUI/menu completion remains unproven; no screenshot was produced.

Read-only DSP diagnostic hooks are in omap3530_mcspi1.cpp at observed image base
D1B20000; code validation uses data-TLB-only PeekGuestVa so initial function-entry
hooks may log unreadable code even though they execute. Mailbox TX and boot
handshake hooks validate and log correctly after data mappings exist.
Test helper now supports --seconds 1..600, detects own-process fatal state and
rejects stale screenshots by timestamp. All new host builds pass. Original ROM
hash unchanged and DiskA2 map disk still excluded. Latest source is built at
analysis/emulator-tools/cerf-source/build/Release/Win32/cerf.exe.


### Exact firmware names in workbench (2026-10-06)

Owner requested replacing Jev suggestions with actual names without affecting coding/compilation. Screen list, heading and runtime placeholders now use exact recovered resource names, falling back to GUID/ID for unnamed resources. Removed Jev review loading/display from workbench; cached analysis retained offline. Naming evidence shows original resource name, ID and GUID. No catalog, firmware, project IDs, native compiler code or USB files changed. Runtime localized title bindings remain unresolved.


### 2026-10-06: USB initialization fixed; original CE desktop reached

Previous naming turn made display changes; this goal continuation advances full firmware boot.
A disconnected ISP1582 register model at PA 0x20000000 now supports the recovered
byte/stride-2 reset, scratch, chip ID and endpoint initialization sequence. The apparent
Sleep(1) stall was another scheduled thread: musbotg.dll at C0893B2C polled MUSB
EP0 CSR0 FLUSHFIFO (0x100) indefinitely because byte writes retained that command.
Added completion of an empty EP0 FIFO flush across word/half/byte writes, confined
to the Azera build. Removed upstream's all-zero halfword CSR shortcut for Azera;
no USB device replies or fake packet success are generated. Timer/IRQ and USB PC
traces established this path, and azera-musb-flush-boot.log proves the sleep returns,
ISP scratch check succeeds and GWES starts.

The first GWES failure was the display helper reading body size zero. Official
CERF 6.7 guest binaries (release commit 90987af) use body PA F0010000, framebuffer
F0100000 and DMA F2100000; newer host source had moved those windows. A diagnostic
staged-stub patch proved body loading then failed at DMA. That experiment was removed;
final host address-map constants match the unmodified 6.7 guest ABI in CERF_AZERA_OAT.
New host-only NIC/autorun pages moved to F0030000/F0031000 to avoid the body region.
Official old guest header retained as analysis/emulator-tools/cerf-6.7/guest-address-map-90987af.h.

azera-guest-abi67-boot-result.json confirms no fatal, fresh screenshot, original ROM
SHA256 3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c.
azera-guest-abi67-screen.png visibly shows the real Windows Embedded CE 6.0 desktop
at 800x480. Guest display and shared-folder AFS initialize; virtual DiskA mounts.
OEM startup logs AVNRecovery copy errors 3/2 and runs Explorer. OEM menus not reached.
The legacy guest predates the host autorun page: host now sends configured application
paths using its existing guest Task Manager RUN protocol after 10 guest seconds.
Next test launches the original HGAMedia.exe through the real CE process loader.
Map disk DiskA2, original backups and physical installation remain untouched.


### OEM media and controller launch tests; animated app preview (2026-10-06)

The full-firmware goal remains active; this turn is progress, not a blocked turn.
Legacy host autorun successfully uses the official 6.7 guest task-manager RUN
protocol. azera-oem-media-launch-boot.log logs HGAMedia Program started and
HGAMedia Create complete, but also UComH not found; its fresh screenshot still
shows the CE desktop. azera-oem-controller-launch-boot-result.json confirms
UComH_New.exe launch success with no fatal; its fresh screenshot still shows
CE desktop. The controller path produced no useful startup diagnostics. Do not
claim OEM menu completion from CreateProcess success. Next useful action: collect
real guest process/window snapshots, then trace UComH startup/activation and
missing controller handshake. test_azera_boot.py --startup controller selects the
original DiskA/application/UComH_New.exe; default media selects AV/HGAMedia.exe.
No fabricated OEM messages, registry boot-mode edits or physical flashing added.

Owner requested parallel animated homebrew UI based on uiinspiration/Capture.PNG.
Worker completed desktop-emulator/web/homebrew.html at local :8765/homebrew.html,
separate native/animated/MatMessage.dll and source/animated/scene.c. Actual ARM
callbacks implement timer animation, GDI drawing and highlight-only touch selection;
browser renders/interpolates native frames and approximates fonts. Rounded menus,
cyan glow, drifting clouds, bouncing/scaling RADIO letters. AM/FM/SAT/MEDIA/SETUP
have no functional actions. verify_animated.py covers 200 frames, GDI lifetime,
inert selections and close/reopen; existing verify.py also passes. Browser controls
verified and screenshot animated-homebrew-preview.png captured. This is a separate
development DLL, not a car install package. Worker restarted local server session9729.


### Controller startup traced; real UART transmit IRQ repaired (2026-10-06)

Full firmware emulation remains active; this is a progress turn. The previous
process-controller run completed normally at its configured deadline: UComH_New
had three threads and no window. Read-only instruction-validated PC traces now
identify WinMain, configuration loading, controller state entry and MIM_Write.
They show successful systemCfg.xml parsing, then a stall at AN_SYS_ALIVE send.
Original omap2430_micommgr_cdp.dll MIM_Write is C0934E70; the driver frames the
3-byte command into 6 UART bytes, then waits for its TX-done event. Its live UART
register VA D04C0000 maps to physical 4806A000. Recovered MicomMgr registry assigns
IRQ72. The prior OMAP UART model always returned IIR=no pending interrupt.

Azera-only UART1 now models enabled PIO transmitter-empty IRQ72: enabling THR IRQ
or completing an immediate TX arms it; reading its IIR clears the source. No
Micom response/ACK or OEM application message is fabricated. Other UARTs and
non-Azera builds retain prior behavior. TX timing remains instantaneous and
RX/Micom peer communication is still absent. New IRQ state is saved/restored.

azera-micom-tx-irq-boot.log proves the real MIM_Write returns, the controller
initializer returns, RegisterClass/window creation succeeds, and UComH enters
its message loop. Guest window enumeration now reports hidden UComH hwnd70022EE0,
pid05350002. No visible Hyundai menu yet. Controller-only 50-second run has no
fatal and a fresh screenshot. test_azera_boot.py --startup hyundai now requests
both original UComH_New and HGAMedia through the existing real CE process loader.
The original ROM SHA256 stays 3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c;
map disk DiskA2, physical device, USB packages and original backups untouched.


Combined startup result: azera-hyundai-with-controller-boot.log confirms both
real CE loader requests succeeded, UComH has 3 threads and HGAMedia 17. Unlike
prior media-only runs, no UComH-not-found error occurs. Enumeration shows hidden
UComH, BASE, MemoryWnd, IDC_SHOT_BLACKCURTAIN/BLACKBOX/HMIPOPMESSAGE,
HMIMessage, HMIVolume and IDC_SHOT_CHMICLOCKOSD. Screenshot still CE desktop;
therefore OEM menus remain unproven. Actual controller forwards its initial
system protocol to media (E0/31 state11 and E0/12 data0) without host injection.
The controller's HandleNaviShowAgree path follows a navigation-ready notification;
next test adds original HMA2Navi via --startup navigation. That uses only the
virtual DiskA share; absent DiskA2 is not mounted or read. A later startup model
will need the board/Micom state that selects a visible mode, based on evidence.


Navigation-inclusive run completed: azera-hyundai-navigation-boot-result.json
reports the 55-second configured timeout, no fatal, fresh screenshot, unchanged
ROM hash. Actual original HMA2Navi logs NAVI app start at t29.10s; process snapshot
shows two threads. It has no enumerated window at t41.56s. Screenshot inspected:
still CE desktop. UComH and HGAMedia windows remain hidden. Static disassembly of
original HMA2Navi saved in analysis/HMA2Navi.exe.arm.txt/.refs.json for the next
startup trace (PE entry D0384, NAVI app start literal at129F0). Next action: trace
navigation initialization after that startup log and controller display-mode
prerequisites, then model required UART/Micom boot state from recovered protocol
rather than force-showing resource screens. This turn is concrete progress; goal
is still active, not blocked and not complete. All child processes from bounded
firmware tests have terminated normally at their configured deadlines.


### Navigation initialization narrowed to a CE scheduling call (2026-10-06)

This continuation is progress: instruction-validated read-only traces now cover
HMA2Navi startup. navigation-init-trace (65s) proves ewclass.dll loads,
InitShotList completes, and NaviCfg.inf parses. navigation-config-init (55s)
proves Model.bin reads/model HG recognized, language initialization falls back to
English, then the last startup boundary is 125DC. navigation-priority (50s)
locates the exact call: 125F0 -> CF6E4 -> original COREDLL SetThreadPriority,
handle41 (main/current pseudo handle), priority4. Its import resolves40028C1C.
navigation-priority-call (50s) proves the real CE helper returns to40028C38 then
enters kernel trap F101FBF0; it has not reached40028C54 or Navi125F4 at timeout.
Other original threads successfully use this same priority wrapper. Do not patch
out the API or claim it is the root cause: it may deschedule the navigation thread
while higher-priority initialization still runs.

Periodic CPU samples after navigation enters the call often occur in kernel
840511E8/840512xx/840518xx byte/nibble decompression loops, later C00728E0.
A longer navigation-long-startup 180s bounded boot is being observed to determine
whether initialization eventually yields. No restart due to an observation timeout.
All shorter runs completed at configured deadlines, no fatal, unchanged original
ROM SHA256, fresh screenshots still CE desktop. No menus proved yet. New traces
are read-only and compiled only in the Azera port. Map paths appear in the original
NaviCfg.inf, but DiskA2 remains absent/unmounted; no bulky map files read.


Long-run/comparison outcome: navigation-long-startup completed 180 wall seconds,
no fatal and fresh CE desktop screenshot; navigation never returned from its
priority4 call while media ran periodic requests. navigation-first launches
UComH -> HMA2Navi -> HGAMedia via real CE loader. This makes the priority call
return and reaches InitNaviMngr, InitHcs, and InitNavi_Step1. HMA2Navi now has
7 threads. Map initialization then repeatedly returns -1015, no Navi window.
Startup ordering is a demonstrated dependency, not a fixed kernel API defect.

Owner asked whether excluding DiskA2 breaks navigation. Read-only map-path trace
provides direct proof: navigation-map-path logs validation of
/DiskA2/MAP/MAPDATA/NA_LE.hafp at1ED948, FindFirstFileW returnsFFFFFFFF at1EDA08,
and1EDA20 has r4=FFFFFC09 (-1015). Static1ED948 converts the ASCII filename to
UTF16 and FindFirstFileW failure sets that exact error. It is thus a missing map
file, not a conjectured DSP error. Navigation retries rather than completing its
normal UI startup. DiskA2 was not read or mounted. Asked owner whether existing
DiskA2 may be exposed read-only without copying, or should stay excluded; previous
request to avoid bulky maps is preserved pending reply. This preference is relevant
to actual full OEM navigation initialization; do not replace maps with fabricated
success responses. Full-firmware goal remains active, visible menus unverified.


### 2026-10-06: read-only DiskA2 authorization and host mapping
Owner explicitly authorized existing DiskA2 read-only in the emulator, with no
map copying. Host folder-share resolver now maps virtual
DiskA/__maps_DiskA2 directly to My Device/DiskA2 and rejects all path mutations
(create, writable open, mkdir/rmdir, rename source/destination, delete, attributes).
Read handles use GENERIC_READ, so host WriteFile and SetEndOfFile cannot alter them.
External tree reparse points are rejected. Only disposable virtual-DiskA NaviCfg.inf
has DiskA2 paths aliased; original config/maps and ROM are unchanged.
Bounded boot helper gains --readonly-maps. Production path resolver compiled in
host fixture harness: direct read, write/EOF rejection, alias mutation, normalized
case/path handling, traversal bounds passed (test_readonly_map_policy.py).
Inventory: existing DiskA2 has 56 files totaling 3,927,622,057 bytes. Main map path
NA_LE.hafp is absent; NA_LE.hafp01=728292936 bytes, hafp02=795965232 bytes,
hafp03=0 bytes. Both numbered files begin independent zlib blocks; do not assume
simple concatenation or invent missing map headers. NA_LE.haftlt also absent.
Full host rebuild/firmware retry is pending at this entry; no OEM menus claimed.


Read-only DiskA2 boot results: full host build passed. Baseline
azera-navigation-readonly-maps ran60s, normal configured exit124, nofatal,
fresh screenshot inspected: CEdesktop, OEMwindows stillhidden. Actual
FindFirstFileW maps to original My Device/DiskA2/MAP/MAPDATA/NA_LE.hafp,
host attrsFFFFFFFF and OEM -1015 persist because that file is absent.
Diagnostic-only virtualconfig primary NA_LE.hafp01 ran50s, nofatal. Original
FindFirstFileW returns a valid handle; subsequent host opens reach actual numbered
file (attrs20). Initialize_MI_1 now reports error(-1), with same desktop screenshot.
Static1E5000 reads first32bytes through direct ReadFile wrapper1EF7E0 and requires
an ASCII version string of20or23characters; numbered files start binary04/00,
so they are not valid direct primary-map substitutes. No header fabrication,
concatenation or original renaming attempted. Diagnostic cfg was restored to
original NA_LE.hafp name under readonly alias after test. Boot helper now restores
that name after optional --map-primary diagnostic as well.
map-backup-integrity.json lists missing configured primary NA_LE.hafp and
NA_LE.haftlt, available region/traffic/index and numbered parts. Goal remains
active: genuine visible OEM menus not yet reached. Missing primary map is the
next confirmed navigation dependency; MCU/DSP hardware states also remain open.
Policy fixture additionally proves read/write junction bypass rejected.


### Targeted primary map collector requested by owner
Owner asked for another program to specifically grab NA_LE.hafp. Completed
usb-map-collector/AzeraMapGrab-USB.zip: manual ARM CE executable AzeraMapGrab.exe.
Reads only exact DiskA2/MAP/MAPDATA/NA_LE.hafp; metadata-only bounded listing
of numbered maps, no bulk data copying. Writes only new numbered DiskB
Azera-map-backup runs, with full error report, cancellable aligned64KiB stream,
free-space preflight, source size checks and USB readback CRC32 verification.
Partial output is promoted to NA_LE.hafp only after verification. No original
changes, installer, registry writes or storage IOCTL.20actualARM Unicorn cases
passed; all28imports+optionalspaceAPIverifiedoriginalCOREDLLexports. Package
contents/testzip/hash verified. Physical run pending owner. Emulator goal remains
active; visible Hyundai menus are still unproved. Ask owner to bring back the
whole Azera-map-backup folder even if source missing/locked.


### Native animated app and newly returned primary map
Owner requested deleting standalone HTML and building/testing actual Azera app.
Removed desktop-emulator/web/homebrew.html, homebrew.css, homebrew.js and their
link/API routes. Workbench restarted with its original Scripts/python.exe runtime;
root/status200, deleted-page/routes404 verified. Other resource/project tools kept.
Native scene now shared by standalone ARM CE AzeraSkyMenu.exe and MatMessage.dll;
new USB package usb-sky-menu/AzeraSkyMenu-USB.zip, original usb-menu-app unchanged.
Touch Close/Return added, all five reference buttons still only select highlights.
Real original CE firmware under CERF visibly runs and animates native standalone.
Initial real rendering showed black sky-band pen edges and taskbar overlap; fixed
using native FillRect and topmost standalone window. Fresh native-sky-fillrect PNG
inspected: clean800x480sky,cyanFMhighlight,RADIO/clouds and fullyvisibleClose.
Native CE selftest (same EXE renamed AzeraSkyMenuTest.exe ONLY in virtual DiskA)
posts touches through actual CE message queue: all5highlightPASS,animationPASS,
close/GDIcleanupPASS and final RESULTPASS in native-sky-ce-interactions-fixed log.
Initial selftest filename guard length19 was incorrect; corrected20 and reran.
Do not count the first inactive diagnostic as passing. Native msgloop Unicorn
106paintframecases at2bases and class/window/timer failurecases pass. DLL200timer
callback tests pass; installer23cases plus originalv1preservation both choices pass.
Native package byte checks/testzip verified. New installer refuses existingv1;
README says remove old plugin with ORIGINAL matching installer before new install.
Start-Native-Preview.bat provides up to10minrealCEpreview. Nothing installed oncar.

Owner then returned Azera-map-backup/Run00000001. Actual successful physical
collector result: NA_LE.hafp806759196bytes, CRC32 4B541A58 matches device readback
report and host streamingCRC, SHA256545ca31af0ce59ccfe046f59c399547c26664ae7f65134255b0d2ffd8c8940fe.
Header FORMAT_VERSION_03.01.02, DATA_VERSION_2012.04.13.22 (matches expected
primary format0x30102 in static navi init). Device inventory also shows
NA_LE.hafp03 size0x23D61260=601231968bytes, whereas original desktopcopy is empty;
additionalpartmaymatterlater, not yet requested/collected. No assumption it blocks
startup. Added typed azera_readonly_map_primary config override to host share:
only exact virtual MAP/MAPDATA/NA_LE.hafp resolves to new backupfile; all other
maps remain existing DiskA2readonly. No bulkcopy/junction/originalwrite. Resolver
fixture tests now include overlay read resolution and mutationdenial; passed.
Full host rebuild running session91591 at entry; do not launch oldhostbeforebuild
finishes. Next test navigation-first --readonly-maps with primary override.
Original Hyundai menu goal remains active, no visible original OEM menus proved.


### Verified primary map accepted by native navigation (2026-10-06)
The new CERF build completed successfully. navigation-primary-restored boots the
unchanged ROM and original controller/navigation/media binaries with maps exposed
read-only. Primary version validation returns zero at 0x1DE5A0; map initialization
returns zero at 0x1DE64C. InitNavi_Step1, CreateMapDisplay, LoadLanguage and
SHOT_MAP/SHOT_OSD/SHOT_LEVEL/SHOT_RUT_115/SHOT_OSD_2 follow. Missing haftlt lookup
continues rather than stopping this startup. All OEM windows remain hidden;
the fresh screenshot shows the CE desktop. No crash was reported in the bounded
75-second run (host exit124 is the configured deadline).
Static main code at 0x12B20 logs 'navi app end ... 1' BEFORE entering its
hmiGetMessage/hmiDispatchMessage loop at 0x12B44 onwards: this log is not process
termination. Navigation remains alive with eight threads. A null destination
window is logged by the interprocess send routine at 0x971F0 after startup;
its causal role in hidden windows is not yet established. Media-first comparison
is being tested separately. No OEM success messages or forced visible windows
were injected. Original Hyundai menus remain unverified.

The navigation-media-first-restored comparison also completed its75-second
deadline with no fatal report and a fresh CE-desktop screenshot. Starting media
first reproduces navigation's earlier suspension around its priority API, before
map initialization (two Navi threads, no InitNavi_Step1). Returning the primary
map does not resolve that separate startup-order dependency. Navigation-first
is still the most advanced verified sequence. Both test reports/logs/screens
are saved in analysis/emulator-tools. No further car collection is required on
the basis of these two tests alone.

### Experimental Micom peer and native radio visibility (2026-10-06)
Added an explicitly enabled host UART1 peer (`--micom-preview`) with original
driver framing, XOR checksums and ACKs. Boot/accessory/power/display messages are
simulated parked-car states inferred from original UComH/LibSystem handlers;
they are not captured vehicle responses. The ROM and OEM applications remain
unchanged. The launcher clears the environment flag unless explicitly requested.
The production-header protocol fixture passes fragmented frames, bad checksums,
control frames, duplicate power prevention and bounded buffering checks.

The original controller now receives real UART bytes, acknowledges them and
launches HGAMedia/DrFish/navigation itself. Radio factory creation and Init return
success; multimedia selection E0:1B:03 reaches the real hmiShowShot call.
radio-window-layout uses a read-only native window probe: IDC_SHOT_HMIRADIO is
visible, style 94000000, rectangle (0,0)-(800,480). Its taskbar entry appears, but
the saved framebuffer still shows the CE desktop. This is not yet a visible OEM
screen or a working menu emulator. A later display mode 00 also occurs.
The probe's later enumeration may block on cross-process GetWindowTextW; the
first pass completed and the overall boot test ended at its configured deadline.
Next investigation: original HMI/osapi painting and compatibility with the
replacement guest display driver. Original osapi exports and coredll ordinal
names resolved statically in analysis/osapi.dll.named.arm.txt.

`graphics-library-addresses` confirms loaded HMI base 413E0000, osapi base
41400000. `native-paint-trace` proves original HMI processes WM_PAINT for radio
and osBeginPaint returns HDC 0014024D. Off-screen mode is disabled (global
41405138 fields zero); no evidence yet that custom display escapes or DSS
overlays cause this particular blank rendering. A later screenshot has
IDC_SHOT_BLACKBOX on the taskbar. New read-only hooks trace radio's actual
OnPaint (5C56C), model renderer (8F73C) and FillRect return (8F7C8) with
two-word original instruction fingerprints. Host builds and map policy/protocol
fixtures passed. `radio-paint-model` is the next bounded cold-boot test.

`radio-paint-model` at t17.79 confirms the real radio model renderer is called:
model00161580, DC0014024D, size800x480, enabled1, valid background brushes
00060236/0006023F, 5/13/15 UI element groups. Original FillRect returns1 at
8F7C8. It paints using a compatible DC/bitmap when model+34=1 and later
BitBlt at8FB6C to destination DC. Next narrow investigation: bitmap allocation
and BitBlt in the replacement CE GDI driver, versus drawing-context clipping.
Do not attribute the blank pixels to missing map/assets based on these results.

### First original Hyundai radio screen visibly verified (2026-10-06)
radio-image-call-trace shows all drawing groups progress and final screen BitBlt
returns1 at35.72 wall seconds; the first paint takes roughly18 seconds. Original
navigation startup later sends display1B00 and hides AV. The earlier10-second
snapshot interval missed the brief finished frame. Added opt-in --capture-frames
to test_azera_boot.py and CERF_AZERA_CAPTURE_FRAMES to the screenshot reporter:
original framebuffer capture every500ms, default unchanged at10seconds. Unique
timestamped directories prevent stale-frame attribution. No renderer change or
forced window visibility was needed.

radio-fast-capture (55s, controller/readonlymaps/simulatedMicom) captured the
genuine radio screen in frames52..57; frame54 was visually inspected. Saved a
byte-identical copy at desktop-emulator/azera-original-radio-screen.png and
original-radio-validation.json. It has OEM blue radio UI, presets, tuning scale,
Auto Store/Scan/Sound buttons and original CE taskbar. Several tuner-related
labels are blank because hardware state has not been modeled. Fresh screenshots
after navigation starts show desktop again. This proves one original screen,
not a stable/navigable whole-firmware emulator. The user's full goal stays active.
Next: keep OEM radio accessible through simulated mode selection, verify native
touch interaction, then solve navigation startup order/visibility for other menus.
The CERF blit descriptor was compared with upstream90987af and has matching layout;
no ABI mismatch found. Tests completed, no live CERF test handle remains.

### Native touchscreen and live browser previews (2026-10-06)
The radio-sound-input boot test restores original Radio via UART E0:1B:03,
then sends real emulated touchscreen down/up at (702,426). The original
HGAMedia Sound screen opens and was visually verified, including balance,
Bass/Mid/Treb, Auto Volume Control and Touch Screen Beep. Saved framebuffer
at desktop-emulator/azera-original-sound-screen.png with validation JSON.
No OEM binary patch or forced window visibility is used.

CERF_AZERA_CONTROL_FILE enables a bounded sequence-numbered mailbox for
RADIO/NAVI display selection and PENDOWN/PENUP. Touch input uses the existing
Guest Additions PointerInput and works independently of simulated Micom.
Interactive screenshots refresh every100ms and replace PNGs atomically.
Server routes /api/firmware/* expose exclusive native preview modes; browser
/firmware.html?mode=homebrew streams actual CE app frames and forwards taps.
Homebrew mode boots AzeraSkyMenu.exe without mounting maps or simulating the
car controller. Firmware mode uses read-only maps and simulated parked-car
hardware. Both share one emulator checkout and cannot run simultaneously.
Navigation/all other OEM menus remain incomplete; original ROM unchanged.

Native homebrew live-preview API validation passed: the real compiled ARM app
opened at800x480, fresh frames differed with animation, emulated taps selected
AM and SETUP, then FM was restored. PEN down/up sequences1..6 acknowledged.
Screens visually verified; evidence desktop-emulator/native-homebrew-preview-validation.json
and native-homebrew-{am,setup,preview}-screen.png. Browser refresh now100ms.
Preview left running for user at /firmware.html?mode=homebrew. It stops after
its ten-minute run limit; Stop/Start reopens. Physical-car animation timing and
launcher integration remain unverified. No car installation performed.

### Caution screen and definitive traffic lookup failure (2026-10-06)
Navigation-first-micom-display completed 110 seconds and displayed actual OEM
Caution/Agree, saved as desktop-emulator/azera-original-caution-screen.png with
validation JSON. This sequence ran two Media copies: the controller launches
Media on handshake, and the autorun list also explicitly launched Media. Added
navigation-controller mode: starts Navi first, then the controller, which launches
Media itself once.

Navigation-controller-agree completed 130 seconds. It initialized the primary map
and created shots, then exited initialization: missing NA_LE.haftlt produces
FFFFFC09 (-1015), carried in r4 at 12648 immediately after InitNavi_Step1. The
original 1265C..1267C error branch returns before InitMap/Step2/Step3 and logs
hide map and navi app end ... 1. The earlier claim that missing haftlt was not
proved a blocker is superseded by this trace and static branch evidence.
Navi UART selection reaches original Caution display 10. Agree down/up input
was acknowledged, but an actual map view is still not proved. Do not fabricate
success or patch out map checks.

Prepared usb-navigation-map-collector/AzeraNavMapGrab-USB.zip, an exact-file
utility for reading NA_LE.haftlt on the physical device. It uses a separate
Azera-navigation-map-backup output root. The original primary collector is
unchanged. Native ARM build and 20 Unicorn cases with modeled CE APIs pass,
including CRC readback, source preservation, exact reads, errors, cancellation,
relocation, and old backup preservation. A physical trial is still required.
No other large maps are copied. No OEM CERF tests remain live after session 40087
completed 130 seconds. kk_slider_native owns the animated scene/cache optimization
and next exclusive CERF test slot.

### Native chiptunes and Hyundai header launcher (2026-10-06)
Five distinct original 120 ms mono8bit8kHz PCM selections are embedded (~5KiB),
submitted asynchronously only on input. All boxes remain highlight/sound only.
ARM callbacks, audio-unavailable fallback, standalone lifecycle, installer/error
and performance tests pass. Cached native KK/glyph renderer has zero steady
state allocation/polygon/text calls and16APIcalls/paint,40mselapsedtime target.
Current EXE SHA94951c55c2bf2dd52459c66944b4a9d61edc34c043d3912ebbd5d44061a0cee9.
Current DLL SHAdbe4818dd5b698b0ce58b55856322c5c1225b7d887d3517bef5e33dd012eaa72.
Root menu-hook.c uses OEM Radio/Sound/ClockSetup shot titles, sameprocessonly,
HDBa1 font/darkcyanheaderbutton552,12,148x48. Original HGAMedia optional DLL
loader loads new RAM DiskA3/Isv/MatMessage.dll in emulator-only controller-plugin
mode; RAMstager refusesexistingDiskA3 andrequireshostemulatormarker.
155sec native-menu-entry-ram test (prior overlayfix DLL a4be...) visiblyproved
Radio/Sound header, openapp throughrealOEMtouchqueue, ReturnbacktoSound.
Saved desktop-emulator/azera-homebrew-{radio-entry,sound-entry,return-screen}.png.
Sourcefix hideslauncherwhileappopen/restoresonclose; callbackfixturepassed.
Main NAV Setup separateprocess notyetintegrated; missinghaftltstillblocking.
Do not overwrite original usb-menu-app package: neededtouninstalloldinstalledDLL.
New package usb-sky-menu/AzeraSkyMenu-USB.zip rebuilt; no physical install.
PCMhostmirror source azera_pcm_preview.h opt-in CERF_AZERA_PCM_PREVIEW=1 reads
boundednativePlaySoundW PC4002C234, exactfingerprint, PCMformat/sizechecks,
WinMMownedbuffer; no guestwrites/returnchanges. Parser passed strictbadcases.
Host rebuild MUST use /p:CerfOffline=true /p:CerfExtraDefines=CERF_AZERA_OAT
/p:VcpkgEnableManifest=false (localthird_partyjson). Current rebuildsession75757;
previouswrongconfigbuilds cancelled/failed, oldcerf.exe stillintactuntilsuccess.
ServerrestartednewNativePreviewsettings; currentlystoppedpendinghostbuild/test.
Native firmware preview startup nowcontroller-plugin (autobuildsRAMstager
againstcandidateDLL), homebrewnativePCMmirrorbothmodesenabled.

Owner requested delete old Homebrew packages and show current install package.
Deleted ONLY superseded ZIPs: usb-menu-app/AzeraMenuApp-v1-USB.zip,
AzeraMenuApp-v2-USB.zip andusb-sky-menu/AzeraSkyMenu-before-KK-USB.zip.
Preserved exactoriginal v1/v2 installers inside latest ZIP PreviousVersionRemoval/
RemovePrevious-v1.exe and-v2.exe; ARM exactuninstall,foreignrefusal,cancel/locked
andmap-preservationtests passed. Legacy DLLtestfixtures underanalysis/menu-preview.
Currentpackage AzeraSkyMenu-USB.zip804967bytes SHA57a7a9cb45a3e5150b5d8b66b52782d16d9f18045704099e8fdd31feabff67bd;
openedExplorerwithselectedZIP. NewinstallerSHA b08e387ee3202479a0799b625995778ab27061170a40fd328c269d61b4b5bbde
messagepointsRadio/Soundheaders,23installer testsrepassexactfinalversion.
Packageinstruction: extractBOTHfolderstorootUSB;CEdesktopoldv1NOthenYESconfirm
(ifmismatcheddllrefusedtryv2NOthenYES);currentAzeraSkyMenu/AzeraMenuInstall.exe
YESinstall. LaterCURRENTinstallerNOthenYESremovesnewDLL; loadedDLLrequires
existingCEdesktopbootmethod, neverforcekillOEM. Keepmatchinglatestpackage.
Final correctoffline CERF rebuildsession75757 PASSED. Nativefirmwareinteractive
previewstartedviaAPI withfinalpackagedDLL, read-onlymaps/RAMstager/PCPCMoptin.
ActualRadioheader, Soundentryopensapp, hiddenlauncherinsideapp, AMselection,
ReturntoSound/restoredheader and reopenverifiedvisually withactualtouchseq1..14.
Evidence desktop-emulator/native-homebrew-launcher-validation.json currenthashes.
PCmirrorenablelogpresentbutnocapturedPCMcall; agentkk_slider_native investigating
runtimePlaySoundWaddress/fingerprint. Noapp/packagechangesallowedownerinstallingZIP.
InitialRadio45secwasbeforeOEMreadyafterRAMstaging, explicit76secRadio worked;
sourceupdatedinitialRadio65sec for nextserverrestart. Currentserverlive600seclimit.
PCPCMmirrorcorrected: TraceContextReadVa8/32 wasdataTLB-only; originalPlaySound
entryandPCMpageswerenotcached. Header nowpage-safe read-only ArmJit
ResolveGuestVaToHost byte/word reads; finalincrementalbuild78642 PASS.
Serverrestarted, standalonehomebrewpreviewrunning600sec from20:45approximately,
FMrestoredafterrealnativeAM/FM/SAT/MEDIA/SETUPtouches. All5originalCEPlaySoundW
returnedsubmitted; exact1004byteWAVrequestsacceptedbyhostWinMMsixcallsincluding
FMrestore. Physicalspeakersnotaudiblyobserved/physicalcarteststillpending.
Evidence desktop-emulator/native-selection-sound-validation.json and
analysis/emulator-tools/azera-native-selection-sound-boot.log. NoUSBpackagechange:
SHA57a7a9cb45a3e5150b5d8b66b52782d16d9f18045704099e8fdd31feabff67bdunchanged.
NativeSoundheader/ReturnlauncherfinalDLLproofalreadycomplete. OriginalROMhash
unchanged. MainNAVmenusstillneedNA_LE.haftlt, goalremainsactive/incomplete.


### Current verified OEM screens and remaining navigation failure (2026-10-06)
This section supersedes the earlier intermediate statements that no OEM screens
were visible and that the missing lookup did not block navigation initialization.
Original Radio, Sound and Caution / Agree screens are visibly verified, with
screenshots and validation records under desktop-emulator. The returned primary
NA_LE.hafp is accepted, but the later NA_LE.haftlt traffic lookup is absent.
The navigation-controller-agree trace returns -1015 (FFFFFC09) at original
0x12648 after InitNavi_Step1 and branches out before InitMapStep2/Step3.
The navigation process still enters its HMI message loop; that does not prove
its remaining menus are accessible. Azera-navigation-map-backup is not present.
The targeted collector remains usb-navigation-map-collector/AzeraNavMapGrab-USB.zip.

Clock Setting is now visibly verified through the original HGAMedia application.
Original LibSystem 0x103460 passes E0 opcode 0x75 to 0x10297C; payload 0x02
produces clock event 0x7D. Original Media's handler opens ShowClockSetup.
CERF's explicitly enabled MCU-preview input CLOCK supplies E0:75:02 through UART;
no OEM code patches, forced windows or synthetic HMI dispatch calls are used.
Live input sequence 2 opens Clock Setting; touch sequences 3/4 disable GPS Time,
5/6 increment hour, 9/10 select 24h, 11/12 Done return to Radio. Sequence 13
reopens Clock Setting and retains the 24h selection. The emulated RTC does not
retain the edited hour; physical clock behavior is not tested.
Evidence: desktop-emulator/original-clock-validation.json, three clock PNGs,
analysis/emulator-tools/azera-original-clock-live-boot.log. The browser firmware
preview now includes a Clock control. NativePreview's verified-screen metadata
includes Clock Setting on the next server reload. Current live run is left intact.
Original ROM and the USB app package hashes remain unchanged. This is progress,
not completion of the original goal to see all firmware menus.

### Homebrew controls revision (October 6, 2026)

The owner requested parallel firmware capability mapping and functional radio,
then added Bluetooth music/connection/song display. Current handoff is
Azera-Homebrew-Controls-Handoff.md. Capability inventory:
analysis/vehicle-control-capabilities.md. Current candidate is
usb-sky-menu/AzeraSkyMenu-v4-USB.zip; the previous highlight-only ZIP is preserved.

The plugin calls existing Media-process radio/audio exports for source, seek,
tune, volume, mute and audio on/off. Bluetooth Previous/Next uses the verified
PComh C9 02 52 00/01 IPC route; original BT connection gates remain active.
Pair/start Phone music in Hyundai first. Bluetooth source selection, play/pause,
confirmed paired-phone connection and title/artist are not implemented.
Physical playback/reception/phone track changes remain untested. See the new
handoff and native/ARM validation reports before claiming these are car-verified.


## October 6: v5 Wi-Fi USB check complete

Current package usb-sky-menu/AzeraSkyMenu-v5-USB.zip. See Azera-Wifi-v5-Handoff.md for hashes, verification and exact upgrade/removal paths. App Wi-Fi button launches separate native helper from DiskB; saves fresh USB reports, verified WLAN-only scan and cached results, no joins/config writes. Original CE preview uses v5 with v4 fallback. Physical car/WLAN remains untested. GPS custom navigation investigation documented in analysis/capabilities/gps-custom-navigation.md; no position subscription implemented.


## October 6: v6 button sound request fix

Owner reports no demo sounds on earlier physical car test and requests current emulator menu. Currentpackage usb-sky-menu/AzeraSkyMenu-v6-USB.zip. See Azera-Sounds-v6-Handoff.md for gate diagnosis, older-installed-build uncertainty, tests and limits. v6 requests chiptunes on interactive controls even with OEM libraries ready; original v4/v5 disabled them. Actual speaker route unproven; no guessed routing commands. All old ZIPs preserved; helper v5 copied exact. Local native preview/server restarted, now prefers v6.

## October 6: v7 native UI and physical-control synchronization

Current package usb-sky-menu/AzeraSkyMenu-v7-USB.zip; see Azera-UI-v7-Handoff.md. Themed captionless seek/volume icons, confirmed Bluetooth transport replacement, smooth KK head gaze, Homebrew-only tap ring, physical source/station/volume synchronization and control glow. Original OEM seek states 4/5 glow both directions until frequency establishes direction. Final ARM UI/standalone/installer checks pass. Physical car still needs testing. Local workbench prefers v7; prior firmware and packages preserved.


## October 6: installer retry v7.1

User v7 installation stopped on clipped USB log creation/flush error. USB E: has old v3 log only; no new v7 log. Cause unconfirmed. Revised installer skips old logs, falls back to its own USB folder on root create failure, and shows short Stage/Error codes. 30 ARM tests pass. Separate E:\AzeraSkyMenu-v7\AzeraMenuInstall-USBfix.exe copied and hash verified; original installer/log preserved. App remains exact v7. See Azera-Installer-v7.1-Handoff.md and usb-sky-menu/AzeraSkyMenu-v7.1-USB.zip. User must retry in car.


## October 6: v8 car-test candidate

See Azera-UI-v8-Handoff.md. Final validated v8 ZIP and exact E: copies are ready: Bluetooth button/status (factory Phone music selection still required), explicit once-per-open enable/unmute, removed OEM settings, 1.6-second gaze, sample-derived ambient microphone rhythm with owned stream cleanup, manual Yes? typewriter bubble, experimental acknowledged OEM speech audio route. Physical v8 behavior untested. v7 newer USB installer report proves exact persisted installation; copied to root Azera-sky-install-00000002-v7-car.txt. Wi-Fi report has zero active bindings/WLAN. No live fuel level; external supported-PID decoder ready. Factory Nuance existing LineSelUser mutable slot research produced isolated ARM bridge and ABI tests; no actual independent model initialization or spoken wake yet, prototype excluded from USB. User chose continuing factory Nuance route. Sentry request canceled by user as wrong project. Local native preview now prefers v8; current menu and bubble screenshot desktop-emulator/azera-homebrew-v8-screen.png.

Latest v8 revision: microphone rhythm already auto-attempts on open; inactive capture now says Mic rhythm: waiting. RADIO glyphs and station bar hide for full KK reply duration and restore at expiry; 38 UI ARM cases,5 standalone,30 installer cases pass final build. USB updated and hash verified. ZIP8738138a9ebef4f4fdc8aa8dc90068d2168c3edccbbbbfd7f3968a87a891c99f. User requests default automatic voice listening; no actual voice recognition connected yet. Nuance private initializer helper compiled with38 scopedfixtures; native35s and65s autorun succeeded but produced no stage log or verifiedengine result. Capability agent investigating nativehelperentry/import/logfailure; noUSBhelperinstalled. Synthetic MicrosoftDavidDesktop16kHzmono16 fixtures added (not human speechvalidation). User clarifies Wi-Fi question is for separateCarPlayapp; current networking is software/configuration withzero activeadapters, no usablelink. Feasibility primarysources and CEUSBdonglelead in analysis/capabilities/carplay-feasibility.md; currentAndroidAutoKit APK cannotrunCE. NoCarPlayreceiverimplemented.

Latest native Nuance result: private SpeechPAK creation succeeds; corrected handle-cell input Open succeeds at 16 kHz. CNC construction does not return in a 150-second outer emulator run; no further callbacks or worker-timeout trace. Voice remains unwired and unproved. CarPlay feasibility report: analysis/capabilities/carplay-feasibility.md; no active network adapter or compatible CE CarPlay receiver verified.

V9 diagnostics: source-v9 isolated from v8. Fuel: no data label below mic; open/tap logs no source and untested PID 2F, no car requests. Mic exact API errors/readiness/10s aggregates/stall traces; no raw PCM saved. Voice unavailable/manual bubble logged explicitly. New v9 USB folders 16 files verified, old v8 preserved. See Azera-UI-v9-Handoff.md for final hashes/checks/install/test.

USB retry outcome (October 7, 2026): User authorized one more setup attempt after USB disappeared from Explorer. Fresh inspection matched USB serial 0169321297915182619, 31,457,280,000 bytes, Disk 2, MBR, empty partition table, non-system/non-boot. Guarded elevated retry-usb-20261007.ps1 created E: and formatted FAT32 successfully. restore-after-repartition-20261007.py restored and hash-verified 43 files, 21,034,133 bytes in 8.34 seconds: v7/v10, matching remover, SplashCheck v1, ASRBackup v3, touch/CE tools, wifi/prior logs, both interrupted ASR runs. Evidence: analysis/usb-cleanup/repartition-result-20261007.json and restored-after-repartition-20261007/copy-validation.json. USB currently ready at E:, but earlier I/O failures mean long-term reliability unproven. Headunit splash repair remains physically unverified; run SplashCheck from CE before reinstalling menus.

October 7 physical splash run received and preserved: analysis/device-results/splash-car-20261007/Run00000001/report.txt, SHA256 80ceb377f9c63274697990a29ad6492256082f8390d2f6652b4a9f90ec5ab540. Process snapshots contain only CE system processes, explorer and diagnostic; no UComH_New/HGAMedia. Special CE startup cannot establish normal-boot failure cause. Active DiskA3\Isv\MatMessage.dll EXISTS, size 0x3D000 = 249856 (same size as v7), but exact-byte classifier reports UNKNOWN OR UNREADABLE. No REPAIR PASS/rename evidence; plugin not verified disabled. Four checked OEM files UComH_New.exe, HGAMedia.exe, osapi.dll, hmi.dll match backup size/CRC32. ROM AutoStartUp.exe and ddi.dll show attributes but file-open error 2, not proof missing/corrupt. Show OEM correctly refused absent HGAMedia. Next collect actual MatMessage.dll to USB for host hash/byte comparison; do not silently weaken exact-known quarantine based on size alone.

SplashCheck v2 (October 7): user requested automatic collection of installed MatMessage.dll and manual HGAMedia fallback launch. Added analysis/prototypes/splash-recovery-v2 and usb-splash-recovery/AzeraSplashCheck-v2. On launch, captures actual installed DLL (including unknown contents) into new USB run MatMessage-installed.dll, streams 4 KiB up to 1 MiB, flushes and rereads both source/copy byte-for-byte. It preserves source and distinguishes incomplete capture. Existing exact-known quarantine unchanged. New Start Hyundai media button inventories complete process state, avoids duplicate processes, verifies fixed OEM executable size/CRC32, launches UComH_New if absent, checks process presence after >=3 seconds (not proof ready), then launches HGAMedia and observes it after 6 seconds, requests existing suitable window show. Logs CreateProcess errors, accepted PIDs and process/window results. No boot persistence, killing, registry changes, or recovery flasher. Active unknown plugin remains and can reproduce the issue. 41 compiled ARM fixture cases passed; 45 imports resolve in original coredll; original-ROM initial collection passed (actual physical DLL copy/OEM fallback unverified). V2 package staged on verified USB E: with all three files hash-verified; old v1/results untouched. EXE SHA256 6043788ec0b260906e1feb20342880e489ecb7228c29ad66b9f93a9552212e37. Local ZIP usb-splash-recovery/AzeraSplashCheck-v2-USB.zip. Evidence v2 usb-copy-validation.json, native-validation.json and arm-validation-v2.json. User should run DiskB\AzeraSplashCheck-v2\AzeraSplashCheck.exe, wait for collection, optionally press Start Hyundai media, and return entire new run.

Physical SplashCheck v2 run (October 7) preserved with USB/local hashes: analysis/device-results/splash-v2-car-20261007/Run00000001. Report SHA A12E5A28991A88E0862412F21FC1D6B2F9809084585060CA6A2D99B5588D9BD2. Partial DLL 32768 bytes SHA FB77614D5E2EDDD228A10CE306D1B88B17A8C40C7FE9B5812C94BD8387B5DD95. Directory size 249856; ReadFile error 38 premature EOF. First 24576 bytes EXACT v7; next 8192 differ. Suggests file/filesystem chain damage, not proven whole-disk fault. Four checked OEM files match backup size/CRC. No source-open/missing issue: source ReadFile fails. V2 Start controller created UComH, DrFish, CDPCore and HGaMedia 05EF0036 automatically; v2 then attempted duplicate manual HGaMedia CreateProcess and log ends before return. Duplicate-launch bug acknowledged, cannot prove sole cause of observed CE freeze.

V3 staged and all three files hash-verified on E:\AzeraSplashCheck-v3. Source analysis/prototypes/splash-recovery-v3, local ZIP usb-splash-recovery/AzeraSplashCheck-v3-USB.zip. EXE SHA 25227cc0876799010894b9e8a5d2b9408bda2dff622b3b8062a0ac33ef3d3a61. Retains exact-known quarantine and evidence capture. Separate explicit Quarantine damaged v7 requires exact directory size, known v7 24 KiB prefix both source and partial USB copy, premature EOF38, absent controller/media, valid logs, explicit CE YES acknowledging full USB backup unavailable. Renames same-directory original only to fresh MatMessage.damaged-v7-NNNNNNNN and checks absent original plus preserved metadata/prefix. No deletion/replacement. Display recovery unverified. Manual launcher now refuses any active plugin, rechecks media after controller and skips automatic-start duplicate. 49 compiled ARM cases passed; 45 imports resolve; original-ROM collection passed on retry2. First two native attempts caught logging failure with 2-byte-aligned wide-string literals; writew now copies to DWORD-aligned stack buffer and native collection completes. Original failed results retained, no native physical-damaged-file fixture modeled. Next car step special CE -> v3 -> wait -> Quarantine damaged v7 -> close -> normal restart (no CE gesture), check display/camera parked. Return entire fresh v3 run. Do not reinstall menu before normal OEM display/camera verified.


## October 7: recovered display, actual wake and safe launcher

Latest status supersedes earlier voice-unavailable and repair-unverified notes. User confirms normal display/subsequent startup after v3 damaged-v7 quarantine. Complete RealSpeak backup preserved. Original engine now recognizes exact Hey Jarvis after correcting CreateDialog-before-slot-commit order. Private listener shares mic PCM, pauses/resumes/exits cleanly in original CE tests. New package is AzeraSafeMenu-v1 with tiny staged boot loader and manually loaded USB scene, rotating KK replies and a ten-second six-command panel. See Azera-Safe-Launcher-Handoff.md and its validation references. Physical microphone/human recognition/playback and camera need parked verification. Never reinstall old v7/v10 hooks.
