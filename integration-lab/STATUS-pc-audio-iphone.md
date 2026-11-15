# PC access, audio and real iOS capture — November 15, 2026

This continuation supersedes the stopped-work pointer in the earlier handoff.
It is a development milestone, not a completed replacement firmware release.
No car was connected, installed or flashed.

## PC maintenance

The manual-start `AzeraPC.exe` and Qt PC client implement mutually paired,
encrypted IPv4 TCP maintenance; remote file listing, staged uploads/downloads,
cancel, file drops and drag-out preparation; native CE desktop capture; and
forwarded PC mouse/keyboard events with focus/disconnect release.

The random 256-bit PSK protocol uses pinned Monocypher HMAC/HKDF-SHA512 and
sequenced ChaCha20-Poly1305. It does not provide forward secrecy. Manual CE
consent and explicit PC listening are required. Connection establishment has a
five-second bound; receive timeout releases held input. No firewall edits,
autorun or factory takeover are installed.

Passed evidence:

- Independent Python/production ARM crypto interoperability and rejection tests.
- Original-ROM encrypted mailbox: 52 operations, a 131,333-byte round trip,
  Unicode filenames, cancellation, refusal to overwrite, GDI capture and native
  injected input. This run does not use native Winsock.
- The production ARM EXE against a real PC socket, partial I/O, incorrect key
  and abrupt disconnect. CE OS, entropy, consent and GDI boundaries are fixtures.
- Real Qt/TCP file-drop and rendering tests with a synthetic CE peer. Windows
  Explorer's actual drag gesture is still a manual acceptance item.

Build/package: `python pc-access/build-agent.py`, then
`python pc-access/package.py`. The local ZIP is
`pc-access/dist/AzeraPC-maintenance.zip`; secrets are excluded.
Setup: [USING-PC-ACCESS.md](../pc-access/USING-PC-ACCESS.md).

An ordinary USB cable between two host ports is not this network transport.
Physical USB role/networking, native CE Winsock end-to-end, the user's physical
keyboard/mouse and physical SSDs remain unaccepted. Native injected key events
do not establish HID enumeration.

## Audio and microphone

- The authenticated audio receiver has an optional caller-owned PCM jitter ring
  with timed playout, RTP/tick wrapping, out-of-order packets, silence for gaps,
  late/duplicate rejection, backpressure and erasure on grant loss. ARM tests
  distinguish reordered packet samples, not just their submission counts.
- Refreshed original-ROM receiver regression passes real wave-driver warmup,
  gated SETUP replies, 36 negotiated PCM packets, DMA/sample checks and cleanup.
  Its phone/control peer and factory output grant are explicit lab fixtures;
  this native run preserves the default immediate path. Jitter integration is
  tested on ARM at the socket/driver boundaries.
- The waveIn owner/callback is connected to gain/meter DSP, exact 16 kHz mono
  packetization and authenticated microphone RTP. ARM tests cover two native
  1,100-sample buffers, six 320-sample encrypted packets, 280-sample carry,
  independent sample checks, retries, source epochs and input-only revocation.
  Native capture hardware and UDP are fixtures in this test.
- Upstream Opus 1.5.2 fixed-point encode/decode builds for ARM, uses caller-owned
  state, and passes independent FFmpeg interoperation, packet-loss concealment,
  zero heap-allocation attempts and state erasure. Nine encoded and nine decoded
  packets were checked; the decoder matched the reference samples exactly.

Remaining: actual factory route acquisition/release and microphone exclusion,
resident receiver/UI composition, end-to-end iPhone/Android microphone-source
switching, physical audio acceptance and codec performance. Generic Opus support
is not an advertised Apple codec negotiation; AAC is not finished. Sample-clock
mapping is not a completed RTCP/drift-correction or full A/V synchronization
system. None of those gaps is marked complete by component tests.

## Actual iPhone VM mirroring

The installed Swift app now uses real ReplayKit capture with Apple's recording
consent. H.264/VideoToolbox compiled and accepted input, but the runtime test
received no encoded output within its window. The implemented RGB565 fallback
avoids that encoder dependency. It has bounded frame chunks, encrypted
keepalives and retention of the latest capture during network backpressure.
Its pairing key is masked and copied only by the explicit Copy action.

The final live test passed all of the following:

1. Incorrect pairing key rejected by independent verification.
2. Mutual PSK proof with the actual Swift/CryptoKit app.
3. Three distinct, changing ReplayKit frames at 208×480, delivered in 24
   authenticated records, including three keepalives, through the actual VM
   USB/IP/isolated USBmuxd connection to PC.
4. An authenticated stop request.
5. Those exact received pixels replayed through the production ARM chunk
   reassembler and a centered original-ROM CE GDI window, with exact display
   readback and buffer/resource cleanup.

This is two connected component proofs with a **file boundary into CE**. It is
not a completed native CE-to-iPhone live USB connection or a G Market mirroring
page. CE USBmux app-port integration, reconnect/source controls, shipping UI and
physical phone/car throughput remain. RGB565 trades bandwidth for lower decode
work; physical resolution/FPS tuning has not been measured.

ReplayKit here captures **this app only**, not other iPhone apps or the whole
phone. Whole-device broadcasting needs a separate broadcast extension and its
integration. It supplies no iPhone remote-control capability or mirrored audio.
The separate QuickTime/Valeria experiment queried the real VM, but enabling
capture mode stalled; that path is not a successful VM mirroring test.

Evidence producers:

- `integration-lab/probe-ios-app-mirror.py`: real capture diagnostics.
- `integration-lab/test-ios-app-mirror-stream.py`: live encrypted app transport.
- `carplay-ce/tests/test_mirror_rgb565.py`: ARM malformed/stale/expiry checks.
- `carplay-ce/tests/run_ios_rgb565_native.py --live`: exact native CE display.

Private frame files and session keys stay outside Git on D:. Public test
reports record hashes and scope, not the session key. The development IPA is
installed in the research VM; it is not provisioned for a physical iPhone.

## Next request

[Live lyrics feasibility and backlog](LYRICS-FEASIBILITY.md) records the request
for digital-playback lyrics in the K.K. Bossa G Market interface. No transcription
model or lyrics UI has been added yet.
