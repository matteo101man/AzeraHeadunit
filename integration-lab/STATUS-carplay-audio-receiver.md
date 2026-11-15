# Nonblocking audio receiver coordination — November 15, 2026

`audio-receiver.c` now coordinates authenticated audio admission and copied CE
playback. It requires a separate output grant from the resource owner, opens
the exact negotiated PCM format, queues the existing four silent warmup
buffers, and holds the entire SETUP reply until callbacks establish readiness.
There is no sleep or wait loop in the production coordinator. Other receiver
work can continue during warmup.

The shared TCP adapter gains `cp_channel_ip6_step_gated`, with its ordinary
step calling the same implementation with no gate. Its context layout stays
unchanged. A false gate queues no TCP bytes and advances no protocol response
state; existing epoch checks, bounded passes, timeouts and stop callbacks still
apply. The audio coordinator must be stepped before transport pumping, and its
output-ready callback must gate every pump. Even an accidentally ungated call
cannot commit an unready audio cookie; it fails the commit and retires media.

Once ready, the final encrypted reply byte commits the existing audio session.
The coordinator receives, endian-converts and copies fresh PCM into the driver,
consuming the packet token only after submission succeeds. A full driver queue
retains a fresh packet; existing 250ms plaintext expiry discards stale data.
Output grant revocation stops the audio stream and retires the driver while
preserving the recorded screen session. A fresh grant and fresh stream ID can
reopen audio. Revocation or warmup failure while a success reply is held is
terminal, so that success is never sent for an unavailable device.

Driver reset/unprepare/close failures retain native ownership for later cleanup,
including after control-channel erasure. No audio grant is inferred from
pairing, RECORD, a successful reply or a screen notification. The coordinator
does not acquire factory resources or capture a microphone.

Twelve compiled ARM groups cover absent grants, real warmup-owner callbacks,
partial TCP writes, exact signed PCM copies, queue backpressure, expiry,
revocation, reopened grants, native API failures, retained cleanup, accidental
gate bypass and selective/full teardown. The original TCP, application
admission, enrollment and resident-bus receiver tests also pass with the added
optional transport entry point.

The original-ROM test uses the production coordinator and gated TCP loop, not
manual PCM submission from the probe. It leaves TCP write budget available
during warmup, so the gate itself must hold every SETUP byte. Three native
driver warmups, ten control exchanges, six final-byte checks and 36 negotiated
Ethernet/PCM packets complete. Thirty-two normal wave callbacks and four
revoked in-flight buffers retire. Read-only original-renderer/DMA comparison
remains part of the same run. A callback observer counts completions and then
calls the production callback; it does not change samples or driver results.

The [reports and synthetic artifacts](carplay-audio-receiver/) retain the
evidence. The independent native audit replays pairing, encrypted session
replies, negotiated keys, packet checksums/samples, cleanup and DMA comparisons.
The existing screen/USB admission regression passes all three connection
cycles, 35 typed commands, nine permanent screen transfers and final unplug
cleanup with the changed transport adapter. This remains a screen regression,
separate from the audio test's synthetic TCP boundary.

```powershell
python carplay-ce/tests/validate_audio_receiver.py
python carplay-ce/tests/validate_control_channel_ip6.py
python carplay-ce/tests/validate_app_channel.py
python carplay-ce/tests/validate_service_receiver.py
python carplay-ce/tests/run_usb_admission_native.py --isolated-host
python carplay-ce/verify-usb-admission.py
python carplay-ce/tests/build_audio_receiver_native_support.py
python carplay-ce/tests/run_audio_receiver_native.py --isolated-host
python carplay-ce/verify-audio-receiver.py
```

The native test's phone, TCP queues/peer metadata and independently authorized
output grant are explicit fixtures. IPv6/UDP, pairing, session negotiation,
copied PCM, waveOut and the original driver are real native code. The new
coordinator is not yet wired into the installed resident USB worker, and /info
still advertises screen-only capabilities. Binding it to that worker and to
authenticated audio resource/factory policy is next. Physical iPhone/MFi/car
acceptance, multi-stream mixing, jitter/RTCP, compressed codecs and microphone
capture remain unfinished. Shipping installation and factory takeover remain
disabled.
