# Original CE USB removal ordering and private candidate

The original USBD invalidates pipes and retires their transfer storage before
calling clients with USB_CLOSE_DEVICE. A client worker polling a transfer cannot
use that late notification alone to protect its handles. This behavior was
confirmed in the backed-up ARM code and in actual CE with a synthetic pending
32 KB bulk read. The stock-USBD comparison uses the existing HCD short-read
candidate, keeping the USBD difference isolated.

The exact original is `analysis/firmware/os-extracted/fs/Windows/usbd.dll`,
SHA256 `1d0c1140be8a4cf4d512aae540797cb143140299e97cea9ea86da7cc5207a3d0`.
`HcdDeviceDetached` at C0633CA0 calls ClosePipe at C0633694 before the notification
dispatcher at C063480C. ClosePipe retires transfers and removes the pipe from the
device table. Client modules unload after notification. The dispatcher always
returns TRUE regardless of the individual client callback result.

`carplay-ce/build-usbd-detach-fix.py` rotates an existing 52-byte ARM span at
module RVA 3CC0 so notification runs before the pipe loop. It retains the original
return value, entry/unwind layout, module unloading and final object cleanup.
No section was added. Exact original/candidate hashes and surrounding ROM bytes
guard the operation. The original firmware and prior HCD candidate are unchanged.
The combined emulator-only ROM is
`carplay-ce/build/usbd-detach-fix/emulator-only-detach-fix.nb0`, SHA256
`3a34da9ddd1b9f8f2d2166d10265eb177ebd2158dd2c1e2498f5625ec590d445`.
It contains the prior HCD RX fixes as well as this USBD change. It has not been
installed on a car.

An additional ownership detail matters: original ClosePipe returns the HCD's
status *after* removing and retiring the USBD pipe. In the native unplug test it
returns FALSE for both pipes even though their still-allocated free-list markers
have become DEADDEAD. Retrying those consumed handles would be incorrect. This
probe inspects those markers only within the notification, before final device
cleanup. It is not a generic arbitrary-pointer validation technique. Production
cleanup must handle this version-specific consumption behavior explicitly.

The Microsoft removal contract requires clients to process USB_CLOSE_DEVICE;
see [LPDEVICE_NOTIFY_ROUTINE](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms902162(v=msdn.10)).
The specific ordering and return-value findings above come from our original
binary and execution evidence, not a claim that this documentation specifies
their implementation.

## Current evidence

`tests/validate_usbd_detach.py` executes original and candidate USBD instructions
for 128 lifecycle combinations, 18 cases where HCD ClosePipe returns FALSE, and
two null-device cases. It checks reentrant client cleanup, balanced locks,
single frees, notification before transfer retirement in the candidate, and
module unloading after callback. No reads of freed storage were observed in
these valid flows. Allocation, OS calls and HCD actions are explicit fixtures.

`tests/run_usbd_detach_native.py` builds a private CE DLL and executable, verifies
their imports against original coredll, registers only the synthetic
05AC:12AF:7FFE identity, submits a pending read and disconnects the emulated host
port. Three actual CE runs pass:

- Stock USBD: the pipe is already invalid at notification. The probe avoids
  dereferencing its retired transfer.
- Early notification: the transfer object is live; status and CloseTransfer
  work inside the callback, and both pipe objects retire there. The HCD has
  already completed the transfer with error 0x101; this is not successful data.
- Early notification with concurrent polling: the worker performs 173 actual
  IsTransferComplete calls, then the callback stops and joins it before handle
  cleanup. Buffer guards remain intact and the self module pin is released.

All three finish without post-dispatch CE exceptions, restore the private
configuration preference and remove their private client registration.
`verify-usbd-detach.py` checks source/binary pins, raw guest reports, boot logs,
the exact permitted ROM delta, original firmware and the five other host hashes.
Authoritative aggregate: `carplay-ce/build/usbd-detach-fix/checkpoint.json`.

