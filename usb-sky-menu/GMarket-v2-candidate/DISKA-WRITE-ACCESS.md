# DiskA write access and relocated Bluetooth fallback

Run GMarketManage.exe in CE recovery and select Install / Repair. It checks the partition identity, temporarily clears the partition READONLY bit if set, and verifies staging. If staging fails, it attempts one guarded DismountPartition / MountPartition and retries. All manager files are on USB or DiskA3; live factory processes block this action. It does not format, issue raw sector commands or create writable.cgf. A failed remount stops activation.

The new remount is a hypothesis for a filesystem restriction surviving the partition-bit check. Microsoft documents that MountPartition loads a filesystem on a partition. This does not prove the physical cause or guarantee the workaround will fix moviNAND writes. General PC diskpart commands are not applicable to this CE device. No verified MMC hardware-unprotect command was found for this driver, so none is guessed.

If DiskA still fails, the manager deploys and verifies DiskA3/GMarketBT. The fallback includes a derived factory AutoStartUp.exe pointing to the unmodified controller copy, that controller's same-directory XML with only PATH_Bt redirected, a derived supervisor pointing to the relocated owner, the derived Bluetooth owner and its dependencies. Original AV/navigation paths and Bluetooth resource/data paths are retained. The AutoStartUp copy skips the factory .up replacement handoff so it cannot replace the relocated controller from the original update path.

HKLM/Init/Launch100 is the single startup entry replaced last, after payloads and Homebrew hook verify. The original value is saved at DiskA3/GMarketRecovery/InitLaunch100.original.bin. Other Init entries and dependencies are retained. Unknown startup values, controller bytes, factory XML or original-owner backup block activation. No parallel original controller or supervisor is started. Failed registry activation attempts rollback and remove the Homebrew hook.

GMarketRelocate.exe is the same manager under a dedicated name. Its Install / Repair directly stages this fallback without trying writes to DiskA. This is available as a backup route on the same USB.

Quarantine/Uninstall restore the original startup value when the original DiskA Bluetooth owner is exact. If that owner is missing or unknown, recovery restores an original owner on DiskA3 and retains the redirected stock chain, avoiding startup at a missing executable. Recovery files are retained.

The checker recognizes and verifies an active relocated installation. Copying the supplied ManualCopy/DiskA3/GMarketBT directory alone does not activate startup; use the manager to preserve and verify the registry value.

Diagnostics revision 6 records remount, staging, fallback verification, startup registry readback and rollback. Tests cover byte corruption, remount refusal, missing owner, configuration/registry differences and failed registry persistence. Original-ROM native tests cover actual registry activation/restoration and a relocated supervisor starting exactly one owner with working IPC, using a synthetic UComH window. They do not prove a full car restart, physical audio or hardware read-only removal.

References:
- https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms891387(v=msdn.10)
- https://learn.microsoft.com/en-us/previous-versions/windows/embedded/aa517924(v=msdn.10)
- https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms891941(v=msdn.10)
- OEM traces: AutoStartUp 0x11B90 and 0x11EB8; UComH_New 0x19878, 0x198B8 and PATH_Bt 0x15E40; HGaPcomH 0x11E68.

## Relocation evidence collection

GMarketRelocate.exe includes Collect report and Logging ON. Runtime logging defaults ON with USB connected at startup and OFF without it. Unplugging USB stops runtime writes. Logging OFF saves a manual override; Logging ON clears it. Restart with USB connected after changing the setting or reconnecting USB. Logs remain internally and Collect report exports them; this does not trace stages before those components are reached. Use it after a failed normal startup, before stopping the remaining Hyundai processes if possible; it does not install, launch factory programs, change startup values, remount storage or change runtime logging. Install/Repair automatically captures before/after snapshots even when a guard refuses installation. Recovery diagnostics are independent of Logging ON/OFF.

Snapshots enumerate every HKLM Init value (including Launch entries and binary Depend entries), Loader and the moviNAND profile, preserving registry types and raw bytes. They record the source and copied XML, startup-value backup, original/copy executable identities, byte comparisons, API errors, live process IDs/parents and UComH/owner bridge window presence. Registry reads are bounded to 128 values per key and 4096 bytes per value; unavailable or oversized information is explicitly recorded.

The collector saves readable XML and startup backups as uniquely named .collected-XXXXXXXX.bin files beside the report, mapped back to source paths in the report. Existing Homebrew runtime logs are collected up to 16 entries, 256 KiB per file, 32 exported files and 4 MiB total per operation. Large/unreadable files are reported and retained. Full executable identities are checked without exporting redundant binaries. Missing logs, USB presence and the manual disable marker are explicit; file/registry presence alone is not evidence that boot actually executed a component.

Keep the GMarket-install-XXXXXXXX.txt and its .collected-* and .evidence-* files together on the USB. Returning only the text report loses the source configurations and runtime evidence. If USB report creation fails during maintenance, recovery storage remains the existing fallback; a standalone collection does not create internal directories.
