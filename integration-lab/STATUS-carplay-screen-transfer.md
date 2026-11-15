# Explicit screen borrow and return requests — November 15, 2026

`screen-transfer.c` adds a typed outgoing `changeModes` request for borrowing
and returning main-screen resource `1`. Its format follows pinned
[LIVI video_playback.rs](https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/livi-cp/src/video_playback.rs).
Borrow uses transfer type `3`, priority `500`, unborrow constraint `500` and an
explicit caller-owned borrow ID. Return uses type `4` and the same ID, omitting
the borrow-only priority/constraint fields. Take/Untake are not implemented here.

The API copies a bounded printable ASCII ID into the existing paired event
queue. It allocates no new request context and relies on that queue's eight
transaction slots, transport/reply deadlines and exact CSeq matching. Busy
queues return WAIT with output sequence zero. There is no automatic retry after
a final response. Like the lower event API, caller inputs and outputs must be
disjoint from both contexts and live through the synchronous encode.

Neither queueing nor a 200 reply changes the authoritative screen owner. Only
the existing authenticated `modesChanged` handler can grant/revoke presentation
and touch. Rejection leaves the previous ownership intact. Timeout and stale
generation follow the existing event cleanup policy. This is not factory LCD
authority or an automatic startup action.

Six ARM groups exercise real paired event encryption, Rust reference encoding,
borrow/return shapes, caller-buffer copying, rejected requests, delayed ownership
notifications, backpressure, invalid arguments, timeout and replacement. The
tests explicitly acknowledge a request without sending a notification and
verify that ownership remains unchanged.

The full native test's guest UI probe requests a local borrow after pressing
inside the projected picture. A lab marker passes that request to the receiver
owner. The independent phone peer waits for the actual encrypted `changeModes`
command, acknowledges its CSeq and then notifies accessory ownership. Native
video/input withdraw, a live contact releases, and the guest confirms withdrawal.
The probe then requests return; again, only the subsequent ownership notification
allows fresh video and touch to resume. These markers are test orchestration,
not an installed GMarket navigation/button bridge.

This runs across one enrollment and two trusted USB reconnects: six local
borrow/return requests, 32 typed event commands in total, nineteen acknowledged
touch reports, nineteen decoded pictures and eighteen displayed viewports.
The previous stale-work, focus-fence and held-contact unplug checks remain.
Incoming/outgoing cipher nonces, response CSeqs and notification ordering are
independently verified. Native diagnostics also record prior ownership at both
request queueing and response handling, before the notification is applied.

The [native run](carplay-screen-transfer/native-validation.json),
[independent audit](carplay-screen-transfer/checkpoint.json),
[ARM checks](carplay-screen-transfer/transfer-arm-validation.json) and
[request/response captures](carplay-screen-transfer/request-response-captures.json)
are saved with passing results.

```powershell
python carplay-ce/tests/validate_screen_transfer.py
python carplay-ce/tests/run_usb_screen_transfer_native.py --isolated-host
python carplay-ce/verify-usb-screen-transfer.py
```

Initial /info resource policy, Take/Untake and complete startup negotiation,
normal application request routing, factory camera/call/display priority,
audio/microphone arbitration, shipping installation, real MFi and physical
iPhone/car acceptance remain open. Physical dimensions/FPS, credentials,
authentication and time remain synthetic fixture policy. No firmware was flashed.
