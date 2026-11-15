# Queued USB audio retirement — November 15, 2026

The actual USB receiver now passes authenticated audio-only ownership loss with
native playback still queued, plus USB detach with incomplete native waveOut
headers. The visible scenario uses the labeled dashboard preview rather than
the diagnostic rainbow bars.

The first two connections receive paired, encrypted `modesChanged` notifications
that return only main audio (resource 2) to the accessory. At the respective
callbacks, three and two native headers remain genuinely pending: phase 3,
without either the callback's done flag or WHDR_DONE. Screen ownership, the
screen stream, authenticated RECORD and the independent local factory lease
remain active. The derived output token withdraws, audio UDP/playback retire,
and screen/full-session teardown continues through the same control connection.

The third connection holds the existing video frame, partial event and
unanswered command. A final PCM burst queues four native headers; three remain
incomplete when the detached USB worker reaches its stop boundary. The native
driver resets/unprepares/closes before the local guards and backend lease are
released. All sixty warmup/media callbacks are accounted for, including buffers
returned by reset. This does not claim that intentionally canceled samples
reached physical speakers.

The scenario negotiates 16 kHz mono PCM16 with 704 frames per datagram. Each
44 ms packet stays within the existing 50 ms limit. Its longer duration makes
real queued-buffer states observable through the USB/event path. No completion
flags, callbacks, audio samples or production 1500/500/250 ms deadlines are
faked or delayed. The stereo test remains a separate passing scenario.

The fixture keeps the USB read timeout short during final detach coordination
and removes its previous 100 ms pause before unplug. The resource gate and
receiver continue stepping after the protocol fixture's initial-ready flag;
otherwise the final queue marker could be missed despite actual PCM writes.
These changes coordinate the emulator test without changing driver deadlines.

Independent audits verify 40 control requests, 35 typed native commands, two
additional incoming audio-resource notifications, 18 displayed frames, 48 sealed
PCM packets and 33,792 copied signed samples. A read-only capture matches 275
DMA reads to the unchanged native driver's render outputs. Warmup first
callbacks occur after 213, 123 and 133 ms. All audio/USB/session handles retire.

```powershell
python carplay-ce/tests/run_usb_audio_lifecycle_native.py --isolated-host
python carplay-ce/verify-usb-audio-lifecycle.py
python carplay-ce/tests/archive_usb_audio_lifecycle.py
```

The [saved synthetic evidence](carplay-usb-audio-lifecycle/) has a SHA-256
manifest. Synthetic MFi/phone credentials, explicit lab factory authority,
private HCD-abort-fix ROM and host-sink preopen remain boundaries. Real factory
source routing, MFi/iPhone/car acceptance, microphone capture, jitter/RTCP,
compressed formats, physical speaker latency and shipping capability
advertisement remain unfinished. The dashboard is a simulated phone UI.
