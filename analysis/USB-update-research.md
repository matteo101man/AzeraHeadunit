# Azera USB update investigation

Research date: October 6, 2026. Target: the supplied backup of the US 2013 Hyundai Azera HG head unit.

The backup exposes a real route toward persistent homebrew software and a separate low-level OS flasher. It does not yet supply enough information to build a verified bootable replacement OS or a recoverable full-flash package. No device executable was run, USB installer created, or original file modified.

## Evidence and reproducibility

`inventory-sha256.json` records all 827 supplied files, including hidden desktop.ini. `pe-inventory.json` records headers, sections, imports and exports for 78 PE binaries. `update-string-hits.json` records candidate strings with original file offsets. `*.arm.txt` and `*.refs.json` record ARM disassembly and PC-relative literal references for the updater and launcher.

The disassembly is linear ARM decoding with literal annotations, not a full decompiler: literal pools appear as instructions and unsupported/mixed instruction regions require further review. The cited functions below show coherent ARM control flow. Runtime behavior and OEM driver implementations remain unverified.

Key samples:

| File | Size | SHA-256 |
|---|---:|---|
| DiskA/Shared/Gen20_update_ver7.exe | 58,368 | 4c0bb73035c263fc2b7fc2e00748b25cba05da6adb9a3160b2794d1ba0cfca2d |
| DiskA/application/UComH_New.exe | 410,112 | 095aab6b9489ad367dc5ce612396f54862954aff3426f156c3e0c144faa6443e |

Both key executables have PE machine 0x1c2 (ARM/Thumb interworking) and subsystem 9 (Windows CE GUI). The updater requests subsystem version 6.0; that is a binary compatibility target, not an independent measurement of the running OS release. Its imports include ordinal-based COREDLL calls and FATUTIL!FormatVolumeEx. DLL import and export data are retained for all parsed binaries. No Authenticode security-directory data is present in the updater; this does not establish device policy or package-signature requirements.

## Route A: normal application updater

The launcher implements the following operations in code, beyond merely containing these strings:

1. Check that `\\DiskB\\install.exe` exists: function at VA 0x131ac, path load at 0x131b8.
2. Copy it into `\\temp\\install.exe`: path loads 0x1a668 and 0x1a66c, call at 0x1a674.
3. Create a process using the temporary executable: function at 0x1a6a0, path at 0x1a6b8, call at 0x1a708.
4. Separately open `/DiskB/install.nfo`, read seven bytes, and check for `/DiskB/map.hdr`: function 0x137ac, paths at 0x1383c and 0x1384c, seven-byte read at 0x138b8. This routine packages presence flags and the seven bytes into an internal message; it does not alone establish the complete acceptance protocol.

There are CD/deck equivalents. The state machine also references `/DiskA/install.a`, upgrade mode transitions, shutdown behavior, and completion messages. The supplied backup contains no install.exe, install.nfo, map.hdr, or install.a. The exact manufacturer installer's package schema and its write/verification behavior therefore remain unavailable.

**Implication:** a custom CE application installer is plausible because the launcher delegates work to a removable-media executable. These traced functions do not show a signature check, but other callers, the OS loader, or the absent installer could impose checks. Do not equate this with proof that any unsigned installer will execute or that an installer can replace the OS.

Desktop access provides an alternative for testing a harmless standalone ARM CE application, without first reproducing the factory update handshake. A persistent application change can preserve the existing kernel and OEM drivers. Replacing the launcher wholesale still requires understanding the vehicle-control services it supplies.

## Route B: low-level OS and bootloader flasher

`Gen20_update_ver7.exe` is a factory-style engineering utility. Its internal title says `GEN2.0_Update_ver6`, its build-date string says June 26, 2009, and its PDB path names `HACO_GEN20 (ARMV4I)`. The filename/title mismatch and age mean its exact provenance and compatibility should not be assumed.

Function 0x13540 chooses paths under either DiskA or DiskB. Recovered USB filenames are:

