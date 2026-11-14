Azera splash diagnostic / limited repair v1

Open the CE desktop using the working FM/AM startup-button method. Run:
\DiskB\AzeraSplashCheck-v1\AzeraSplashCheck.exe

It immediately saves a new report under:
\DiskB\AzeraSplashCheck-v1\Azera-splash-results\RunNNNNNNNN\report.txt
Keep the entire new Run folder. The report is UTF-16; numeric values are hexadecimal. No installer is needed.

1. Let the initial collection finish. It checks whether the real DiskA3\Isv\MatMessage.dll is present and is exactly one of our v7/v8/v9/v10 plugins. Choosing NO in the old installer only selected uninstall; a second YES confirmation was required. This tool checks the actual file.
2. If a known plugin is still present, choose Disable known homebrew and confirm YES. It requires complete process information and HGAMedia not running. It writes and reads back a verified USB backup, verifies the source again, then renames only the exact known plugin to a fresh MatMessage.disabled-NNNNNNNN file in the same internal folder. It does not delete it. If locked, unknown, changed, unreadable, or logging/backup fails, it refuses the rename. Do not force-stop OEM processes to bypass a refusal.
3. Close the tool, restart normally without holding the CE buttons, and check the OEM display and reversing camera. A verified quarantine is not proof that the splash fault is fixed. Do not reinstall Homebrew before checking.
4. If no known plugin is present or the display remains stuck, reopen CE and run this tool again. Choose Log for 90 seconds, wait for its completion status, then close. Return all new Run folders.

Show existing Hyundai window is an optional temporary attempt: it requires a verified running HGAMedia process and a suitable existing top-level window. It submits an asynchronous show/raise request, logs the result, and does not start or restart processes. It may help with a hidden window; it cannot repair a crashed OEM application or promise a reversing-camera fix. Special CE startup may intentionally bypass OEM processes, so no running HGAMedia in that mode does not itself prove a startup failure.

The report contains process/PID snapshots, foreground and window-tree information, storage/memory/screen information, internal directory listings, startup-flag presence, selected original-file size/CRC32 comparisons against the supplied backup, and read-only startup/display/storage registry values. A difference from a supplied backup is not automatically corruption; no differing OEM file is replaced. Logs in special CE boot cannot reconstruct a previous failed normal boot.

This tool does not flash firmware, reset OEM settings, write registry values, change drivers/partitions, send vehicle/controller commands, delete files, start update/recovery programs, or terminate processes. The only internal file change is the separately confirmed exact known-plugin rename. USB results are fresh and old runs remain untouched.

Validation: 27 compiled ARM filesystem/process/window/error/cancellation cases; 44 imports resolve in recovered COREDLL; initial collection completed using the unchanged original CE ROM in a disposable emulator USB share, including actual Toolhelp/process/registry/window APIs. The physical splash fault is not reproduced or repaired in that emulator test. Physical operation remains untested.
