# Original HCD active-abort DMA leak and private fix

The native three-connection owner test exposed a repeatable original-driver
memory leak. Each pending 32 KB read followed by unplug leaves 32 KB allocated
in the HCD's normal DMA pool. The third read is refused with no transfer handle
and GetLastError zero. This is independent of the owner successfully releasing
its USBD handles, worker, event, notification cookie and module reference.

Read-only snapshots under the original allocator's critical section show:

| Before read | Original free bytes | Original used bytes | Fixed free bytes | Fixed used bytes |
| --- | ---: | ---: | ---: | ---: |
| 1 | 94,208 | 0 | 94,208 | 0 |
| 2 | 61,440 | 32,768 | 94,208 | 0 |
| 3 | 28,672 | 65,536 | 94,208 | 0 |

Final fixed-driver cleanup also returns 94,208 free bytes and zero used bytes.
Each fixed read is submitted once and remains pending until unplug; there is
no automatic retry, smaller read or relaxed acceptance criterion.

## Code and byte changes

In the exact original `musbhcd.dll`, SHA256
`0e496a0cae94b90eacbc0eed20f945917db2af962226f5562569d21d54fd5449`,
AbortQueue C08C75AC deletes queued transfers but only aborts/completes and clears
the active transfer at pipe+6C. It omits the virtual deleting destructor used by
normal completion and explicit single-transfer abort. The transfer's destructor
chain C08C7064 → C08C92C0 → C08C8828 releases its descriptors and DMA buffers via
the allocator free function C08CB958. Losing the active pointer loses those
allocations even though the upper USBD transfer reports completion.

`carplay-ce/build-hcd-abort-fix.py` replaces 76 bytes at RVA 7614. It retains
Abort → Sleep(2) → Complete, calls the same virtual deleting destructor with
delete flag 1, then clears active/busy state. Redundant getter calls are replaced
by the same field load. All three original caller classes' vtables are guarded
to use the exact pure getter at C08C7384 (`ldr r0,[r0,#64]; bx lr`). The existing
entry, register saves, stack layout, unwind region and module/ROM size remain.
No new code section or newer ARM instruction is introduced.

The private combined ROM retains the earlier HCD short-read/DMA-mode and USBD
early-notify changes. Only the new 76-byte interval differs from that prior ROM.
It is `carplay-ce/build/hcd-abort-fix/emulator-only-abort-fix.nb0`, SHA256
`d3a0a144cca692f2a99e11cbbb50da1e77956416b429017c678a1d66a6438b29`.
Original firmware, the prior candidate and five other emulator executables are
unchanged. This image has not been installed on a headunit.

## Validation and scope

`tests/validate_hcd_abort.py` executes the actual original/candidate AbortQueue
instructions and real deleting/base destructor chain. Its 180 combinations span
three pipe classes, zero through four queued transfers, optional active transfer,
optional setup allocation and zero/one/three descriptor nodes, each for three
cycles. Original active-transfer leaks are reproduced. The candidate frees every
transfer, descriptor and DMA allocation once, with balanced locks and no reads
of freed storage. OS, controller abort/completion and allocator-free boundaries
are explicit fixtures; the native proof independently observes the real allocator.

Actual CE native runs preserve all three comparisons: stock USBD guard refusal,
the old HCD's DMA depletion/third-read failure, and successful three-read reconnect
with the new candidate. Source, guest binaries, raw reports, boot logs, exact ROM
delta and original/other-host hashes are checked by `verify-owner.py`.

```
python carplay-ce/build-hcd-abort-fix.py
python carplay-ce/tests/validate_hcd_abort.py
python carplay-ce/tests/run_owner_native.py --dma-fix --isolated-host
python carplay-ce/verify-owner.py
```

`tests/run_owner_regressions.py` serializes the owner ARM, HCD ARM and native
comparisons, preserving the old driver's nonzero exit as an expected diagnostic.
Authoritative aggregate: `carplay-ce/build/owner-tests/checkpoint.json`.

The native peer is synthetic; no actual phone, credential, CarPlay media/session,
physical DMA timing or car hardware was tested. The earlier thirteen-mode
USB/control/provider checks used their earlier ROM selections. Broader native
protocol regression on this new combined ROM, other factory USB clients, full
receiver/app ownership integration and physical acceptance remain required.
