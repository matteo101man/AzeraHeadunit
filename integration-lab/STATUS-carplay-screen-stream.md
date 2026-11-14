# Encrypted screen receiver — November 14, 2026

`screen-stream.c/.h` now ports the CarPlay screen framing and codec detection
from pinned LIVI commit `dc1a302909f754c86be7c3e56bf36871f6aa382b` to bounded
native C. This adds the media receiver after the existing paired-control work;
it does not yet connect that control session to an advertised screen listener.

The receiver accumulates a 128-byte header and its little-endian body length,
handles configuration/frame records and skips unknown opcodes. Screen keys use
the reference SHA-512 HKDF labels and ASCII stream ID. Encrypted frames use
ChaCha20-Poly1305 with the complete header as associated data and a monotonically
increasing 64-bit nonce. The reference source files and Git blob/SHA-256 hashes
are preserved in `analysis/carplay-research/screen-reference-manifest.json`.
See the pinned [screen implementation](https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/livi-screen-stream/src/lib.rs)
and [key derivation](https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/livi-cp/src/session_keys.rs).

The context is 248 bytes and allocates no heap. Its caller supplies two disjoint
buffers with an explicit capacity up to the reference eight-MiB body limit. The
native test selects one MiB per buffer. Output remains stable until its matching
token is consumed, so a decoder can apply backpressure without copying or losing
a frame. Consuming output clears only the used plaintext region; terminal
cleanup clears both complete buffers, the header and the key. A slow/partial
stream times out; stale epochs/tokens and counter exhaustion cannot rewind it.

Configuration is unauthenticated in the reference format, and reference-compatible
clear frame payloads shorter than a tag report `authenticated=0`. Codec detection
is not codec-configuration validation. A future decoder must validate its input
and capabilities. Encrypted authentication failure is terminal here, deliberately
stricter than the reference's drop-and-continue behavior. Owners must reserve a
unique stream ID per verified session and must never restart a stream with the
same key and reset counters. That session/listener ownership is still pending.

Validation passed:

- Eleven ARM groups check independent phone HKDF/AEAD bytes, fragmentation,
  retained output, stale tokens/epochs, config detection, short-clear marking,
  coalesced/unknown records, header/ciphertext/tag tampering, replay, EOF,
  timeouts/tick wrap, counter exhaustion, buffer overlap and capacity limits.
  Eight independently encrypted frames include a 131,072-byte plaintext. The
  full eight-MiB declared-body boundary is tested before payload accumulation;
  this is not a decode or decryption throughput test at that size.
- An actual executable on the original CE ROM derives the fixture stream key,
  reads a 97,756-byte encrypted screen stream in 24 fragmented file reads and
  exports six real 800x480 Baseline H.264 access units. All frame bytes and the
  39-byte AVC configuration match the independent Python phone fixture.
- The recovered frames decode on the PC with FFmpeg to exactly the same
  3,456,000 YUV420 pixel bytes as the original encoded source. Pixel SHA-256 is
  `e2144e86958df3deb307a35945c77279447e2884bf7035d0e841191fe3536a6c`.
  This is host decoding; no CE DSP or display rendering is claimed.
- Native backpressure/stale-token checks, clean EOF, buffer/key erasure,
  file-handle cleanup and source/artifact hashes pass. No post-dispatch CE
  exception occurs. The original firmware image retains its recorded hash.

Run `tests/validate_screen_stream.py`,
`tests/run_screen_native.py --isolated-host`, then `verify-screen-stream.py`.
Current small reports are in `carplay-screen/`. The verifier independently
derives the key, authenticates the captured wire, compares actual CE output
files and re-decodes them to compare pixels.

This run uses explicit fixture shared-secret material and CE file transport.
RTSP screen setup, unique stream-ID reservation, native TCP/USB screen transport,
timing/event channels, DSP decoder ABI, display integration, audio and CarPlay
input remain unfinished. The earlier hardware-decoder research identifies
promising OEM components but does not prove their layouts or performance. No
screen/video capability is advertised by the production receiver yet. Real MFi
authentication and physical iPhone/car acceptance remain open.
