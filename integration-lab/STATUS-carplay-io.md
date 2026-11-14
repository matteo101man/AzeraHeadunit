# CE owned USB transfer layer

`carplay-ce/ce-io.c/.h` implement the receiver's CE-specific control/bulk transfer
component. It calls the verified original USB_FUNCS indexes, copies the table
and asynchronous setup/payload buffers into a fixed69,884-byte context, supports
the upstream vendor exposure request C0/52/0000/0004/0001, and uses the published
CE SET_INTERFACE entry16. Bulk writes terminate packet-size multiples with one
ZLP only after the preceding transfer has completed and closed.

Reads/control IN copy to caller storage only after successful completion and
closure. Partial/error writes are not retried. Timeout/cancellation initiates
asynchronous abort, waits up to500ms for completion, and retains transfer,
buffers, pipes and API table if cleanup remains unresolved. Failed transfer or
pipe closures retain ownership too. Explicit close/reap can accept a later
completion and permit a new epoch. Internal-buffer aliases, bad descriptors,
oversized counts, invalid deadlines, busy calls and raw standard configuration
changes are refused. Exposure and alternate-setting changes refuse open pipes.

Validation:

- `python carplay-ce/tests/validate_ce_io.py`:16 ARM groups,40 full-byte writes
  across8/16/32/64/512-byte packet sizes, exact read/control flags and payloads,
  open/status/partial/close/abort faults, cancelled delivery at issue/status/close,
  tick wrap, retained cleanup/rebind, caller-buffer bounds and NTB codec chaining.
  The function-table addresses match the original usbd.dll bytes, including
  vendor transfer C06323E8 and SET_INTERFACE C0633918.
- `python carplay-ce/tests/run_ce_io_native.py`: all15 fields pass under the
  original CE ROM loader/runtime, with real clock, Sleep and interlocked APIs.
  Checks expose/alternate requests, bulk+ZLP, exact1514-byte Ethernet payload
  through production NTB framing, timeout suppression, unresolved abort and late
  reap, failed transfer close, epoch reuse refusal, partial-write refusal and
  control-request buffer retention. Run:
  `analysis/prototypes/usb-startup/carplay-io-1794639727971286200`.
  Terminal completion observed; no private exceptions/fatal errors. All12 imports
  resolve in the original ROM.
- `python carplay-ce/verify-io.py` checks current source and proof identities.

**Both suites use explicit USB API/device fixtures.** The native suite proves
the CE loader/runtime and ARM ABI for this transfer component, not an original
HCD transaction, native descriptor claim, phone connection or CarPlay session.
An initially inverted completion flag in the native fixture was corrected; the
timeout field now records CPIO_TIMEOUT(5), zero published bytes and unchanged
output. Earlier failed native runs are preserved in their private run folders.

Whole-device USBDeviceAttach, exact identity/active-native-descriptor validation,
module pinning, worker stop/join, disconnect callback lifetime and reset/
re-enumeration remain in the enclosing driver work. This layer requires that
owner to keep its device/API handles alive through retirement. It cannot make
freed USBD handles safe; never invoke the reaper after handle destruction.
Original HcdDeviceDetached closes pipes before its notification callbacks, which
must be accounted for in that owner. Do not install an auto-claim driver around
this layer until those lifetime boundaries are implemented and exercised.

This is partial progress on the open CE USB backend item. Configuration preference
and NTB framing remain independently verified. NCM/IP, iAP2, valid authentication,
media/touch and actual iPhone sessions are still unfinished. The normal app and
sealed bundle were not changed by this unit; no hardware was flashed or reset.

Later original-HCD evidence: `STATUS-carplay-hcd.md` now verifies this production
IO adapter's exposure control transfer through the actual CE table/controller
path, followed by close/reset/new native attach. Bulk operations and failure
cases in the earlier suites still use fixtures; do not extend that control-only
native proof to bulk or pending-transfer detach ownership.
