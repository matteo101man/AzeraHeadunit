# USB receiver audio wiring — November 15, 2026

Both tests pass on the same host binary. The USB audit verifies three protocol
epochs, 37 control requests, 35 typed event commands, 19 decoded pictures,
18 displayed frames, 19 acknowledged touch reports and nine permanent resource
transfers. The separate audio audit verifies two encrypted ownership changes,
36 negotiated PCM packets, 20,736 signed samples, 32 native driver completions
and 39 DMA reads; withdrawing audio ownership retires four queued buffers.
The [saved reports and synthetic fixtures](carplay-usb-audio/) retain both runs'
scope limits and a SHA-256 manifest. Full USB/video replay uses the pinned local
run directory; original firmware and emulator executables are not bundled.

The private CE USB receiver test now binds the production audio session and
playback coordinator to the actual control-channel network loop. Its output
gate wraps every control write. The paired event service applies screen/audio
ownership atomically, then the local authority gate derives the playback token.
The screen, event, timing and audio paths share the same session and stream-ID
ledger. The audio data/control UDP slots are distinct from discovery and timing.

This first USB integration checkpoint deliberately supplies no factory-audio or
microphone grant. Its screen-only phone model does not negotiate an audio stream.
The receiver must leave waveOut and audio UDP unopened, submit no PCM, preserve
all screen/touch behavior, and retire every audio context on each detach. Binding
the implementation does not advertise audio capability or acquire factory sound.

The combined emulator is built in `D:\AzeraEmulators\carplay-usb-audio-*`.
It combines the verified iAP2/NCM USB model with the original-driver-derived
44.1 kHz clock and 8,320-byte alternating DMA halves. The build checks 4,410 USB
baseline assertions and 1,038 composite assertions, pins all source/generated
files, and preserves the seven original C: hosts and both prior D: audio hosts.
DMA capture is opt-in and read-only. No guest return values or audio completion
deadlines are changed by this composition.

Run the USB and original-ROM audio tests sequentially; the emulator lease refuses
concurrent CERF processes:

```powershell
python carplay-ce/tests/build_usb_audio_host.py
python carplay-ce/tests/run_usb_audio_host_native.py --isolated-host
python carplay-ce/verify-usb-audio-host.py
python carplay-ce/tests/run_audio_resource_composite_native.py --isolated-host
python carplay-ce/verify-audio-resource-composite.py
```

The audio test exercises paired ownership, warmup, negotiated UDP PCM and native
driver/DMA checks on the same emulator binary, with the original ROM. Its control
delivery and local factory grant remain explicit fixtures. The USB test uses the
existing private HCD-abort-fix ROM and actual CE USB/network transport. These are
two separate runs; they do not prove simultaneous negotiated USB screen/audio.

Next: send authenticated audio ownership and SETUP/RECORD through the real USB
peer, obtain an explicit lab factory grant, and verify concurrent PCM/video,
ownership withdrawal, selective teardown and unplug with native audio in flight.
The audio-only native proof already covers these audio lifecycle operations at
its documented synthetic control boundary. Actual factory acquisition/routing,
native microphone capture, jitter/RTCP, compressed formats, real MFi credentials
and physical iPhone/car acceptance remain open. The shipping profile stays
screen-only and factory takeover stays disabled.
