# Private preserved-display-driver bootstrap

This is an isolated emulator fixture, not a deployed display driver. The ordinary host is unchanged: both the host hook and injector branch compile only under `CERF_AZERA_BRIGHTNESS_PEER` plus `CERF_AZERA_OAT`. Even that private host uses its ordinary replacement behavior unless `CERF_BRIGHTNESS_BOOTSTRAP_PE` is a nonempty path.

Build guest code with `python usb-sky-menu/source-replacement/build-brightness-bootstrap.py`. Output stays under `source-replacement/build/brightness-bootstrap/brightness-bootstrap.exe`; this is staged into the existing private injection band, not installed as a CE process or ROM module. Its 17 imported CE functions are checked against the reconstructed original kernel k.coredll exports, then bound by the existing `CeImportBinder` using the actual placed ROM export data. This avoids guessing coredll resolver addresses. The host uses the existing relocator and cold-boot replay machinery. No new MMIO or guest-stub-host hooks are required.

## Exact original driver change

Original reconstructed `ddi.dll` SHA256 is `b200e847bb93afa147e78748de043b2e6e56243ac269d6143126c0384bf0f241`. Original `nk.exe` SHA256 is `d42f52c9acf48e96f1957f1a632cc05447a6ad03e1189071c508e1c78299d616`.

The private injector makes exactly one eight-byte DDI code patch at `C08E391C..C08E3923`. It leaves the original TOC, e32/o32 headers, all other DDI bytes, original dispatch routines, primary display registration, and ExtEscape implementation intact. Therefore the driver is **preserved with a declared initialization wrapper patch**, not byte-for-byte intact.

The original four instructions are guarded before patching:

| VA | Word | Meaning |
|---|---|---|
| C08E391C | E52DE004 | Save caller LR on stack |
| C08E3920 | EB003F7B | BL C08F3714 |
| C08E3924 | E49DE004 | Restore caller LR |
| C08E3928 | E12FFF1E | Return |

The first two words become `E51FF004` (`ldr pc,[pc,#-4]`) and the private guest-entry address. The two original return words remain present but are unreachable through that wrapper. Neither overwritten instruction computes display state; the BL is a PC-relative call whose exact target is explicitly retained. The compiled entry saves callee-saved registers and caller LR, calls **C08F3714 with the same R0/R1/R2/R3 arguments**, retains the original R0 return, and returns to the original caller. It never calls the prebuilt body's `DrvEnableDriver` or GPE implementation.

Guest logs record the original enable result, returned dense pointer-array address/byte count, every original table index/function pointer, and equality of a complete table snapshot before/after bootstrap-thread creation. The compiled guest entry at preferred VA 00011000 calls the fixed original target through the literal C08F3714; that literal is not a HIGHLOW relocation. Entry instructions preserve argument R0/R3 and copy R1/R2 only to saved registers before the original call. Return result is retained in a saved register and restored to R0. Native proof must include these logs and the root-owned actual GetDC/ExtEscape probe. Merely reaching the stub or returning success from a shim does not prove the original driver path.

## Bootstrap and fixture gate

The worker waits for Azera CE6 GWES API set 81, maps the same existing prebuilt `cerf_guest.dll` from the legacy body MMIO window, applies ARM HIGHLOW/ABSOLUTE relocations, resolves its imports through the legitimate CE loader APIs, flushes code, and calls its DLL_PROCESS_ATTACH entry. It finds and calls only the body's `CDD_Init` to start shared-folder AFS registration. The body mapping is private to the bootstrap worker VM, confirmed by native diagnostics to be NK process00400002. Its display enable method is never invoked, and its synthetic display driver is never registered.

