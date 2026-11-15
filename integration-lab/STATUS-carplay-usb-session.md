# Initial CarPlay sessions over native CE USB — November 14, 2026

The complete initial-session router now runs inside the resident service/UI USB
receiver test. The actual CE USB driver carries iAP2 and NCM; control, timing,
events and video use the real lwIP TCP/UDP backend over that NCM path. The guest
does not use the earlier Ethernet file bridge. The headunit UI grants Pair
before attachment. An initially unknown synthetic phone enrolls once into the
configured CE trust store, then authenticates two later USB reconnects from that
persisted trust without reopening enrollment or resetting the attempt budget.

All three connections perform committed encrypted initial SETUP before screen
setup. The initial reply returns real timing and event ports with an empty
higher-level feature list. Each connection synchronizes the timing clock,
acknowledges two independently encrypted lab event requests and recovers six
authenticated 800x480 H.264 frames. The complete run has 34 RTSP requests, of
which 19 are encrypted, including three initial setups, three screen setups,
two stream teardowns and two full session teardowns. The original malformed
setup, unauthorized request and non-control iAP2/provider checks remain active.

The first two connections close through normal session/control teardown before
USB detach. The third holds both its seventh authenticated screen frame and its
third authenticated event record without consuming them. The phone leaves both
TCP sockets and control open until the USB owner closes. Before unplug, the
receiver records live control, committed session, active timing, synchronized
clock and both borrowed outputs. After unplug, all media/event/clock data and
keys erase, listeners and TCP/UDP ownership retire, all three USB channels join
and release, and only then does the receiver drop its resident backend lease.
The same resident policy session returns the UI to waiting after each detach.

This test composes the production `session-setup`, `screen-setup`, `event-ip6`,
`timing-ip6`, control, pairing, store and USB owners. Only synchronous file
consumers and synthetic peer credentials/time/provider are supplied by the lab.
The clock anchor differs by fixture epoch; it never changes the Windows clock.
The event consumer acknowledges complete synthetic RTSP requests, rather than
implementing the future production event/HID dispatcher.

Independent verification retains the earlier USB proof's live pairing signature,
SRP enrollment, control-cipher, CE trust-file, UI, configured-service, source/hash,
ROM import and USB handle checks. It additionally derives each epoch's Events
keys from that epoch's verified X25519 exchange, decrypts captured event input
and output records, checks the actual CE files and held record, verifies initial
port plists and timing origins, and checks full teardown metadata. The 18 video
frames decode on the PC to exact source pixels; each epoch produces 3,456,000
YUV420 bytes with SHA-256
`e2144e86958df3deb307a35945c77279447e2884bf7035d0e841191fe3536a6c`.

Reports are under `carplay-usb-session/`. Reproduce:

```powershell
python carplay-ce/tests/run_usb_session_native.py --isolated-host
python carplay-ce/verify-usb-session.py
```

This is an emulation checkpoint, not complete CarPlay. It uses the private USB
host/abort-fix ROM, fixture entropy/identity and synthetic MFi provider. Native CE
video playback, audio/microphone/input routing, application event/HID dispatch,
real accessory authentication and physical iPhone/car acceptance remain
unfinished. Production startup/capabilities remain disabled, the original ROM
hash is unchanged, and no firmware has been flashed.
