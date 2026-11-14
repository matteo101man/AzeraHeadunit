# Successful physical firmware-prefix dump

Inspected October 6, 2026. Source: Azera-firmware-backup/Run00000001, returned by the owner after running reader v3. The original returned files were read without modification.

## Verification

- Prefix file length: **67,107,840 bytes**, exactly the requested 0x03FFFC00-byte range.
- SHA256: `2ac7698fdcb0c4bc9dbcab8ac4d4037bf82545422e2ed1408ac56b27768a6355`.
- Whole-file CRC32: **423A9E25**, matching the report.
- All **1,024** reported block CRCs match their bytes, cover the file contiguously and reach the expected final sector.
- Report records complete=1, config_gate=1, stopped=0; it records the exact-driver gate passing. The tool's implementation compares two reads before saving each block. These are two reads within one run, not two independently collected backups.
- The separately saved 512-byte configuration exactly matches the sector at dump offset **0x17FE00**. GFCB is at +4; its complete DWORD sum is zero. It matches the configuration hash from the earlier unsuccessful run.
- OS bytes at **0x180000** span **21,977,108 bytes** (about 21 MiB). All three additive word sums computed from successive 10,000,000-byte chunks match the boot configuration: BA215316, 8FE2386C, 9D896EDB.

`inspect_firmware.py` reproduces these checks and extraction. Results and hashes are in `verified-manifest.json`.

## Contents recovered

| Dump offset | Content | Evidence |
|---|---|---|
| 0x000000 | Early boot/configuration data | CHSETTINGS text and boot-related structures; exact entire layout remains unparsed |
| 0x020000 | CE bootloader image | ARM entry branch and ECEC/ROMHDR markers; consistent with the driver BIPO start |
| 0x060000 | Hyundai/BlueLink boot bitmap | BMP header and extracted 800x480 logo; consistent with driver LOGO start |
| 0x17FE00 | Boot configuration | GFCB, zero additive checksum, image addresses and checksums |
| 0x180000 | Original Windows CE OS image | ARM entry, ECEC marker, coherent ROMHDR/TOC/FILES tables and all three stored checksums |

The OS configuration specifies image start **0x80001000**, span **0x014F5814**, entry **0x8000AADC**. ROMHDR specifies base **0x84001000**, end **0x854F6814**, ARM machine **0x1C2**, **189 modules** and **75 files**. The ROMHDR pointer at OS+0x44 and relative offset at +0x48 agree exactly with this address map. The relationship between the updater's 0x80001000 address and ROM's 0x84001000 address must be preserved and understood in any reconstructed update; they must not be casually interchanged.

Derived artifacts, all under this analysis directory:

- `original-os.nb0`: verbatim original OS region, SHA256 `3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c`.
- `original-config.bin`: verbatim configuration sector.
- `early-boot-region.bin`: first 0x60000 bytes, preserving early boot data without claiming all boot slots are understood.
- `original-boot-logo.bmp`: original bitmap extracted by its BMP length.
- `os-extracted`: reconstructed ROM modules/files for offline analysis, plus ROM metadata and registry hives. Reconstructed PE files are **analysis artifacts**, not original standalone installable binaries or a replacement firmware package.

ROM structures were independently parsed locally, then compared with extraction by [extract-wince-rom](https://github.com/gweslab/extract-wince-rom), commit `5eedf30beced801fa753b9ab693cd06bb5068133`, using raw mode without heuristic relocation synthesis. Its LZX dependency is wince-decompr commit `d08163aeda0dec22dbcc363dabf80606413d119c`. The extractor was run on the derived OS copy into a fresh analysis directory. No device binary was run natively on the host.

Cross-checking the 75 ROM FILES entries against the prior Windows file-copy backup finds **74 byte-identical files**. The exception is initobj.dat: the live filesystem copy is zero bytes while the ROM contains 18,900 bytes. This does not change the validated OS-image checksums. The exact runtime handling of that file has not been investigated.

## Newly available updater/startup evidence

The ROM extraction recovers `AutoStartUp.exe`, `AVNSysInit.exe`, `AVNRecovery.exe`, `cmd.exe`, `coredll.dll`, the kernel and other modules that normal CreateFile copying could not retrieve.

`coredll-exports.json` records **1,968 named exports**. It definitively maps ordinal **179 to DeviceIoControl**, **1043 to memcmp**, **1044 to memcpy**, and **1047 to memset**. `verify_rom_memcmp.py` executes the recovered memcmp ARM code in isolated emulation: equal B000FF headers return zero; differing headers return nonzero. This resolves the earlier ordinal uncertainty. The supplied factory updater's conditional branches reject that equal-result zero in its traced header paths. Consequently, it must not be treated as a trustworthy unmodified route for a correctly formed stock nk.bin without further analysis or repair. No bypass magic, updater patch, or flash attempt was made.

The recovered AutoStartUp code references the installed UComH_New launcher, an install.a trigger, partition attribute changes, Windows/USB/internal AVNRecovery candidates and an Explorer fallback. Static force-update branch at 0x11CF8 onward attempts recovery copies and ShellExecuteEx. This is new evidence for startup/recovery logic, not a verified recovery method when the OS itself cannot boot.

The small AVNRecovery program contains internal and USB install.exe candidates. Its startup path copies candidate installers (0x11404–0x11458), constructs a ShellExecuteEx request with **/emergency** (0x1146C–0x114B8), and has an Explorer fallback if launch fails. This indicates application/installer delegation rather than establishing a stand-alone raw OS restoration capability. Conditions selecting the path and any formatting/deletion side effects still need a complete trace before using it.

## Implication for homebrew USB updates

We now have a verified original OS-region backup and the actual startup, recovery and core API code. Earlier absence of the OS/ROM modules is resolved. This supports offline analysis of a custom USB installer using the installed CE kernel and OEM services, and comparison/rollback of proposed application changes.

It does **not** yet prove a complete device recovery backup, a bootable modified OS, a tested installer handshake, or restoration when the kernel/bootloader no longer boots. The map partition was intentionally excluded, and separate eMMC boot areas or Micom/controller firmware may be outside this prefix. The next development work is tracing AutoStartUp/AVNRecovery and the installer contract, then defining a concrete homebrew change and verifying its reversible update behavior. No flash-ready package has been produced.
