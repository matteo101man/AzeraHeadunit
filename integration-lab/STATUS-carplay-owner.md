# CE USB device owner and reconnect proof

`carplay-ce/ce-owner.c/.h` now implement the reusable device/module/worker owner
around the guarded CE IO removal adapter. This is production lifecycle code
exercised by a private client DLL, not a released factory replacement driver.

The owner accepts up to four distinct, nonoverlapping IO contexts already bound
and opened during native attach. It requires the early-notification firmware
guard, pins its module, creates a worker and start event, and registers the native
removal callback with an immutable per-binding epoch cookie. On removal it stops
new work, quiesces every channel before joining, retires native transfers/pipes,
closes worker/event handles and releases its pin while USBD still owns a loader
reference. A persistent mutex allows reuse across connections and has explicit
exclusive final disposal when the module unloads.

Startup rollback distinguishes failures before ownership commitment from failures
after taking the channel lifetime. Unresolved cleanup keeps backing storage and
the module pin in HELD state, refusing reuse. Worker and callback-lock wait errors
never authorize returning while a worker may still use USB. A stuck worker can
therefore stall removal; workers must observe cancellation and release their
borrowed protocol/network state. There is no forced thread termination.

Soft stop is nonblocking and epoch checked; it leaves final device retirement to
the removal callback. Reconnect requires a strictly increasing nonzero epoch,
freshly rebound channels and completion of the prior callback. Stale stop or
remove requests cannot affect the new epoch. This is not authentication of
untrusted pointers or an implementation of the complete receiver protocol.

## Evidence and original-driver failure

`tests/validate_owner.py` runs the actual owner ARM code with explicit OS/thread/
USB fixtures. Fourteen groups pass, including four-channel quiescence, worker
entry, startup resource failures, callback-registration rollback, retained
cleanup, module pin failures, stale epochs, duplicate/overlapping channels,
wait failures and final disposal. Native scheduling is checked separately.

`tests/run_owner_native.py` cold boots the private combined HCD/USBD ROM and
registers a private synthetic-device client. The client uses the production
owner, CE IO and lifetime helpers. A test-only broker pin in the USB host process
keeps the same DLL instance across three connections, then releases on the third
removal so native module unload exercises final mutex disposal. Loading a second
copy from the test executable did not preserve the driver's data instance; that
initial test assumption was corrected.

The original HCD fails the strict three-read reconnect test. Current negative
run: `analysis/prototypes/usb-startup/owner-reconnect-1794667151493126500`.

- Connections 1 and 2 issue actual pending bulk reads. Unplug returns RETAINED
  from each worker; both workers join and both devices retire their resources.
- Connection 3 successfully enumerates and opens its pipes, but the native bulk
  issue returns NULL with GetLastError still zero. The worker returns CPIO_IO
  without delivering data. No automatic replay is attempted.
- The diagnostic still disconnects connection 3. It joins the worker, retires
  its resources, releases the module and disposes the final mutex. All three
  removal snapshots show clean native IO/device/worker/event/cookie state, with
  no post-dispatch CE exceptions. Caller read buffers stay unchanged.

The refusal is now traced to the original HCD's active AbortQueue path. It
completes the transfer but omits its deleting destructor, losing the transfer
object and DMA allocation. The ordinary completion and queued-abort paths do
delete their transfers. Native allocator snapshots show 32,768 bytes left used
after each active-read unplug: free bytes fall from 94,208 to 61,440 to 28,672.
The third 32 KB request cannot fit. Device/address/pipe identity, suspension and
controller readiness checks remain valid; an arbitrary startup delay or replay
does not fix the demonstrated allocation leak.

The stock-USBD guard refusal passes in actual CE, before any owner worker/read
starts: `owner-stock-1794667092502266500`. No original ROM or normal emulator host
was modified. No physical phone or car was used.

```
python carplay-ce/tests/validate_owner.py
python carplay-ce/tests/run_owner_native.py --stock --isolated-host
python carplay-ce/tests/run_owner_native.py --isolated-host
python carplay-ce/tests/run_owner_native.py --dma-fix --isolated-host
python carplay-ce/verify-owner.py
```

The unpatched native command deliberately returns nonzero. The DMA-fixed command
and strict verifier pass. The fixed run is
`owner-reconnect-1794667022001570500`; all three reads pend, all workers return
RETAINED without publishing caller data, and all three callbacks join and clean
up. The native DMA pool is completely free before each read and after the final
module unload/mutex disposal. The three-pending-read criterion is unchanged.

The 76-byte private HCD patch, exact guards and 180 original/candidate ARM cases
are described in `STATUS-carplay-hcd-abort.md`. The aggregate
`carplay-ce/build/owner-tests/checkpoint.json` now records passed=true while
retaining the original leak as a required negative comparison. These are narrow
device-lifetime/reconnect proofs, not full CarPlay or factory compatibility.

Next: connect this owner to the combined receiver protocol/provider worker,
verify that full worker's unplug/reconnect behavior, shared USB channels and app
lifecycle. Actual accessory credentials, complete CarPlay media/session support,
other phone transports and physical acceptance remain open.