The MMIO mapping flags `PAGE_READWRITE|PAGE_NOCACHE|PAGE_PHYSICAL = 0x604` are independently confirmed in the actual prebuilt ARM stub at 10001D64..10001D6C (`mov r3,#0x600; orr r3,r3,#4`). Physical addresses are divided by 256 as in the existing mapper. See also [Microsoft's CE physical-mapping description](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms891349(v=msdn.10)).

After `CDD_Init`, the worker waits up to 60 seconds for both:

- `\\DiskB\\AZERA-BRIGHTNESS-PRIVATE.OK` containing exactly `AZERA-BRIGHTNESS-PRIVATE-V1`, with no newline.
- `\\DiskB\\AzeraUsbStartupProbe.exe`.

It then calls the real CE `CreateProcessW` directly and closes returned handles. The root runner also supplies its existing `GM-BRIGHTNESS-EMULATOR-ONLY.marker`. No host keyboard, mouse, autorun service, or task-manager pump is required; the root probe uses programmatic WM taps.

## Validation boundary and next run

Guest compile/link, original-import export verification, PE relocation validation, one-and-only-one window-base sentinel, and original wrapper/compiled call disassembly were checked. Host compilation and native execution are coordinated by the root and have not been run by this worker. In particular **AFS mounting from the mapped body's CDD_Init in the bootstrap NK worker is still unproven**; it is a narrowly scoped prototype using the same exported initializer, not a verified replacement for device.exe driver activation.

Root should freeze the DSS worker and these source files, include injector/new host source/guest binary/build producer pins, build the private host, then set the bootstrap PE path only in isolated brightness runners. Positive mode must leave `CERF_BRIGHTNESS_SUPPRESS_REPLY` unset. First require the declared initialization patch log, no `ddi.dll stub injected` log, original dispatch snapshot equality, FolderShare mounting, successful direct probe launch, and real original-driver getter/set/readback. Negative mode sets reply suppression to exactly `1`; SPI completion must continue and the original getter should report timeout1460 rather than hang in its infinite SPI completion wait.

If bootstrap fails, retain the logs as a prototype failure; do not replace ExtEscape or manually call brightness handlers to manufacture a positive result. Root-owned source/package gates continue to require actual original-driver positive and timeout reports.

## First native diagnostic correction

The root-owned first native run confirmed original enable returned 1 with R1=124 and R2=D33A6534, but the fixture incorrectly interpreted the output as DRVENABLEDATA. Original disassembly proves C08F37C4..37D8 accepts byte lengths 0x74, 0x78, or 0x7C; C08F37DC..37E8 copies that many bytes from original C08E2CD8 into R2. This is a dense 29/30/31-word function-pointer array. First words are C08F3130, C08F26C8, C08F2718, matching the native values exactly. The corrected snapshot compares every output word before/after bootstrap creation, including null entries and original optional final slots.

The first run had no probe completion and no emulator fatal. That table interpretation error suppressed preservation logging but did not gate CreateThread. The revised private fixture logs worker-entry/readiness (API81 and API17), CreateThread handle/error, MMIO allocation, raw body length, mapper failure stage, body attach, CDD_Init invocation/result, marker wait, and direct process creation. GetLastError is an additional verified original coredll import. A successful compile is not evidence that the first native stall was resolved; the root-owned rerun must identify the stage. No host source changed for this correction.

## MMIO failure diagnosis

The second root-owned run proved CreateThread succeeded, API81 became ready, and mapping the body header returned null/error87. The wrapper preservation check passed for all 31 words. The actual prebuilt stub uses exactly the same VirtualAlloc flags (0x2000, protection1) and four-argument VirtualCopy flags0x604, so there is no evidence supporting changing mapping flags. The diagnostic revision logs reserve and physical-copy separately, including the caller VM and exact callable addresses/operands. No mapping success is claimed yet.

A separate verified ABI correction changes FlushInstructionCache's current-process pseudo handle from desktop -1 to CE0x42: the actual prebuilt ARM stub uses `mov r0,#0x42` at100016F4 immediately before its flush call. This affects the later mapper cache flush and does not explain the earlier header failure. `GetCallerVMProcessId` is the seventeenth verified original export.

## Proven kernel import ABI correction

The third root-owned diagnostic run isolated the failure: VirtualAlloc successfully reserved D4510000, caller VM was NK process00400002, and VirtualCopy(D4510000,00F00100,4096,0x604) failed with error87. Its parameters exactly match the prebuilt stub. The private staged PE had bypassed CE's kernel-driver import remapping and bound user coredll explicitly. Original user coredll VirtualCopy400275EC handles PAGE_PHYSICAL through IOCTL010A0014. Original kernel k.coredll VirtualCopyC0067D74 instead invokes the legitimate kernel VM API through C00581A0. Original driver runtime calls already entered k.coredll at C00669xx.

The correction imports **k.coredll.dll** for this proven NK bootstrap context. The existing generic CeImportBinder supports arbitrary module names, so no generic binder or additional host edit is needed. Its resolution uses original k.coredll export metadata, never hardcoded replacements. The manually mapped prebuilt body has only one dependency, coredll.dll; its 65 named imports all exist in original k.coredll. This private manual mapper applies the same kernel-loader dependency remap to k.coredll using the legitimate LoadLibraryW/GetProcAddressW APIs. The prebuilt body bytes remain unchanged apart from the existing MMIO-base stamp and ordinary relocations/IAT binding. Build reports pin the original k.coredll and prebuilt body hashes and verify every import.

This addresses a concrete process-context ABI mismatch. Mapping/AFS/probe success still requires the root-owned native rerun. The source change remains scoped to the private guest bootstrap C and producer; host sources are unchanged for this correction.
