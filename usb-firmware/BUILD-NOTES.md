# Firmware-prefix reader: actionable hardware trial

`AzeraFirmwareRead-USB.zip` contains the standalone ARM CE executable and README. The owner should extract its folder onto DiskB, manually run it from the CE desktop, and return the resulting Azera-firmware-backup folder. A full file is exactly 67,107,840 bytes. This is a candidate reserved firmware-region dump, not a guaranteed complete recovery backup or flash-ready package.

## Why this read path

The recovered moviDisk.dll's DSK_IOControl dispatcher (VA 0x1000ea10) routes command **2** to DoDiskRead at 0x1000d290 via 0x1000eec0–0x1000eec8. It checks SG_REQ.status at +0xC and returns BOOL success when zero, otherwise sets last error and returns false. The adjacent command 3 routes to DoDiskWrite and is never used by the utility.

DoDiskRead passes the requested start/count to mCtrl_DoReadSector at 0x10011614, which chooses single/multiple sector read operations. That path preserves the high-nibble marker. Low-level command translation at 0x10013abc strips 0xF0000000 from tagged requests, while adding 0x1FFFE to ordinary visible-sector requests. The utility marks every start address and bounds its unmarked start plus count to 0x1FFFE. The visible partitions, including maps, are therefore outside its requested physical prefix, based on this driver implementation.

This route avoids vendor IOCTL 0xBBD, its DMPR/CONF initializer and shared global cursor. No vendor command, format, write, delete, partition change, or registry modification is included. Driver opening uses GENERIC_READ, shared access and OPEN_EXISTING; the recovered DSK_Open returns the existing validated driver context.

[Microsoft's CE disk-read documentation](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms901393(v=msdn.10)) specifies SG_REQ and its status semantics, and describes the older DISK_IOCTL_READ interface. The command number and target-specific physical translation here are established from the recovered driver, not inferred from desktop Windows IOCTL constants.

## Runtime gates and output

- Launch path must be on DiskB. Output is restricted to a fresh numbered directory under DiskB/Azera-firmware-backup; all files use CREATE_NEW.
- Readable Windows/moviDisk.dll must match the recovered 98,816-byte file byte for byte. Its expected bytes are embedded as inert data.
- OS must report CE 6.0; DiskB must report at least 80 MiB available.
- Before the prefix dump, the tool reads physical sector 0xBFF twice, compares the results, and saves config-sector.bin.
- Configuration must contain GFCB at offset **4** and a zero additive sum of all 128 DWORDs. The OEM updater stores checksum at +0 and marker at +4 (0x13908 and 0x13924–0x13928); this corrects the previously unspecified marker location in the research notes.
- Every prefix request uses one 28-byte SG_REQ, count at most 128 sectors, disk-read command 2, and no output-buffer/overlapped arguments. Each block is read twice and byte-compared before writing it to USB.
- BOOL and request status must both indicate success. Failure ends collection; no retry with other commands/access modes occurs.
- The log records block CRC32 and final CRC32. Partial files and diagnostic probe results are retained. No on-device flash operation occurs.

## Validation and practical limits

`source/prepare.py` derives common support and the exact-driver byte array from the project backup, and produces the builder. `source/build.py` compiles ARMv4T code and packages CE PE32 with HIGHLOW relocations. No device binaries are executed on the host except under emulation.

`source/verify_dispatch.py` executes the recovered driver's actual ARM dispatcher while mocking handle validation/debug/read primitives. Both successful and failed read cases prove command 2 reaches DoDiskRead, excludes the write primitive, and preserves the observed BOOL/status behavior.

`source/validate.py` executes the utility's ARM PE at a relocated address against mocked CE APIs and storage. The complete-prefix case checks every byte saved, the final host-calculated CRC32, every disk command, every SG_REQ field, and the physical range boundary. Error cases cover a wrong driver, marker/checksum mismatch, disagreeing reads, BOOL/status errors, low USB space, USB write failure, wrong launch drive, and cancellation. Results are retained in the validation JSON files.

These tests do not prove hardware timing, actual disk-driver access policy, contents of the reserved region, or a recovery procedure. The prefix interpretation is a strong static finding, with the config probe providing an on-device guard before bulk reading. Reading performs normal controller read activity; Stop takes effect between driver calls. Other eMMC boot partitions, hardware controller firmware or Micom data may be outside this range.

## First physical probe and version 2 repair

The owner returned Azera-firmware-backup/Run00000001 with a valid 512-byte config-sector.bin, no main dump, and a report containing only UTF-16 character `2` (hex 3200). The reported OS exception text was truncated. The report does not identify the exception or establish how its earlier log content was lost.

The actual configuration has GFCB at +4 and a zero 512-byte DWORD sum. Image start is 0x80001000, span 0x014F5814 (21,977,108 bytes), entry 0x8000AADC. The probe SHA256 is 12e2babde1c37f2a9c9efc5dd6eee09e156c714a09bc2f737fd7af621da8a321. A valid sector makes successful prefix-address access on hardware substantially stronger evidence than the prior emulator alone.

Inspection of the first build's ELF symbols showed buffer at 0x2D20D. Its configuration check issued an unaligned 4-byte load from 0x2D211 at PC 0x11A20. `source/validate_alignment.py` reproduces this with the actual returned sector and a strict memory-read alignment checker; the old image faults immediately after the probe file is saved. This is a verified code defect matching the observed stopping point, though the actual OS exception code has not been captured. The original image is retained as analysis/samples/AzeraFirmwareRead-v1.exe.

Version 2 explicitly aligns both transfer buffers to 32 bytes, flushes each log line, uses write-through USB output files, flushes probe/dump output, and shortens final dialogs. Version 2 passes the strict-alignment regression and complete-prefix/error emulator cases. Its actual hardware runtime remains unverified. Deliverable: AzeraFirmwareRead-v2-USB.zip.

## Additional audit: version 3

The owner requested another audit before retrying. Version 3 initializes the two read buffers with different sentinel bytes so incomplete/no-op transfers cannot compare equal just because both retain the same initial fill. It also verifies invariant SG_REQ header fields after each read, explicitly aligns the OS-version structure, checks the first report flush, and treats final dump flush/close errors as failure.

The current ARM binary passed 17 full-prefix/error emulator cases, including new short-read, no-op read, request-header change, report-write failure and report-flush failure cases. The complete-prefix case verified each saved byte, final CRC32, relocated execution, and the last sector boundary. The strict-alignment regression now checks both loads and stores with the actual returned configuration sector. `source/validate_gui.py` exercised actual window-creation argument layouts and the WndProc Stop-button callback; cancellation prevented further raw reads. These simulations validate code behavior with mocked OS services, not actual display rendering or hardware timing. The PE parser confirms import/relocation structure and no parsing warnings.

Latest deliverable is AzeraFirmwareRead-v3-USB.zip. Earlier versioned ZIP files are retained. V3 has not run on hardware yet.
