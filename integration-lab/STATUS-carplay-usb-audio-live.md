# Negotiated USB audio/video — November 15, 2026

The native run and independent audit pass across all three USB epochs: 40 RTSP
requests, 35 typed event commands, 18 displayed video frames, 19 acknowledged
touch reports, 36 negotiated audio packets and 25,344 signed PCM samples. All
48 warmup/media callbacks arrive. First warmup callbacks occur after 216, 122
and 126 ms, within the unchanged 1500 ms limit. The read-only capture matches
226 DMA reads against the unchanged native driver's rendered halves.

This scenario extends the full three-epoch CE USB receiver test with an actual
encrypted PCM SETUP on the paired control TCP connection. The screen, events,
timing, HID and audio use the same USB iAP2/NCM link and production IPv6 stack.
Each epoch negotiates a distinct audio stream ID (801, 802, 803), 44.1 kHz stereo
PCM16, 352 frames per packet, and separate audio data/control UDP ports.

The unmodified independent phone model already supplies current phone audio
ownership in its activation notification. The native helper waits for a separate
explicit lab grant request, confirms factory processes are absent, acquires the
replacement audio mutex and creates a fresh Voice_Handler guard. It then grants
the local output lease. No native microphone/input lease is supplied. This is
test authority, not actual car source routing or a production takeover policy.

The receiver's real playback coordinator holds the complete audio SETUP reply
until the unchanged native driver finishes its four silent warmup buffers.
The Linux phone then sends authenticated RTP/PCM datagrams interleaved with the
screen frames. A read-only observer forwards each real waveOut write unchanged
and saves the exact copied little-endian samples for independent comparison.
The normal video, UI, touch, resource transfer and encrypted event assertions
remain enabled. Stream/full teardown and the final USB detach retire audio
alongside the existing screen/session owners.

Large live-run fixtures are on `D:\AzeraEmulators\usb-audio-runs`. A scoped boot
wrapper adds only that named root to the shared harness's existing fixture
allow-list; the shared harness and prior test evidence remain unchanged.

The first malformed test notification contained a duplicate main-audio entry;
the production parser rejected it atomically and did not activate the screen.
The duplicate was removed after checking the original phone-model message.

A later run reached waveOut but timed out during warmup. Its trace showed the
Windows host sink taking about 2.7 seconds to open after the guest audio clock
started. The first guest callbacks arrived only when timeout cleanup reset the
device. The next private host variant can open the host sink during emulator
boot using an explicit opt-in. This attempts host device opening on its output thread:
it queues no PCM, claims no emulated DMA channel and raises no guest interrupt.
Guest waveform handling, callbacks and 1500/500/250 ms deadlines are unchanged.
The original combined emulator/source and all earlier hosts are preserved.

```powershell
python carplay-ce/tests/build_usb_audio_preopen_host.py
python carplay-ce/tests/run_usb_audio_native.py --isolated-host
python carplay-ce/verify-usb-audio.py
```

The [saved reports and synthetic artifacts](carplay-usb-audio-live/) include a
SHA-256 manifest. Audio already in flight at unplug and selective audio ownership
withdrawal over this actual USB path remain the next lifecycle scenarios.
Earlier native audio tests cover those operations at a synthetic TCP boundary.

Synthetic MFi/phone credentials, the explicit
lab factory grant and emulator timing remain boundaries. No real iPhone/car
acceptance, physical speaker latency, factory mixing, microphone capture,
jitter/RTCP, compressed codec or shipping audio capability claim is made.
