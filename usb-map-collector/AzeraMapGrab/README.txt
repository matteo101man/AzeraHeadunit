AZERA PRIMARY MAP COLLECTOR v1

1. Copy the AzeraMapGrab folder onto the root of your working USB.
2. On the headunit's Windows CE desktop, open:
      My Device > DiskB > AzeraMapGrab > AzeraMapGrab.exe
3. Run it while parked, using the same reliable power setup as the earlier dumps.
4. Wait for copying AND USB readback verification to finish. Stop copy cancels
   between file operations and retains incomplete output.
5. After the final dialog, bring the USB back to your PC and copy the entire
   Azera-map-backup folder into the AzeraHeadunit project folder.
   Bring this folder back even if the program reports an error.

Purpose
-------
Copies exactly this internal file, without modifying it:
    \DiskA2\MAP\MAPDATA\NA_LE.hafp

The numbered .hafp01/.hafp02/.hafp03 files and other map files are NOT copied.
Only their filenames, sizes and attributes are listed in report.txt.
This does not install software, change firmware/registry, unlock storage,
use driver commands, or start a Hyundai update.
Launch it manually; keep its executable name AzeraMapGrab.exe.

Output
------
Each run creates a new folder without overwriting earlier backups:
    \DiskB\Azera-map-backup\Run00000001\
        report.txt         Error details, map file listing, byte count and CRC32
        NA_LE.hafp         Present after successful copy and readback verification
        NA_LE.hafp.partial Retained if a started copy or verification fails/stops

The program checks available USB space against the source file size plus 1 MB.
File size is not known until the program runs on the headunit. Only the small
collector needs to fit initially. If the USB is too full, the report explains it.
Progress counts are hexadecimal bytes. Verification reads back the copied file
and compares its size and CRC32 with the bytes read from the internal source.

If the source is missing
------------------------
It will say NA_LE.hafp was not found, and save the exact error and numbered-map
listing. It does not rename another file or pretend it is the missing map.
If it is locked, full, interrupted or unreadable, keep the report and any partial
file. A partial file is not a confirmed complete backup.

Validation
----------
Built for ARM Windows CE, with no additional runtime. All imported APIs were
checked against your original firmware. Actual ARM machine-code tests passed
20 cases including success, relocation, missing/locked source, full USB,
short writes, read errors, corruption, cancellation and existing backups.
This new collector has not yet been run on the physical headunit.