| Path relative to DiskB | Apparent use |
|---|---|
| OS_Update/nk.bin | Record-based CE OS image used by the traced OS-write routine |
| OS_Update/nk.nb0 | Flat-image candidate; path present, full handling not yet traced |
| OS_Update/ebootinand.nb0 | EBOOT candidate |
| OS_Update/TIEVM3530-inand.raw | Combined early boot image candidate; logging says Xloader + Eboot |
| OS_Update/ipl_h3.nb0 | IPL candidate; complete write handling not yet traced |
| OS_Update/lcdmicom.rom | LCD controller candidate; full handling not established |
| OS_Update/Hmc_logo.bmp, Kmc_logo.bmp, Autonet_logo.bmp, *.logo | Logo operations |

**This table describes paths observed in the binary, not a ready-to-flash package specification.** The utility is a GUI with explicit action handlers. Putting these files on USB is not proven to trigger it automatically, and the DEV_MODE USB-upgrade button has not been linked to this utility.

### OS-write behavior recovered

The main OS-write function starts at VA 0x14fbc:

- Allocates 0x1a00000 bytes and rejects image spans above this value (26 MiB), at 0x15164–0x1516c. This is the utility's limit, not the device's RAM or total flash capacity.
- Reads an existing configuration through helper 0x13a78 before programming.
- Opens the path chosen by selector 3, which resolves to OS_Update/nk.bin.
- Calls header parser 0x11b00, then record parser 0x14368.
- The parsers read a seven-byte B000FF header, little-endian image start/span, and record address/length/checksum triples. The terminal record supplies an execution address. The same outer container is documented by [SRecord](https://srecord.sourceforge.net/man/man5/srec_msbin.5.html).
- The record parser copies addressed payload into an allocated buffer. I did not identify a comparison against record checksums in the traced parser. That is a limited observation, not proof of a globally absent integrity policy.
- Calls write helper 0x14190. This constructs a 36-byte vendor request, uses tag KERN, and invokes COREDLL ordinal 179 (DeviceIoControl) with control value 0xBBD. It submits a setup request followed by data chunks, with 0x2000-byte chunk sizing. The driver determines physical storage addresses; the utility alone does not establish a raw-flash offset map.
- Computes additive 32-bit word sums with helper 0x1372c. The configuration stores up to three sums for successive portions of the flattened image (10,000,000-byte portions, not 10 MiB).
- Writes updated configuration through helper 0x138e0. That helper uses the same vendor command and tag CONF. The configuration carries marker 0x42434647 (bytes GFCB), image start at offset 0x4c, span at 0x50, execution address at 0x54, and sums at 0x58/0x5c/0x60. It copies 100 bytes into a 512-byte configuration buffer. Bootloader interpretation still needs confirmation.

**Unexpected check:** the header comparison calls COREDLL ordinal 1043 and rejects a zero result in both header/parser paths (0x11b48–0x11b58, 0x143ec–0x143f8). Ordinal 1043 is commonly identified as memcmp, whose equal result is zero. If that mapping holds for this installed COREDLL, the check is inverted. This may be a bug, modification, or an unresolved assumption about the exact imported implementation. Do not invent a different magic value to exploit this observation. Obtain the device's COREDLL export mapping and confirm behavior first.

### Write protection

Helper 0x12410 opens DSK1: as a store, iterates Part00 and Part02, and sets or clears partition-attribute bit 2. The GUI labels it DiskA,DiskA2 Writable. The precise mounted-volume mapping must be measured. This is a storage attribute operation; it is not evidence of an unlocked secure boot chain or a package-signature bypass.

### The misleading dump operation

Helper 0x12644 has two different branches:

- Argument r2 == 1: opens `\\DISKB\\Checksum.txt` for writing, makes vendor DMPR requests, reads storage in chunks twice, sums bytes, compares the sums, and writes a short checksum result. The traced Movi Dump GUI handler passes 1 at 0x15958. There is no full-image WriteFile in that read branch; the only file write located is a 16-byte checksum result at 0x12c58.
- Other argument values: opens `\\DISKB\\moviNAND_DumpFile.bin` with read access and OPEN_EXISTING at 0x12d08–0x12d30, constructs DMPW requests, and transfers USB-file chunks into the device driver. This is an apparent restore/write branch. Reachability from other callers or UI controls remains to be established.

Therefore neither the success message nor the presence of a DumpFile filename proves that this tool exports a usable recovery image. Its startup also opens DSK1: with read/write access, and adjacent controls format storage and write bootloaders. It should not be run casually for reconnaissance.

## What the backup does and does not establish

- Model.bin is text. It contains HG.USA.SOP.00.016, HG.USA.SOP.001.121012, HG_AVN, and MAP_P/NO.00000-00000. It is a model/version record, not a firmware image.
- systemCfg.xml identifies project HG and area USA and lists the factory component executable paths. It includes an ISV path `\\DiskA3\\Isv\\MatWindowsCE_ha.exe`; that path is not present in the supplied backup. This could be an unused optional configuration, not necessarily a failed copy.
- The supplied crash dump has signature CEDS and DrFish.exe strings. Its 272,520-byte size and crash-dump structure do not make it a full firmware backup.
- No nk.bin, nk.nb0, EBOOT/IPL image, OS_Update directory, or raw storage dump was found in the supplied files.
- The original log's OMAP/EVM3530 evidence is reinforced by the updater's TIEVM3530 filename. [TI's own BSP notes](https://software-dl.ti.com/sdoemb/sdoemb_public_sw/wince_sdk/latest_1_x/exports/BSP_WINCE_ARM_A8_01_02_00_Release_Notes.pdf) document CE6 support for OMAP35x EVM boards. A generic TI EVM build still lacks evidence of matching this Hyundai board's pin configuration and peripheral drivers.
- The backup does not include the visible Windows directory, installed OEM storage driver, registry configuration, bootloader or partition metadata. Those are central to determining whether and how a new OS can boot.

## Practical development path

1. Obtain a read-only platform baseline from the device: Windows files/export mappings where copyable, OS version, loaded driver inventory, storage-manager enumeration, partition sizes/attributes, and startup registry settings. Do not change write protection or create update triggers during this collection.
2. Build and manually launch a minimal ARM CE probe from DiskB. Keep the initial probe limited to displaying version/storage information and writing its report to USB. Check that normal audio, controls and restart behavior remain functional.
3. Inspect the installed storage driver behind DSK1: and its 0xBBD request handler. Confirm KERN/CONF/DMPR/DMPW semantics and read bounds. Develop an independently reviewed read-only backup routine rather than trusting Movi Dump.
4. Acquire two independently verified backups of the boot configuration and OS region, plus a documented way to restore them if CE or the launcher no longer boots. A working desktop before flashing is not evidence of recovery after flashing.
5. For a custom interface or application, first use the existing CE kernel and drivers and retain the factory vehicle-service processes. Reproduce the install.exe handshake only after manual nonpersistent execution and rollback behavior are understood.
6. For an actual OS replacement, reconstruct the matching CE image and board support from verified original OS contents or a matching source/package. Verify layout, imports, driver and boot configuration compatibility offline, then test on equivalent spare hardware where possible. Build an OS-only update first; bootloader and Micom changes are separate projects.

An Android/Linux replacement additionally needs matching drivers and vehicle-controller integration. CarPlay remains a separate client, USB, video, audio and input integration effort; reflashing alone does not provide it.

## Research assessment

Persistent application homebrew: credible route found, hardware execution and update handshake still untested.

OS flashing capability: concrete installed utility and coherent write routines found, installed-driver behavior and image compatibility still unverified.

Ready homebrew full-flash USB: not yet justified. The missing original OS/boot configuration, driver mapping, unexpected header check, and absent recovery path are the specific blockers.

The next useful evidence is the device's Windows/driver and storage baseline, not another car's firmware. All original supplied files remain unchanged.
