Azera splash diagnostic v3 - October 7, 2026

Use the special startup gesture to enter CE, with OEM applications stopped.
Run \DiskB\AzeraSplashCheck-v3\AzeraSplashCheck.exe and wait for collection.

New: Quarantine damaged v7
The physical v2 run found MatMessage.dll with a 249,856-byte directory size,
but ReadFile failed with premature EOF after 32,768 bytes. Its first 24,576
bytes exactly match v7; the next 8,192 differ. The full file was not copied.
This suggests file/filesystem damage; it does not prove a whole-disk failure.

This separate button requires the exact v7 directory size, matching first
24 KiB in the installed file and this run's partial USB capture, premature
EOF evidence, working logs, and no running UComH_New/HGAMedia processes.
It asks for confirmation because a complete USB backup is NOT available.
It renames the original in the same Isv folder to a fresh
MatMessage.damaged-v7-NNNNNNNN name. No bytes are replaced or deleted.
It rechecks the directory size and readable prefix after the rename.
The damaged original stays in the car, and the partial copy stays on USB.
If checks or rename fail, return the report; do not format the car drives.

After a successful rename, close the tool and restart normally WITHOUT
the special CE gesture. Check the OEM display and reversing camera while
safely parked. Recovery is not established until you check these in the car.
Do not reinstall the homebrew menu before they work.

Automatic capture and exact-known plugin quarantine are retained from v2.
Return the entire fresh Azera-splash-results\RunNNNNNNNN folder, including
report.txt and MatMessage-installed.dll even if that DLL is incomplete.

Start Hyundai media is now blocked while an active MatMessage.dll remains.
It inventories processes, starts the factory controller only if absent, then
rechecks whether that controller automatically started HGAMedia. It avoids
the duplicate-start race seen in the physical v2 log. If media is still absent,
it requests its start after the controller is observed. Process presence is
not proof of hardware readiness; a successful launch is not a guaranteed
usable OEM menu. Use a normal restart first after quarantine. No navigation
app, recovery flasher, process termination, or persistent boot changes occur.
OEM apps perform their normal controller/storage actions when launched.

Validation: compiled ARM fixtures plus original-ROM initial collection.
Physical damaged-file rename and display/camera recovery remain unverified.