```
python carplay-ce/tests/validate_usbd_detach.py
python carplay-ce/tests/run_usbd_detach_native.py --isolated-host
python carplay-ce/tests/run_usbd_detach_native.py --early --isolated-host
python carplay-ce/tests/run_usbd_detach_native.py --early --polling --isolated-host
python carplay-ce/verify-usbd-detach.py
```

Run native probes serially. The helper refuses an already-running CERF host.
The existing thirteen-mode USB/control/provider aggregate verifier also still
passes; those earlier modes use their original tested ROMs and do not constitute
a full regression of this new combined ROM.

## Remaining integration

This is a stack prerequisite and isolated lifetime probe. It is not the
production receiver DLL. The receiver needs an explicit device/module owner,
early-notify capability guard, worker quiescence, consumed-handle retirement,
epoch isolation, reconnect and application lifecycle integration. The production
CE IO adapter now has the separate quiescence/callback cleanup path described
below. The enclosing receiver module owner is still unfinished; do not infer
whole-device unexpected-unplug support from the isolated probe.

Full candidate regression, compatibility with other original USB clients,
physical unplug timing, real credentials/accessory authentication and complete
CarPlay session/video/audio/touch remain required. No physical device or native
CarPlay session was tested.

## Production IO handoff — November 14

`cp_ceio_quiesce` reserves cancellation state 2 for early-removal handoff without
changing the 69,884-byte context layout. Active transfer calls retain ownership
for the callback instead of aborting from the worker when they observe this
state. No payload is published from a retained call. Ordinary cancellation
cannot downgrade quiescence. Normal timeout/cancel behavior remains separate.
The owner must stop issuing work and join the worker before callback cleanup;
setting the flag alone is not a join or a substitute for patched stack lifetime.

`ce-usbd-detach.c/.h` supply a firmware compatibility guard and serialized
callback retirement. The guard checks the early patch, this version's ClosePipe
prefix and relative function-table addresses before permitting the path. Stock,
altered or unavailable modules are refused. The guard is for trusted CE loader
objects, not for authenticating arbitrary code or making arbitrary pointers safe.
The callback helper retires a completed transfer and recognizes a consumed pipe
when original ClosePipe returns FALSE. An incomplete transfer or unconsumed close
retains state. Such state must stay pinned and must not be passed to native APIs
after the callback returns. No new heap allocation or cache tier was introduced.

The IO ARM suite now has 17 groups, including six handoff boundaries: bulk
submission, completion polling, sleeping, status, abort and closure. A separate
six-group lifetime suite checks the firmware guard, exclusive access, unsupported
stack refusal, failed/incomplete transfer retirement, consumed/unconsumed pipe
results, repeated detach and a new-epoch rebind. A repeated detach initially
poisoned an already-clean context with RETAINED; that issue was fixed and is now
covered. Native CE also executes the production IO read and lifetime helper:
the pending read returns RETAINED, the worker joins, callback cleanup empties its
owned handles/device, and the caller's entire read buffer stays unchanged.

```
python carplay-ce/tests/run_usbd_detach_regressions.py
```

This serial runner refreshes original/candidate ARM evidence, the lifetime fault
suite, the original CE runtime IO test, stock/early/polling USB probes, and the
production-adapter unplug probe before running both verifiers. Current results
and hashes are in `build/usbd-detach-fix/checkpoint.json`.

The final production-adapter run is `usbd-detach-early-1794664115955712600`.
All four USB lifetime modes and the separate native CE runtime IO test pass.
The complete thirteen-mode USB/control/provider regression was rerun with the
changed IO source and passes, including its expected original-driver short-read
failure. Its authoritative report remains
`analysis/emulator-tools/carplay-usb/build/checkpoint.json`. Those thirteen modes
retain their tested original/HCD-only ROM selections; only the four unplug modes
exercise the USBD ordering comparison. This does not establish full combined-ROM
compatibility with every factory client.

The IO verifier also had an obsolete requirement that local NOTICE equal the
upstream file byte for byte. Local NOTICE already retained the complete upstream
notice and appended the lwIP attribution. The verifier now checks the full
upstream prefix while preserving that addition; LICENSE still requires exact
equality. No notice or license text was removed.
