# Encrypted RTSP screen setup and lifetime — November 14, 2026

The newer [initial-session checkpoint](STATUS-carplay-initial-session.md)
adds the encrypted initial SETUP, timing and event owners around this screen
backend. Its separate native TCP proof covers all three channels together.

The newer [combined USB screen checkpoint](STATUS-carplay-usb-screen.md) adds
actual CE USB/NCM media to the resident service/UI enrollment and reconnect path,
including unplug with a borrowed authenticated frame. This page records the
earlier isolated TCP setup proof; its remaining-work statements describe that
proof's scope.

The control channel now has an optional serialized media backend. Without one,
its existing media rejection behavior is unchanged. `screen-setup.c/.h` installs
that backend explicitly, validates a main-screen offer, reserves its stream ID,
derives the paired screen key and opens an actual IPv6 screen listener. The
successful binary-plist reply contains the real listener port. This is a screen
stream handler; initial session timing/event negotiation remains unfinished.

The listener is prepared before the reply is constructed, but screen reads stay
blocked until the complete encrypted RTSP reply, including its final tag byte,
has entered the transport's owned send queue. Advancing a partial reply never
commits the media cookie. A failed/timed-out response withdraws the prepared
listener/key through control cleanup. The same mechanism handles pipelined
requests without exposing a screen between an invalid commit and retirement.

The backend records the verified control connection's IPv6 peer address and
checks an accepted screen peer before reading media. It removes the screen
listener before starting that accepted connection: a derived key can never be
rearmed for another TCP connection after EOF. IDs remain reserved after EOF,
explicit teardown and later setup failure. Fresh IDs can prepare new streams on
the same verified control session. Malformed teardown rejects the request
without disrupting an existing stream; supported stream/session teardown retires
the media resources while retaining the nonsecret ID ledger.

Network-generation changes prevent old cleanup from aborting or unlistening a
replacement connection. Control stop immediately withdraws media authority and
erases keys/consumer data. If unlisten fails, the separately owned media context
retains cleanup responsibility without retaining the dead control pointer.
Its owner must keep stepping until cleanup retires before freeing/reusing its
configuration and buffers. An asynchronous/DMA consumer must quiesce before
teardown/control dispatch can clear borrowed data; no DMA decoder is installed
by this implementation.

The media context is 49,840 bytes and has no heap allocation. It reuses the
control channel's existing synchronous plist reply scratch. Its two bounded
payload buffers are caller-owned; the native test uses one MiB per buffer.
The control context is now 484,432 bytes and its TCP owner 485,528 bytes. These
are internal compiled structures; the public UI/service mailbox ABI is unchanged.

Validation passed:

- Ten new ARM groups run the real pairing/cipher/RTSP/setup code with mocked
  TCP APIs. They cover last-reply-byte commit, decoder backpressure, one-use
  listener retirement, replay/fresh IDs, malformed/valid teardown, wrong peer,
  stale generation, response timeout, listener allocation failure, retained
  cleanup on unlisten failure, bad setup and final secret/callback erasure.
- The original-ROM native test uses an independent Linux TCP phone peer.
  Its control connection performs actual M1-M4 verification, then six encrypted
  RTSP setup/teardown/replay transactions. Three screen setups succeed; repeated
  IDs 71 and 72 receive errors. Explicit teardown succeeds. Control EOF retires
  a final prepared listener/key without opening another media connection.
- The first negotiated screen port receives six real independently encrypted
  800x480 H.264 frames over a separate TCP connection. A 200-guest-ms consumer
  hold retains its pointer/token/data while network/control work continues.
  The 97,756 screen-wire bytes yield exact frame/config bytes and source-matching
  3,456,000 YUV420 pixel bytes when decoded on the PC.
- Native media/control/listener cleanup, peer socket/thread/interface cleanup,
  source/artifact hashes and original-ROM imports pass. No post-dispatch CE
  exception occurs. The original ROM image retains its recorded hash.
- Independent verification checks the actual accessory/controller signatures,
  all six encrypted RTSP replies against unchanged Rust-generated expected
  replies, the negotiated port, all screen tags, actual CE output files and
  decoded pixels.

The default control path also passes its existing 14 ARM groups. TCP ownership,
enrollment admission and resident receiver regressions are recorded alongside
the refreshed USB baseline reports. The actual standalone-service USB run passes
one touchscreen enrollment and two trusted reconnects with the updated default
control backend. Its current native run supplies the USB evidence; the enrollment
wire verifier is invoked in an explicit ARM-only mode rather than claiming a
historical native run compiled against an older internal structure. The mode
records no USB success and writes a separate ARM checkpoint. Current setup reports are in
`carplay-screen-setup/`. Reproduce with `tests/validate_screen_setup.py`,
`tests/run_screen_setup_native.py --isolated-host` and `verify-screen-setup.py`.

The native run uses fixture identity/trust/entropy, an Ethernet file bridge,
an isolated Linux network namespace, a native file sink and a PC decoder.
It does not combine the screen backend with USB media or install it in the
production UI/driver. No display/video capability is advertised by default.
The full initial session setup (timing/events), actual CE decoder/display,
audio/microphone/input routing, accessory authentication and physical phone/car
acceptance remain unfinished. The existing [standalone service/USB path](STATUS-carplay-host-usb.md)
continues to use the default unavailable-media behavior until those backends
are ready.
