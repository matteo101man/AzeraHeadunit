# Session routing into reliable control transport — November 14

`csm-iap.c/.h` now support an optional caller-owned control-session route.
`session-route.c/.h` bind the session readiness controller to that route without
adding a session-code dependency to existing USB/CSM clients. Bind once before
traffic; route registration/context remain alive and immutable until stop.
Existing clients leave the route NULL.

Incoming availability/start/transport-notification IDs go to the session
controller; other IDs retain production identification/auth handling. The
base producer has priority when idle. Once either producer's frame is copied,
the adapter retains the producer identity, token and byte offset across the
peer's full window and the four-fragment-per-step budget. It commits to that
same producer only after the whole frame enters the owned reliable queue.
Producer tokens may collide numerically without cross-committing.

Route health is checked before transmitting more bytes and before returning
other-session data. Stop clears the borrowed route, staged output and producer
identity, and stops this epoch's session before retiring auth/link state. A
replacement session epoch survives an old bridge's stop callback.

Two policy details were made explicit:

- Early session messages are rejected rather than retained ahead of the
  authentication-complete message on the same ordered stream. This avoids
  blocking the very auth message needed to consume the early frame.
- Withdrawal after a start is leased **or committed** is terminal: bytes may
  already have escaped. Withdrawal before lease can discard the owned output.
  A committed start does not mean projection succeeded.

`python carplay-ce/tests/validate_session_route.py` passes 18 routing groups
(mask 262143), including the existing 16 adapter groups in the same ARM run.
It uses production CSM/control/session/adapter code, synthetic credential bytes
through actual authentication state transitions, and explicit reliable-link
send/event boundaries. It covers fragmentation, full-window retention,
four-send budget, producer/token isolation, revocation, failed/restarted auth,
stopped/replaced epochs, explicit endpoint loss, noncontrol-data retirement and
transport failure. The two base-output arbitration scenarios explicitly
schedule a valid base frame while keeping auth state fixed; this is a queue
scheduling fixture, not a claim about real-phone identification order.

Also rerun: existing 16 adapter, 17 receiver coordinator, 14 session-controller
and CSM codec/control/stream ARM checks. Result files pin current source and
test hashes. `session-control` now exposes a health tick so a retained
fragmented output cannot outlive its authentication/epoch.

No OS listener or native session peer was connected here. The next native proof
must bind a real emulated USB-network endpoint, enable the route before input,
feed a phone availability offer and independently validate the transmitted
start request. Endpoint provisioning, native lifecycle wiring, capability
advertisement, RTSP/media, credentials/real phone and application integration
remain unfinished. Previous receiver/owner native reports cover their earlier
source versions and remain historical; they do not prove this new optional
route. No ROM or application binary was changed in this step.
