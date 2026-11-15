# Native network-to-audio path — November 15, 2026

Encrypted PCM now passes through the actual ARM IPv6/UDP stack and audio UDP
owner into the original Windows CE waveOut driver. The original-ROM test
receives 36 synthetic Ethernet packets across 16k mono, 44.1k stereo and 48k
stereo, verifies 20,736 signed samples and reports 32 native buffer completions.
All 39 captured DMA snapshots match fresh original-driver renders. The existing
250ms plaintext, 500ms callback and 1500ms startup budgets are unchanged.

`audio-ip6.c` adds a 3200-byte serialized owner around production packet crypto
and the existing lwIP UDP API. It reserves separate data/control sockets, waits
for explicit setup commit and RECORD, discards pre-RECORD datagrams, filters the
authenticated control peer address and optional data source port, and retains
replay history while expiring unconsumed plaintext. Control datagrams drain
without becoming PCM or ownership grants. Failed socket cleanup keeps its
remaining ownership for retry; a revoked network generation never closes a
replacement owner's slots. Stop erases keys, PCM and pending packets immediately.

Uplink uses a separately supplied microphone input lease. A send that returns
WAIT retains the exact sealed packet for retry, consuming only one nonce. A
250ms expiry burns that nonce and erases the packet; microphone revocation
withdraws uplink without interrupting downlink. This does not itself capture a
microphone or grant permission to use one.

The transport accepts at most 1452 UDP bytes, leaving 1416 bytes for PCM after
the RTP header, AEAD tag and nonce. PCM must align with channels, fit 50ms and
match negotiated frames when supplied. An eventual setup adapter must reject
offers beyond this limit rather than silently truncate them. The current four
UDP slots fit discovery, timing and one audio data/control pair. Multiple
simultaneous audio streams require a measured pool/slot expansion and actual
mixing/resource policy; they are not claimed here.

Verification includes:

- Eleven fault-injected ARM groups for setup/RECORD gating, malformed or forged
  packets, replay, output backpressure, retry/expiry, microphone revocation,
  failed close, partial-open rollback, slot generations, aliases and clock wrap.
- Four actual lwIP groups with independent Ethernet, IPv6, UDP checksums and
  ChaCha20-Poly1305 bytes. Uplink crosses real neighbor discovery in that stack.
  Six fresh-key lifetimes reopen audio without closing discovery/timing slots.
- An original-ROM probe using the same production network owner, crypto,
  PCM conversion, CE audio adapter and driver. It tests normal drain, output
  revocation with four buffers in flight and final handle/header retirement.
  Fresh per-format keys avoid restarting nonces under the same fixture key.
- An independent audit decrypting every Ethernet packet, checking source/host/
  firmware hashes and comparing every read-only native render/DMA snapshot.

The [reports and synthetic packet/capture artifacts](carplay-audio-ip6/) retain
the evidence. The earlier [DMA negative control](STATUS-carplay-audio-dma.md)
still passes its fault-detection audit. Existing emulator executables, original
ROM and installed application remain unchanged. The private DMA host stays on
D:; no shipping firmware or factory takeover was enabled.

```powershell
python carplay-ce/tests/validate_audio_ip6.py
python carplay-ce/tests/validate_audio_ip6_wire.py
python carplay-ce/tests/run_audio_ip6_native.py --isolated-host
python carplay-ce/verify-audio-ip6.py
python carplay-ce/verify-audio-dma.py
```

The native test feeds independently constructed Ethernet files locally. Setup
commit/RECORD, fresh keys and device grants are explicit fixture inputs; this
is not yet an authenticated RTSP-negotiated audio session or physical USB link.
The existing [audio offer parser](STATUS-carplay-audio-offer.md) must next be
connected to the composite session router and this UDP backend, including
transactional replies, the shared screen/audio ID ledger and teardown. Jitter
scheduling, RTCP recovery, compressed codecs, native microphone capture,
factory resource arbitration, real iPhone/MFi acceptance and physical speakers
remain unverified or unfinished. Installed audio capability advertisement stays
disabled.
