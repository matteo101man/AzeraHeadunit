# Main-window CarPlay touch input — November 15, 2026

Follow-up: [paired USB touch integration](STATUS-carplay-usb-main-touch.md)
connects this worker to encrypted HID/event delivery in the native integration fixture.

The real GMarket window now routes pen contacts inside its displayed CarPlay
video rectangle to a persistent input worker. The UI submits to a bounded
local queue and never opens mappings or performs input IPC on the window
thread. The worker opens the named receiver input channel, forwards contacts
and refreshes its client lease. This checkpoint verifies raw local input IPC;
connecting that path to the paired encrypted HID/event backend remains open.

`ce-projection-bound.c` checks the displayed receiver session, USB epoch,
stream revision, coded dimensions and complete viewport before claiming a
receiver. Message and lease refresh checks use the same IPC lock as submission,
so changed geometry cannot pass a separate check and then receive a contact.
A stale or mismatched mapping is never mutated during close. The backend's
existing client lease provides release when that old mapping cannot be trusted.
Client tokens are seeded from CE tick time and increase across worker lifetimes;
counter exhaustion does not wrap. This is local managed IPC, not authentication.

The local queue holds at most sixteen contacts and coalesces adjacent moves.
Contention, overflow, focus/capture loss and cancellation reserve a release
request ahead of later input. Contacts older than 250ms are cancelled rather
than replayed. A contact starts only inside a fresh displayed viewport. Its
drag and release remain part of that gesture outside the rectangle; releasing
over a footer icon does not activate navigation. Ordinary footer taps retain
their existing capture and navigation behavior. Idle cleanup releases capture
only when it belongs to a projection contact. Page changes, video withdrawal,
receiver replacement and shutdown stop/drain the input client and local queue.
An animated unavailable icon explains when no matching input receiver exists.

The input worker also requires a UI heartbeat at least every 500ms. If the UI
thread stalls while holding a contact, the worker closes its input client and
requests release independently. It does this before waiting for local queue
cleanup. A briefly contended video handoff can redraw the UI-owned image within
its existing 1.5-second validated lease. Cached drawing never refreshes that
lease, so normal handoff contention does not unnecessarily interrupt a drag.

Four compiled ARM binding groups check every identity/geometry field, mutation
rejection, atomic message/refresh locking and cleanup failures. Four further
ARM groups execute the actual UI queue/capture/cache code, covering coalescing,
overflow, nonblocking contention, failed release retention, ordinary-button
capture, outside drags, stale images and cached-image expiry. The existing
eleven pairing/status UI groups also pass with the current translation unit.

The native test runs the actual GMarket executable and a separate publisher on
the unchanged original CE ROM. Six real H.264 frames supply the centered video.
Real window messages exercise down/move/up, dragging outside the viewport,
release over the footer, focus loss, cancel mode and capture change. Leaving
and reopening the page obtains a fresh client. A changed input viewport rejects
claims, messages and refresh without writing into the mismatched mapping; the
fixture receiver then expires that old client's lease.

The test suspends the actual CE UI thread with a contact down while the receiver
continues updating public status, frame and input heartbeats. The worker closes
the input client after 511ms since the last observed UI heartbeat. The UI resumes,
accepts a new contact through a fresh client, then loses video while that contact
is held. Input cancellation and cooperative process shutdown complete. All nine
raw contact records have the expected kinds, coordinates, sequences and client
lifetimes. All six GDI viewport captures still match independent decoded pixels.
The reader, input mapping/mutex, GDI and child-process resources retire.

Reports are in `carplay-main-touch/`. Reproduce sequentially:

```powershell
python carplay-ce/tests/validate_projection_bound.py
python usb-sky-menu/source-replacement/validate-carplay-touch.py
python usb-sky-menu/source-replacement/build.py --component app
python carplay-ce/tests/run_touch_app_native.py --isolated-host
python carplay-ce/verify-touch-app.py
```

The native receiver status, encoded access units and input backend in this run
are fixtures. Raw coordinates are retained for the receiver's existing viewport
transform; this test does not prove encrypted HID delivery, phone-side effects
or backend clamping. The prior live USB video and separate paired input-owner
tests remain separate scopes. Next is composing the actual main-window path
with that encrypted backend and verifying the resulting reports at the phone
peer. Display/HID advertisement, audio/microphone streams, real MFi authentication,
installed receiver/startup integration and physical iPhone/car acceptance remain
unfinished. Capability advertising and factory takeover remain disabled, and
no firmware was flashed.
