# Public screen request channel - November 15, 2026

`screen-control.c`, `screen-control-owner.c` and `ce-screen-control.c` provide
the public local channel needed to route interface actions into native CarPlay
screen requests. The channel carries no keys, phone IDs or backend pointers.
It uses its own `AzeraCarPlay.Screen.v1` mapping and named mutex; the existing
pairing control and touchscreen IPC layouts are unchanged.

The 128-byte public snapshot exposes protocol readiness, authenticated screen
ownership, the last local action, its actual event CSeq, final response status,
and one command slot. A request is bound to the publisher session, USB epoch
and paired event generation. Local sequences never wrap. Ready means that a
request can be submitted, not that the phone owns the screen. The current
entity still comes only from authenticated `modesChanged` notifications.

The receiver detaches a work item under the mapping mutex, releases the mutex,
queues the typed event request, then acknowledges the same slot under the mutex.
The request uses receiver-owned borrow ID `AzeraNativeUI`. Backpressure retains
the same item for up to 1500 ms before any transport request is accepted.
After acceptance it is never resent: the existing event ledger owns the queue,
wire CSeq and final-response deadline. Pending, rejection, timeout/stale and
acknowledged outcomes remain distinct. A 200 response never changes ownership.

The CE bridge uses nonblocking mapping locks. A failed release defers backend
work. A completed acknowledgment is retired before unlock retry, preventing a
cleared slot from being applied twice. Partial opens and failed unmap/handle
cleanup retain ownership for retry. Foreign session/epoch/generation mappings
are not changed, and stale protocol state cannot stop a replacement transport.
This is trusted local CE coordination, not protection against privileged local
processes that can alter named shared memory.

The first native mailbox run exposed an ordering race hidden by the old file
markers: a fast return request could overtake the pending all-up touch report.
The composed receiver now services ownership-loss cancellation before polling
screen requests. The independent peer still requires the exact all-up CSeq and
bytes before accepting return; its ordering assertions were not relaxed.

Nine ARM test groups cover actual paired event encryption and independent Rust
request bytes, response correlation, refusal to infer ownership, backpressure,
local expiry, duplicate work, invalid/replaced snapshots, unplug generation,
mutex contention, abandoned locks, duplicate publishers and cleanup failures.

The full native USB fixture replaces its previous command marker files with
this production named mailbox. The separate guest UI probe submits six actions
across three connections. The receiver uses the production CE bridge to send
the requests; the independent phone peer waits for those actual authenticated
requests before replying and sending ownership notifications. Diagnostic files
capture mapping snapshots after submission; they do not command the receiver.
The existing main-window touch, decoded-video, ownership withdrawal, fresh-frame
resume and held-contact unplug checks remain part of this fixture.

The [ARM report](carplay-screen-control/control-arm-validation.json),
[native report](carplay-screen-control/native-validation.json) and
[independent audit](carplay-screen-control/checkpoint.json) record the tested
scope and source hashes.

```powershell
python carplay-ce/tests/validate_screen_control.py
python carplay-ce/tests/run_usb_screen_control_native.py --isolated-host
python carplay-ce/verify-usb-screen-control.py
```

Normal installed GMarket navigation still needs a UI worker that submits and
tracks these actions. This fixture's UI probe is not that navigation worker.
Initial /info resource policy, complete startup/RECORD negotiation, Take/Untake,
factory camera/call/display priority, audio and microphone arbitration, real
MFi authentication, shipping installation and physical iPhone/car acceptance
remain open. Dimensions/FPS, credentials, authentication and time are synthetic
fixture policy. No factory firmware was flashed.
