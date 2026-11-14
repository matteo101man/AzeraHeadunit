AZERA FIRMWARE PREFIX READER v3

Version 2 corrects an unaligned buffer access found after the first hardware
trial. It aligns disk buffers to 32 bytes, flushes the report after every line,
and uses shorter completion messages. Replace the old executable with this
version; retain your previous backup files.

Version 3 adds detection of incomplete/no-op transfers and unexpected request
header changes, and checks USB flush/close failures before reporting success.
The audit exercised actual ARM code, strict memory alignment and the Stop
button callback. Use this latest version for your next retry.

This is the next read-only collection step for your specific Azera unit.
It reads the reserved internal firmware prefix into a USB file. It does not
flash, install, format, change registry settings, or copy the map partition.

RUN ON THE HEAD UNIT
1. Extract AzeraFirmwareRead-USB.zip on your PC.
2. Copy its AzeraFirmwareRead folder to the USB root, replacing the previous
   executable. Use the USB that already
   appears as DiskB on your head unit, with at least 80 MiB free.
3. Park the vehicle and maintain reliable power. Enter the Windows CE desktop
   by your usual method. Open My Device > DiskB > AzeraFirmwareRead.
4. Double-tap AzeraFirmwareRead.exe. Wait for the completion dialog. The window
   shows progress; Stop collection retains partial results. This may take
   several minutes. A driver call already in progress cannot be interrupted
   by the Stop button until the call returns.
5. After completion, dismiss the dialog and bring the USB back to your PC.
   Copy the new Azera-firmware-backup folder into the AzeraHeadunit project.
   Keep the earlier Azera-platform-backup folder as well.

OUTPUT
Each run uses a fresh numbered directory:
    \DiskB\Azera-firmware-backup\Run00000001\
    report.txt            UTF-16 diagnostic log and checksums
    config-sector.bin     512-byte configuration-sector probe, if readable
    firmware-prefix.bin   Candidate firmware region, only after probe passes

A complete prefix file is exactly 67,107,840 bytes (64 MiB minus 1 KiB).
The tool reads each block twice and compares the bytes before saving. It
reports per-block CRC32 and a final CRC32. Partial files remain if stopped,
reads disagree, USB writes fail, or another gate fails. Bring the report back
even if no prefix file was created; the probe alone may be useful.

TARGET AND LIMITS
The tool checks that \Windows\moviDisk.dll exactly matches the driver recovered
in your platform backup, and that the OS reports CE 6.0. It opens DSK1: with
read access and only sends disk read command 2 with a single SG_REQ buffer.
It never sends the updater's vendor command, disk write/format commands, or
registry writes. USB files use CREATE_NEW, preserving earlier runs.

The physical range is fixed to sectors 0 through 0x1FFFD. The recovered driver
maps ordinary visible disk sectors after that prefix. This excludes the
visible DiskA/DiskA3/DiskA2 partitions, including their bulky maps. The tool
also checks the configuration marker and checksum before dumping the prefix.

The first version recovered a valid 512-byte configuration sector on the
physical unit, but did not create the main dump and was reported to crash.
The corrected version 3 has not yet been tested on the physical unit.
ARM emulator tests validate the tool's bounds, read-only commands and failure
handling, plus the recovered driver's dispatcher. Actual driver behavior,
timing and region contents require this hardware trial. If it reports failure,
retain the files and exact message; do not try the factory updater instead.

Do not rename this executable install.exe. Launch it manually from DiskB.
Do not treat the result as a flash-ready image or guaranteed complete recovery
backup. Other boot areas or controller firmware may exist outside this range.
