# Azera generated-file cleanup audit

Audited November 15, 2026, 12:01 PM Eastern; candidate metadata sealed at 12:06:58 PM Eastern. This is a read-only audit and cleanup-script delivery. **No cleanup-target deletion, download, SDK reconfiguration, commit or push was performed.** The audit's temporary uncompressed inventory was replaced by its verified gzip copy.

## Usage

From the project folder:

```bat
Cleanup-Azera-Generated-Files.bat
Cleanup-Azera-Generated-Files.bat /dry-run
```

Both commands only preview. Review `maintenance\cleanup-audit\manifest.json` and the preview. To explicitly perform the listed deletions later:

```bat
Cleanup-Azera-Generated-Files.bat /delete
```

Keep the BAT and `maintenance\cleanup-audit` together. No administrator privileges are needed. Run after builds and native CE tests finish. The active Android emulator can remain running because its paths are excluded. The older `Cleanup-AzeraHeadunit.bat` is a different, pre-existing tool; this audit neither changed nor validated it. Use the new BAT for this measured list.

## Measured scope

The inventory inspected **356,365 files totaling 54,171,174,100 logical bytes (54.17 GB / 50.45 GiB)** across this project and `D:\AzeraEmulators`, excluding Git internals and this audit's own output. No enumeration errors were recorded. A Swift `.build\release` reparse point was skipped without traversing it. `D:\iOS-research` was deliberately left untouched and is outside cleanup scope.

**Proposed reclaim: 5,063,938,888 bytes (5.06 GB / 4.72 GiB).** Actual disk space recovered can differ because logical file sizes do not account for filesystem compression, hard links, sparse allocation or cluster rounding. Already missing or changed targets reduce the eligible amount.

| Included category | Exact targets | Logical bytes |
|---|---:|---:|
| Older emulator MSBuild intermediate directories | 8 | 3,247,469,288 |
| Unpinned generated private/emulator-only test ROM files | 51 | 1,120,832,508 |
| Unpinned old test `collector.elf` / `collector.o` files | 343 | 692,206,764 |
| Project Python bytecode files, outside dependency environments | 371 | 3,430,328 |
| **Total** | **773** | **5,063,938,888** |

The exact 773 paths, reasons, sizes, file counts and 14,636 file/directory metadata records are in `manifest.json`. There are no deletion wildcards. These eight full intermediate directories are included:

| Directory beneath `analysis\emulator-tools` | Bytes |
|---|---:|
| `brightness-obj` | 405,594,498 |
| `carplay-obj` | 406,228,200 |
| `carplay-composite-obj` | 407,402,809 |
| `microphone-obj` | 405,507,078 |
| `parrot-obj` | 406,362,486 |
| `radio-obj` | 405,739,136 |
| `speech-trace-obj` | 405,031,810 |
| `vehicle-obj` | 405,603,271 |

The corresponding source and host output trees remain. For example, `build-carplay-usb-host.py` passes `carplay-obj` as MSBuild `IntDir` and `carplay-host` as the separate `OutDir`. Removing IntDir forces recompilation but leaves the executable, input source and validation result intact. No current JSON report found by the targeted reference search mentioned these object directories.

The remaining ROM/linker candidates are individual files within old `analysis\prototypes\usb-startup` fixtures. The test runners create and populate new per-run directories, generate patched ROM copies from retained build inputs, and compile `collector.c` into linker/object files before packaging the retained executable. These files are regenerable; patched ROMs are not claimed to be byte-identical to each other. Logs, shares, C source, EXEs, DLLs, screenshots and validation JSON remain even for these older runs. Historical local validations that hash a deleted intermediate will require regeneration to replay; their recorded evidence is retained.

## Dependency review and preserved data

The reference pass inspected **5,730 source/evidence/report files**, including applicable tracked text files and local validation, manifest, checkpoint, result and report JSON outside per-run USB fixtures. It identified **298 referenced top-level USB-startup directories** (including build/support folders). Their ROM/linker files are excluded; disposable Python bytecode remains eligible. `dependency-review.json` records the reference files, preserved names and the file(s) that reference them. Self-references inside an obsolete fixture do not make its generated intermediates current; external references do. All proposed files were checked against Git's tracked paths.

Large measured locations are not necessarily waste:

| Preserved location | Logical bytes | Reason |
|---|---:|---|
| `analysis` | 20,986,094,059 | Includes tools, firmware, research and evidence, plus the selected subset above |
| `analysis\prototypes\usb-startup` | 9,346,135,018 | Many referenced tests and retained evidence; only selected ROM/linker files included |
| `D:\AzeraEmulators\avd` | 6,144,263,400 | Active Android emulator data |
| `D:\AzeraEmulators\sdk` | 5,122,740,912 | Installed build/emulator SDK |
| `phone-bridge` | 5,009,645,103 | Includes required ESP toolchains and prior integration artifacts |
| `My Device` | 4,122,893,233 | Original captured device state |
| `usb-sky-menu\source-replacement\build` | 2,205,355,337 | Current/historical validated UI build artifacts; not proven obsolete |
| `D:\AzeraEmulators\ios-tools` | 2,081,505,960 | Required tools and completed Xcode download |
| `D:\AzeraEmulators\downloads` | 1,356,419,601 | Complete SDK/emulator installation archives retained for offline recovery |
| `D:\AzeraEmulators\audio-backend-15261927` | 1,019,805,908 | Confirmed running emulator backend |
| `D:\AzeraEmulators\usb-audio-runs` | 560,175,533 | Current audio/native runs retained in full |

