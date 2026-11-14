# Phone microphone path in progress

The headunit's car-microphone settings page is integrated. Android and iPhone
source cards still show unavailable because live phone-to-CE transport is not
connected. The existing sealed network bundle predates the microphone work.

Both companion sources now have explicitly started local microphone previews.
Android uses AudioRecord, monotonic audio-frame timestamps and a four-credit
queue. iPhone uses AVAudioEngine input taps, conversion to mono PCM16 at 16 kHz,
host-time stamps, a bounded credit queue and foreground/interruption cleanup.
Microphone permission is requested explicitly. No production capture code writes
audio files, starts a network listener or enables a background recording service.

The new unsigned iPhone IPA compiles against the installed Apple SDK. That is
not evidence that this VM exposes a usable microphone, or that the iPhone phone
source is integrated with the headunit. Build/install/capture/transport are
separate acceptance steps. Physical phone signing is also unfinished.

## Packet contract

`shared/microphone_stream.h`, Android `MicrophoneWire.java` and iPhone
`AzeraMicrophoneWire.swift` implement the same little-endian contract. The header
is versioned by its magic. Phone source IDs match the headunit DSP: Android2,
iPhone3. There is no allocation in the CE receiver and only four credit slots.

| Offset | Request,16 bytes | Response,672 bytes |
|---|---|---|
|0|ASCII AZQ1|ASCII AZM1|
|4|epoch,u32|source,u32|
|8|credit,u32|epoch,u32|
|12|source,u32|frame sequence,u32|
|16|—|echoed credit,u32|
|20|—|sample count320,u32|
|24|—|sample rate16000,u32|
|28|—|PCM byte count640,u32|
|32|—|320 signed16 little-endian mono samples|

The receiver starts only after a caller establishes an authenticated confidential
transport and explicit recording consent. These codecs do not provide pairing,
authentication, encryption, socket I/O or microphone permission by themselves.
Never expose them directly as an unauthenticated network microphone service.

CE issues a credit with its local monotonic tick. The phone must use samples
captured after receiving that credit; it cannot relabel older buffered audio.
The response echoes the credit. CE accepts only outstanding credits no older
than250ms, including transit/queue time, with the correct source/epoch and an
increasing frame sequence. It consumes each credit once. End clears credits and
the active source; restart requires a greater epoch. IDs never wrap.

The receiver passes the request's original CE tick to the gain/meter core as a
conservative freshness timestamp. Thus neither draining a network queue nor a
phone timestamp from a different clock can make delayed audio appear current.
This property assumes the authenticated phone sender follows the capture-after-
credit rule; a malicious authorized sender could fabricate audio. Stream adapters
must read the exact bounded frame with deadlines and close on malformed input.

At50frames/second, audio frames require33,600bytes/second and requests add800:
34,400bytes/second before TCP/TLS overhead. The existing BLE file framing does
not provide this streaming path. Wi-Fi/USB transport capacity, source handover,
reconnect and native CE integration remain required measurements/implementation.

## Evidence and emulator failure

`tests/microphone_wire_test.py` executes the actual ARM credit receiver chained
into the existing production gain/meter, and real Java and Swift encoder
binaries. It compares64 frame vectors /20,480 PCM samples against an independent
Python oracle and exercises malformed headers, replay, stale/future credits,
bounded admission, source handover, timer rollover, exhaustion and clipping.
This is not a phone capture or native transport test.

The Windows SDK emulator37.2.13 repeatedly exited during its injectAudio RPC,
with an access violation in qemu-system-x86_64-headless.exe (observed module
offset0x35d378). Enabling the audio engine/virtual input, changing delivery mode
and first opening AudioRecord did not resolve it. The host microphone was
disabled; no microphone samples from the computer were used. Android did report
that AudioRecord had entered recording before the last injection failure.
This evidence is insufficient to mark the nonzero capture test passed.

The older official emulator36.5.11 is now extracted in its own directory without
replacing the installed SDK. `integration-lab/start-android.ps1 -MicrophoneFixture
-PreviousAudioBackend` selects it only when no task AVD is running. The launcher
now handles the emulator's spaced/CRLF INI syntax and verifies virtual audio input
is actually enabled; it also selects Intel HDA for the gRPC forwarder's card path.
The existing ATD now captures and produces packets without a native emulator crash.

A stronger waveform check found that ATD returns approximately220.183Hz full-scale
audio even when500Hz is injected. Its guest reports no ALSA sound cards and uses
audio.primary.default.so. Thus this is evidence of actual AudioRecord execution
over an emulated HAL test signal, not faithful external injection. The runtime
report deliberately records passed=False / injectedToneVerified=False while
captureFramesValidated=True,12 packets, duplicate-credit refusal, permission-denial
refusal and joined stop are independently checked. The initial nonzero-only test
was too weak to establish input fidelity and has been strengthened.

`tests/android_frame_arm_test.py` feeds that real AudioRecord packet into the
actual production ARM receiver and gain/meter. It checks every sample at0.25x,
1x and4x, clipping and freshness. Request/arrival clocks are fixtures; this is
not a phone-to-CE socket or native CE phone-source UI proof.

`integration-lab/prepare-android-audio-image.py` is downloading a separate full
AOSP Android35 default x86_64 revision2 image, repository SHA1 checked before
extraction. It will create AzeraPhoneAudio on port5558,2GiB RAM/two CPUs, without
altering the original AzeraPhone ATD. Start it using Start-Android-Audio.ps1, enable
its localhost gRPC endpoint, then run android_microphone_test.py --full-image.
The full image download/verification/extraction has completed. Its archive is
782404023bytes, SHA256 6dd7de33e63ef105cf2fabea6badda1dbe7665c96d8908e5f6e1407e63ff4556.
Do not download it again.

The first full-image test also returned220.183Hz with no ALSA card when Virtio
was disabled. Source inspection showed that the current Virtio implementation
does register the forwarder's voice callbacks; assuming HDA was required was
incorrect. The launchers now retain Virtio. The full guest then exposed an ALSA
VirtIO SoundCard, but injectAudio still terminated the emulator after AudioRecord
entered recording. Faithful external audio injection is therefore still not
validated. The full image remains available for further routing diagnosis.

The new iPhone IPA compiles with AVAudioEngine and the microphone purpose string.
The guarded3GiB iPhone VM was stopped by its existing low-memory guard during
boot, before installing the new build. Installation, preview/capture and runtime
permission/interruption tests therefore remain incomplete. The guard reached
terminal; do not mistake its old session metadata for a still-running VM.

Primary API references:
[Android AudioRecord](https://developer.android.com/reference/android/media/AudioRecord),
[Apple input node](https://developer.apple.com/documentation/avfaudio/avaudioengine/inputnode),
[Apple recording taps](https://developer.apple.com/documentation/avfaudio/avaudionode/installtap(onbus:buffersize:format:block:)),
and [emulator host-audio defaults](https://developer.android.com/studio/releases/emulator).
