# CarPlay audio port in progress - November 15, 2026

The [new clock checkpoint](STATUS-carplay-audio-clock.md) now passes native PCM
playback on a separate emulator. This page preserves the earlier failures and
its original scope.

The native C port now has a duplex authenticated RTP packet layer, PCM16 byte
conversion and a bounded Windows CE playback owner. Audio is not yet connected
to RTSP SETUP or the installed application, and native low-latency playback
has not passed. The existing screen/touch CarPlay checkpoint is unchanged.

`carplay-ce/audio-stream.c` derives separate playback and microphone keys from
the paired stream ID. It implements the reference's 12-byte RTP header,
ChaCha20-Poly1305 ciphertext/tag and trailing little-endian 64-bit nonce. Its AAD
contains timestamp and SSRC; the first four RTP bytes, including sequence, are
not authenticated by this wire format. Sequence is advisory. A 64-packet replay
window supports bounded UDP reordering, without accepting duplicate packets or
advancing on authentication failure. Crypto nonces never wrap. A pending output
has a 250ms lifetime; expiration wipes PCM but retains replay history and keys.
The module allocates no heap memory and has a 160-byte ARM context plus one
caller-owned plaintext buffer of at most 8KiB.

The [pinned upstream packet implementation](https://github.com/f-io/LIVI/blob/64a05b68358db52ed887169143afd5944fd6f1f7/native/crates/livi-audio/src/stream.rs)
and [microphone uplink](https://github.com/f-io/LIVI/blob/64a05b68358db52ed887169143afd5944fd6f1f7/native/crates/livi-audio/src/uplink.rs)
are compiled into a development-only Rust oracle. Packet functions remain
unchanged. The Linux socket/thread module is excluded at its module boundary;
fixture API bindings and RustCrypto supply the external dependencies. All 20
upstream packet tests pass. The reference cache is separate from earlier LIVI
research, with hash-pinned sources, licenses and a Cargo dependency lockfile.
Based on LIVI by Lasse Heitgres; existing GPL/NOTICE terms remain applicable.

Nine ARM groups compare native packets with Python cryptography and the
unchanged Rust packet code. They check both key directions, eight payload sizes
through 8KiB, 18 exact uplink packets, rollover, replay/reordering, tampering,
stale epochs, output expiration, buffer overlap, exhaustion and 560 signed PCM
sample conversions. Compressed audio can be carried as authenticated payload;
AAC/Opus decoding is not implemented by this module.

`audio-playback.c` and `ce-audio-playback.c` provide copied S16LE buffers and the
native waveOut ABI. Four buffers accept complete mono/stereo frames and at most
50ms per packet. A separately arbitrated output lease is required; pairing,
RECORD and screen ownership do not supply it. Revocation stops submission.
Failed open/prepare/write/unprepare/reset/close calls retain ownership and the
native error until explicit cleanup succeeds. Driver callbacks only mark the
matching header; the worker unprepares and erases it. ARM context is 33,016 bytes.
Six ARM groups exercise these paths, including authenticated stereo RTP through
PCM conversion and the actual CE adapter entrypoints with mocked wave APIs.

There is an explicit warm-up phase: four silent 10ms buffers must complete within
1500ms before real PCM is accepted. Normal playback keeps its 500ms completion
watchdog. The packet layer's 250ms freshness limit is unchanged. A caller must
finish warm-up before starting phone audio. This phase passes ARM lifecycle
tests; it has not resolved the native emulator's steady-state callback delay.

The original-ROM test exposed a real integration failure. On device 1, five
packets decrypted correctly and four reached waveOut, but callbacks did not
free a slot within the fifth packet's freshness budget. A later observation
records eventual completion without changing that failed result. A dedicated
diagnostic measured four buffers at 16k mono, 44.1k stereo and 48k stereo with
640/1408/4096/8192-byte submissions. Stereo batches often completed around
616-627ms; the 16k mono cases stalled or made little progress. All 12 diagnostic
open/reset/unprepare/close rounds completed. Diagnostic success means the
measurements and cleanup passed, not that playback met the requested latency.
The 22.05k mono warm-up experiment still failed during steady-state delivery.
Device 0 additionally triggered a host stack overflow while executing the
emulated driver, with no guest completion record.

These are emulator observations, not measured car limits. A likely mismatch
needs investigation: `omap3530_audio_player.cpp` obtains its sample rate from
the EVM TWL4030 codec model, whose default rate is 8kHz. The Azera registry loads
`saf7730wav.dll` and supplies McBSP2/TDM clock and format settings. The
SAF7730 clock and format cannot be inferred from the EVM codec setting. No
rate override or synthetic completion was added to make the test pass.

The next steps are to establish the Azera DSP/McBSP clock and channel layout,
correct the private emulator model with evidence, then finish native output and
capture. RTSP audio admission, UDP transport/control, jitter/playout scheduling,
codec decoding/resampling, audio-resource/app-state negotiation, microphone
uplink capture, factory source arbitration and real phone/car acceptance remain
unfinished. The installed UI still does not advertise working CarPlay audio.

Evidence in [carplay-audio](carplay-audio/) preserves the passing ARM/oracle
reports, failed native runs, driver measurements and expanded diagnostic sources.
No firmware was flashed, no factory startup enabled, and no Xcode download was
started. New development artifacts remain small and local caches are reused.

```powershell
python carplay-ce/tests/fetch_audio_reference.py
python carplay-ce/tests/build_audio_oracle.py
python carplay-ce/tests/validate_audio_stream.py
python carplay-ce/tests/validate_audio_playback.py
python carplay-ce/tests/run_audio_playback_native.py --isolated-host
# Native playback currently fails; its report must remain a failure.
python carplay-ce/tests/run_audio_driver_diagnostic.py --isolated-host
```
