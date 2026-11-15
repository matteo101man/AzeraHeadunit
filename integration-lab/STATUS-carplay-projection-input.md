# CarPlay projection input channel — November 14, 2026

The headunit UI and resident receiver run in separate processes. The production
`projection-input` protocol now provides a bounded public input channel between
them; `projection-input-owner` connects that channel to the paired touch/event
service. It contains no credentials, controller identity or process pointers.
This prepares the normal UI integration without moving USB or crypto into its
WndProc.

The named mapping holds 480 bytes, including sixteen input messages. Its named
mutex protects snapshots, enqueue and acknowledgment only. The receiver copies
one 52-byte work item under lock, applies it to the 376-byte input owner after
unlock, then acknowledges under lock. Network transport is stepped separately.
Fresh publisher session, USB epoch, surface revision and UI client token isolate
the surface and window lifetimes. A stale producer cannot overwrite or erase a
replacement publisher's mapping.

The receiver loop publishes/takes under the mutex, applies outside it, and
acknowledges after reacquiring it. It must still step the touch owner and event
service when take returns WAIT or the surface is suspended, so a queued release
can drain. The UI must retry cancel/leave if a nonblocking mutex acquisition
fails. These scheduling responsibilities remain with the normal UI/receiver
integration; neither side may perform socket work under the mapping lock.

Cancel and leave use reserved words rather than queue entries. A full input
ring can therefore still request all-up and erase queued input. Leaving the
surface or replacing its UI client releases the old gesture before a new down
can enter the command service. A visible UI refreshes its one-second client lease at least every 250ms;
a vanished window expires and queues all-up. Entries older than 500ms cancel instead of
replaying a delayed gesture. Invalid ring shapes, malformed messages, stale
heartbeats and exhausted counters suspend the surface and arrange cancellation
outside the mutex. An acknowledgment from before a concurrent UI cancellation
cannot consume newly queued input.

Ten ARM groups pass with actual pairing and independently decrypted event
commands. They cover down/drag/up, publisher/epoch/revision/client checks,
handoff, full-ring cancellation, aged messages, cancellation between snapshot
and acknowledgment, malformed data, exhaustion and stop/replacement cleanup.

The native test uses the original CE ROM, real named mutex/mapping APIs and a
hidden CE test window. CE aliases the two separately acquired views to the same address. Its WndProc
enqueues through one acquisition, while the
receiver consumes through the other acquisition and applies after releasing the lock. Four
work items produce the same three independently verified touch commands as the
previous native touch test, alongside paired control, timing, video and full
teardown. The test checks input/mapping erasure, both view releases and handle
closure. These are same-process test views; independent-process and normal
GMarket projection-screen integration are still pending.

Reports are in `carplay-projection-input/`. Reproduce sequentially:

```powershell
python carplay-ce/tests/validate_touch_input.py
python carplay-ce/tests/validate_projection_input.py
python carplay-ce/tests/run_projection_input_native.py --isolated-host
python carplay-ce/verify-projection-input.py
```

The unchanged Rust helper build is now reused when its input source is unchanged,
preventing PE build timestamps from invalidating another test's pinned evidence.
The preceding touch-native report was refreshed after this harness correction.

Only a receiver with a rendered usable surface may publish this input mapping.
The protocol does not establish video readiness or advertise projection. Normal
headunit UI wiring, actual cross-process acceptance, display/HID advertisement,
CE video/audio playback, real MFi and physical iPhone/car testing remain open.
Factory takeover stays disabled and no firmware was flashed.
