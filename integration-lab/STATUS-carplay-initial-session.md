# Paired initial session, timing, events and screen — November 14, 2026

The newer [full USB session checkpoint](STATUS-carplay-usb-session.md) connects
this router to the actual resident service/UI USB receiver, including enrollment,
trusted reconnects and unplug with event/video outputs held together. This page
records the earlier Ethernet-bridge proof's scope.

`session-setup.c/.h` now routes the initial encrypted SETUP and later screen
offers through one serialized owner. The initial binary-plist reply returns real
UDP timing and TCP event ports. Both owners reserve resources during preparation
but cannot read/send until the complete encrypted reply, including its last tag
byte, has entered the transport send queue. A screen offer before initial commit
is rejected without allocating a screen key or stream ID.

The event transport in `event-ip6.c/.h` derives its separate Events read/write
keys from the fully verified control handshake. Its accepted peer must match
the control peer. The event listener is removed before the cipher starts and
cannot rearm on EOF. A nonsecret shared-secret fingerprint survives stop; the
same verified secret can reserve events/session only once, even after allocation
failure or teardown. Fresh actual pairing permits a new lifetime. Incoming
plaintext has a token/consume contract and bounded backpressure; outgoing AEAD
records retain their bytes through blocked/short writes. No unauthenticated
plaintext is exposed.

Screen-only teardown retains timing/events and stream-ID reservations. Full
session teardown immediately withdraws all channel authority and erases borrowed
media, timing state and event keys/plaintext. Retryable listener cleanup remains
owned outside the erased control context until the worker finishes it. Generation
changes never close or read a replacement socket. Initial reply and held output
timeouts, malformed offers, unsupported PTP/low-power keepalive, listener failure
and nonce-reuse attempts are covered explicitly.

The backend reserves three TCP listeners, so control, prepared screen and prepared
events can coexist before either media socket is accepted. Four connection slots
remain bounded. The screen-only backend retains its existing public bind path;
a new explicit attach API lets the composite owner forward its callbacks without
installing a second control backend. The session context is 203,744 bytes and
the event context 151,976 bytes, including bounded cipher/IO buffers. The existing
caller-owned screen payload buffers remain separate. No heap is used.

Validation:

- Ten event ARM groups run actual pair verification/cipher code and injected TCP
  faults: M4/commit gates, key separation, partial writes, held/coalesced input,
  new-pair-only restart, bad peer/tag, stale generation, timeout, truncated EOF,
  close backpressure and retained listener cleanup.
- Ten composite ARM groups run actual encrypted RTSP dispatch and unchanged Rust
  reply/plist oracles: initial port reply, final-tag commit, screen ordering,
  stream/full teardown, malformed/unsupported offers, allocation rollback,
  burned reservations, stale generation and control-stop cleanup.
- The original-ROM CE run performs actual TCP pairing with an independent Linux
  phone, then eight RTSP requests (six encrypted). It rejects an early screen
  offer and a duplicate initial SETUP. Control/event/screen listeners coexist
  before event acceptance. Real UDP exchanges synchronize the timing clock.
- Two encrypted synthetic event requests get Rust-equivalent RTSP acknowledgments
  from the lab file consumer. A third authenticated request stays borrowed until
  full session teardown erases it. This exercises transport/cleanup, not the
  future event/HID application dispatcher. The first event hold preserves its
  pointer/token while network/control work continues.
- The negotiated screen port receives six real authenticated 800x480 H.264
  frames. PC decoding reproduces all 3,456,000 source YUV420 bytes exactly.
  Independent verification checks pairing signatures, control/event/media AEAD,
  port plists, timing origins, actual CE output, retirement, hashes and unchanged
  ROM. No post-dispatch exception occurs.
- Refreshed outbound TCP/UDP, listener-pool and standalone timing native/ARM
  regressions pass. The USB service/UI/screen regression also passes with this
  backend: one enrollment, two trusted reconnects, 18 authenticated frames with
  matching pixels, and active-stream unplug. That separate USB regression still
  uses the screen-only router; it does not prove initial USB session negotiation.

Reports are in `carplay-initial-session/`. Reproduce:

```powershell
python carplay-ce/build-ip6.py
python carplay-ce/tests/validate_event_ip6.py
python carplay-ce/tests/validate_session_setup.py
python carplay-ce/tests/run_session_setup_native.py --isolated-host
python carplay-ce/verify-session-setup.py
```

This remains a development backend, disabled in the production UI. The initial
reply advertises no higher-level enabled features. Fixtures supply identity,
trust, entropy and clock anchors; the native run uses the Ethernet bridge and
PC video decoder. Initial negotiation has not yet been combined with USB, event
commands/HID have no production dispatcher, and low-power keepalive, native CE
video/audio/input routing, actual accessory authentication and physical phone/car
acceptance remain unfinished. This is not a complete CarPlay session claim.