In particular, preserve:

- `D:\AzeraEmulators\ios-tools\Xcode_27.1.xip`: **2,027,369,056 bytes**, matching its existing completion metadata. It was neither downloaded nor altered. The existing metadata records SHA-256 `038ad29cc2cd87e7762aac596833943000fd3d5fb64be530e2ecdbe5449cd660`; this audit verified the size and metadata, not a fresh archive hash or Apple signature.
- All of `D:\iOS-research`.
- Both `D:\AzeraEmulators\usb-audio-runs\usb-phone-preview-1794760587846107800` and `D:\AzeraEmulators\usb-audio-runs\usb-audio-lifecycle-1794760888157926000`, plus every other D: run, source tree, host and object directory. The main chat is implementing CarPlay there concurrently.
- Original firmware, all `Azera-*-backup` folders, maps, `My Device`, device captures, Git data and tracked evidence, credentials and pairing state, CE ROM bases and current patched-ROM build inputs.
- SDKs/toolchains, installed Python environments, PlatformIO packages, Swift dependencies, emulator host binaries, host-specific source variants, current `carplay-ce\build` and integration-lab artifacts.
- Old test voice-data copies, screenshot collections and other uncertain caches; deletion dependencies were not sufficiently established.

No `.part`, `.partial`, `.crdownload` or `.download` files were found in the inventory. Despite its name, `ios-cache` contains recorded sample evidence, not just disposable installer cache, and is retained. Broad SDK/cache removal would reclaim more space but would compromise reproducibility or active work; it is excluded.

## Script safeguards and limits

The BAT defaults to `DryRun`; only `/delete` enables removal. The helper also checks the sealed manifest SHA-256 and refuses edited or regenerated lists until a new audit is reviewed and resealed. PowerShell uses `Remove-Item -LiteralPath`, never cross-shell enumeration or deletion. Before removal it validates canonical absolute paths, explicitly allowed generated roots, every ancestor, and all descendant metadata. Workspace roots and reparse points are rejected. It compares the complete file/directory set, sizes, modification and creation timestamps, and attributes with the sealed manifest. New or modified entries cause a skip. The final snapshot also checked file sizes and modification times against the original scan.

Git tracked paths are refreshed at execution. Source/evidence references are reread, along with newly created current `integration-lab`, `carplay-ce\build` and top-level `analysis\emulator-tools` JSON manifests; newly referenced old ROM/linker runs are skipped. Active compiler/CE processes or command lines referencing a target cause a skip. Every target file must open without read/write sharing; those handles remain held through deletion, so ordinary in-use files are rejected. Safety checks are repeated immediately before removal. A skip returns exit code 2 and does not stop independent eligible targets. This is not a transactional rollback mechanism: successfully removed targets stay removed if a later operation fails.

The list is a dated snapshot, not a standing cache policy. It never expands automatically. Future dependencies in new locations or references hidden in unrelated formats may not be discoverable; rerun the dry-run and review before using a stale audit. Avoid starting builds/tests during deletion. Reparse and metadata checks reduce filesystem races but cannot make arbitrary concurrent directory mutation atomic. The audit does not claim deletion was tested on real project files.

## Deliverables and verification

- Root `Cleanup-Azera-Generated-Files.bat` and `Cleanup-Generated.ps1`: preview/delete entry points.
- `manifest.json`: static exact allow-list with sealed metadata.
- `dependency-review.json`: reference trail, skipped reparse point, scan totals and preserved fixtures.
- `inventory.json.gz`: compressed original read-only file inventory (paths, logical sizes and modification times).
- `scan.py`, `prepare_manifest.py`, `snapshot_manifest.py`: audit reproducibility tools, not required by the BAT. Regenerating a manifest requires a fresh review; these scripts are not called by cleanup.
- `dry-run.txt`: actual Windows BAT/PowerShell preview results. Final result is recorded after validation below.
- `verify-guards.ps1` and `guard-checks.txt`: read-only guard checks. They accept an unchanged candidate and reject root/out-of-scope paths, altered timestamps/entry sets, an active compiler, a process referencing a target, and an exclusively locked file. No removal branch is invoked.

The busy-process preview is retained in `dry-run-busy.txt`: all 773 targets were skipped because a linker was present in the process snapshot (0 eligible bytes). A new preview was then run after the linker exited. This demonstrates conservative active-build refusal; the helper does not stop processes.

Static verification also passed: the sealed manifest digest matches, all targets are unique and non-overlapping, target metadata sums equal the reported byte total, every target is on C: (all D: work is preserved), and the compressed inventory contains the original 356,365 records with no scan errors. The complete audit package is approximately 10.6 MB.

Final Windows BAT dry-run completed successfully (exit 0): **773 eligible targets, 5,063,938,888 eligible bytes, 0 skips**. All 773 operations were `WOULD DELETE`; no `DELETED` operations occurred. The protected Xcode archive size and both pinned native run directories were rechecked after the preview.
