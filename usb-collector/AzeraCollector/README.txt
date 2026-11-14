AZERA USB COLLECTOR v1

Purpose
-------
Collect the missing Windows CE platform information from your Azera head unit.
This utility reads internal files and selected registry/storage information.
All created files and directories are on the USB drive named DiskB.
The bulky map drive DiskA2 is excluded from file copying. Only Windows and
Program Files are copied; DiskA2 may appear in small volume/storage metadata.
It does not install software, change registry settings, format drives, issue
driver IOCTLs, or flash firmware. File copies are not a full flash backup.

How to run
----------
1. On your PC, extract AzeraCollector-USB.zip.
2. Copy the AzeraCollector folder onto the root of the USB that already works
   with your head unit. Leave ample free space for readable Windows files.
   The resulting path on the unit must be:
       \DiskB\AzeraCollector\AzeraCollector.exe
3. With the vehicle parked and reliable power, enter the Windows CE desktop
   using the method you have already used. Open My Device, then DiskB,
   then AzeraCollector. Double-tap AzeraCollector.exe.
4. Allow collection to finish. A progress window shows the current operation.
   The Stop collection button ends collection and retains partial results.
5. After the completion dialog, close the dialog and return the USB to your PC.
   Copy the new Azera-platform-backup folder into your project folder.

Results
-------
Each run creates a new numbered directory, such as:
    \DiskB\Azera-platform-backup\Run00000001\
It contains:
    report.txt       UTF-16 text: OS version, available memory/volume metadata,
                     Storage Manager structures where supported, selected
                     HKLM registry branches, copy errors and final counts.
    Windows\         Readable files copied from \Windows, including subfolders.
    Program Files\   Readable files copied from \Program Files, if present.

Registry coverage: HKLM\Drivers, HKLM\Init, HKLM\System\StorageManager.
Registry values and storage structures are recorded as raw hexadecimal data
so they can be decoded without guessing platform-specific field meanings.
Counts and version numbers in the report are hexadecimal.

Files that are locked, absent, too large for available space, or exposed only
as ROM modules may not copy. Those failures do not mean the head unit changed.
An interrupted copy may leave an incomplete file; keep it and the report.
Earlier result directories are not overwritten.

Compatibility and first run
---------------------------
This is an ARMv4T Windows CE GUI executable (PE machine 0x1c2), built for the
ARM platform inferred from your supplied unit files. It uses coredll.dll and
has no scripting or third-party runtime dependency. It must run on the head
unit, not on the PC. Its USB launch check requires the unit's DiskB drive name.

The actual ARM code passed emulator tests for normal copies, locked files,
relocation, existing backups, cancellation, a full USB, and a wrong launch
drive. The head unit's actual OS loader and APIs have not yet been tested.
If the unit reports an invalid application or missing function, record the
exact message. If a progress window appears but collection cannot complete,
press Stop and retain the output. A hardware trial remains necessary.

Launch this EXE manually. Keep its name AzeraCollector.exe; do not rename it
install.exe or feed it into the factory updater. The next step toward homebrew
firmware is analyzing these results to identify the actual OS and drivers.

Build/source records remain in the project under usb-collector/source.
