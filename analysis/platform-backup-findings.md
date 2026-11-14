# Physical collector results: October 6, 2026

The owner returned `Azera-platform-backup/Run00000001` after running the collector on the head unit. The report records Windows CE **6.0**, build 0, completion without cancellation, **85 copied files**, and **189 failed file opens**. Including the report, the supplied folder has 86 files totaling 11,263,776 bytes. No DiskA2 file copy appears in the report or returned directory. Storage/volume metadata includes DiskA2 as intended.

This establishes that the custom ARM CE collector loaded and executed on the actual device. Source/destination integrity and UI behavior were not independently observed. Original supplied backups were not modified by analysis.

## Platform and startup

The decoded report contains 1,096 HKLM values, retained in `platform-registry.json` and `platform-registry-readable.txt`.

- Drivers/BuiltIn/moviDisk: DLL `moviDisk.dll`, prefix `DSK`, index 1, profile moviDisk, bus width 4, clock setting 48000.
- Active driver registry contains the same BuiltIn/moviDisk key.
- HKLM/Init: Launch25 `AVNSysInit.exe`; Launch100 `AutoStartUp.exe`; system entries device.dll, gwes.dll and servicesStart.exe. Launch50 and Depend50 are empty strings in this report.
- ceconfig.h includes console and cmd components; a copied Command Prompt shortcut points to `\Windows\cmd.exe`. The cmd module itself failed normal copying, so it has not been inspected. This makes on-device batch support a stronger possibility than before; no batch interpreter was tested.

## Storage mapping

Actual Store/Partition structures corroborate registry folder mapping:

| Store | Partition | Mounted folder | Reported filesystem module |
|---|---|---|---|
| DSK1: moviNAND Disk | Part00 | DiskA | exfat.dll |
| DSK1: moviNAND Disk | Part01 | DiskA3 | exfat.dll |
| DSK1: moviNAND Disk | Part02 | DiskA2 | exfat.dll |
| DSK2: USB Hard Disk Drive | Part00 | DiskB | exfat.dll |
| DSK3: CDROM/DVD Drive | PART00 | CD Disk | UDFS_CDATAPI.dll |

DiskA2 is a partition on the same internal store as the application/user partitions, rather than a separate physical drive. Avoiding map files is straightforward at the filesystem level; any raw dump must explicitly bound its sector range to avoid the map partition.

## Copy limits

Every failed open reports error 2. Missing copies include nk.exe, kernel.dll, coredll.dll, AutoStartUp.exe and AVNSysInit.exe. This pattern is consistent with ROM modules, but the collector did not record each failed file's attributes, so that classification remains an inference. Microsoft documents that [CreateFile cannot access the MODULES section of CE ROM](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/aa517318(v=msdn.10)). These failures do not negate the successful registry/storage collection.

Copied files include `moviDisk.dll` (98,816 bytes, ARM 0x1c2), AComH_New.exe, boot.hv, default.hv, user.hv, ceconfig.h, DSP and other OEM DLLs. Inventory hashes are in `platform-inventory.json`; PE details are in `platform-pe.json`.

## New driver evidence

The copied moviDisk.dll supplies the implementation missing from the earlier updater investigation. `moviDisk.dll.arm.txt` and `.refs.json` are static ARM disassembly and annotated references; literal pools are not full control-flow analysis.

1. Export `DSK_IOControl` is at VA 0x1000ea10. It explicitly dispatches IOCTL 0xBBD at 0x1000ecf4–0x1000ed00 and calls 0x1000e3c0 via 0x1000ed7c. This ties the earlier OEM updater's IOCTL to the actual internal storage driver.
2. In that handler, input byte +1 selects operations. Value 2 initializes a write target; value 3 executes write transfers (call 0x1000d750 at 0x1000e6e0). Values 0/5 initialize read state, and value 1 executes read transfers (call 0x1000d290 at 0x1000e78c or 0x1000e7e0). These are stateful driver operations, not functions to call blindly.
3. Four-byte tags at input +8 include KERN, CONF, LOGO, BIPO, BRAW, DMPR and DMPW. KERN write initialization selects sector 0xC00; CONF selects 0xBFF; DMPR initializes read state 7 with starting sector from input +0x14. Its +0x18 field is overwritten with visible total sectors +0x1FFFE. DMPW is a separate write initializer and must be excluded from any backup utility.
4. Read transfers use byte length at +0x18, buffer pointer at +0x20, and a stateful cursor. The handler sets bit pattern 0xF0000000 on the starting sector before invoking the low-level read path. Short requests use an internal 512-byte buffer. Its return behavior includes unconditional zero at 0x1000e8e0; zero/nonzero semantics must be traced through caller and transfer status rather than treated as standard BOOL success.
5. Lower command translation at 0x10013abc–0x10013ad0 strips 0xF0000000 for marked addresses; ordinary addresses instead gain 0x1FFFE sectors. At 512 bytes/sector, that offset is 67,107,840 bytes (64 MiB minus 1 KiB). This strongly suggests a firmware/reserved prefix preceding the normally exposed disk sector range. The physical region contents and exact boot-area semantics still require bounded read validation.

## Next step

Develop a narrowly bounded read-only probe/dumper for the reserved prefix and configuration sector, retaining OEM boot/application files and excluding map sectors. First verify the complete low-level read call chain, request layouts, actual transfer-status handling, and any global state/concurrency effects. The collector contains no DeviceIoControl calls and has not performed a raw dump. No replacement OS or flash-ready USB installer has been produced. A reserved-prefix dump would be a candidate firmware-region backup, not automatically a complete device recovery backup, because other eMMC boot areas or Micom storage may exist.
