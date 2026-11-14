Azera Touch Read - read-only settings snapshot
Run AzeraTouchRead.exe from the USB (DiskB) using the CE desktop. No installer is needed. It reads HKLM HARDWARE/DEVICEMAP/TOUCH and Drivers/Active, preserving value types and raw bytes, and copies only DiskA3/System/calib.cgf and calib.bak (each at most 4096 bytes). It saves a fresh Azera-touch-results/Run000000xx folder at the USB root. Older results are preserved. A missing calib.bak can be normal and is logged.

Run once BEFORE calibration. Then complete the original OEM calibration normally and run this tool again AFTER calibration; run a third time after a normal restart if possible. Bring back the new Azera-touch-results folder. Comparing registry and persisted files will show whether points changed and whether the live MaxCalError type mismatch exists.

This utility does not calibrate, change registry/files/drivers, open COM8, issue IOCTLs, hook OEM threads, or measure raw contact events. It only writes new files/folders on the USB. No touch sensitivity fix has been applied. Original car calibration must not be replaced with ROM reference points without a verified experiment.

Six actual ARM fixture cases passed, including relocation, existing-result preservation, wrong-drive refusal, oversized file refusal and disk-full cleanup. The executable has not been run on a physical headunit.
