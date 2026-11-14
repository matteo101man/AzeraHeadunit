# Phone microphone continuation

This unit adds real companion capture implementations and a common bounded audio
packet contract. Phone-to-CE Wi-Fi/USB transport and the headunit's phone-source
workers are still not implemented; their source cards remain unavailable. The
current headunit app remains630272bytes/SHA3d73cc181323bdd0c513436000a8ca9862bf0a3b592faa738215f16e90757145.
The previous sealed ZIP is unchanged and does not include these additions.

## Code and completed evidence

- `phone-bridge/shared/microphone_stream.h`: fixed16-byte requests /672-byte
  responses (320 PCM16 mono samples,16kHz), four credits, source/epoch/sequence
  validation,250ms end-to-end freshness using CE request time, no allocation.
  Requires separately authenticated confidential transport and explicit consent.
- `phone-bridge/tests/microphone_wire_test.py`: production ARM receiver chained
  into the real microphone gain/meter, plus real Java/Swift encoder binaries;
  64 independent vectors/20480 samples, malformed input/replay/source handover/
  expiry/clock rollover/exhaustion/clipping all pass. Report under tests/build/
  microphone-wire/validation.json. Swift standalone compiler is
  /opt/vphone/toolchains/swift-6.4.1-RELEASE-ubuntu24.04/usr/bin/swiftc in VPhoneLab.
- Android `MicrophoneCapture.java`: actual AudioRecord16kHz mono, nonblocking
  reads, AudioTimestamp monotonic frame positions, four-credit queue, explicit
  capture, stop/foreground cleanup. MainActivity has a local preview and level
  bar; RECORD_AUDIO permission and a private lab instrumentation runner are added.
  No production audio files/listener/background recording service.
- Android APK now SHAae1927437d8fbd4f268f74d957b6a604406b80688a0fe5e6f40ab54f21697d61.
  Build via phone-bridge/android/build.py. Its previous BLE/file proofs need
  refresh before a whole-app/package claim; BLE implementation files unchanged.
- iPhone `AzeraMicrophoneCapture.swift`: explicit microphone permission,
  AVAudioEngine/tap,16k mono PCM conversion, host-time based queue rejection,
  bounded credits, stale preview clearing, background/interruption stop. UI has
  local preview; NSMicrophoneUsageDescription added. `build.py` now reproducibly
  builds and pins IPA/source/plist using the existing Apple SDK/xtool. Latest
  IPA336518bytes SHAb403a2ff6c48ff8a0fe6300703e745b8c4574dbc2030506ba731655df5fa3144;
  compilation passes. Current metadata accurately has installedInVM=False,
  launchedInVM=False, microphoneCaptureInVMTested=False.
- Actual task-ATD AudioRecord test produces12 fresh credited packets, rejects
  duplicate credits, refuses permission denial and joins on stop. Its captured
  signal is220.183Hz, not the requested injected500Hz. The strengthened report
  `phone-bridge/tests/android-microphone-validation.json` intentionally has
  passed=False, injectedToneVerified=False, captureFramesValidated=True. Do not
  call this a passed external injection test.
- `android_frame_arm_test.py` passes the actual captured packet through the
  production ARM packet parser and DSP. Peaks8192/32768/32768 at Q8gains64/256/1024;
  clips270 samples at4x. Every sample/freshness checked; CE request/arrival clocks
  are fixtures. No socket/native CE phone-source UI or physical mic claim.

## Emulator diagnosis and current state

Windows emulator37.2.13 repeatedly exited during injectAudio; representative
minidump: AV0xc0000005, read address0x58, module offset0x35d378. An isolated
official36.5.11 backend showed the same issue with disabled input. The launcher
had missed spaced CRLF INI values, so virtual input was still disabled; it now
robustly enables/verifies hw.audioInput=yes. The first diagnosis selected Intel
HDA, but the Android kernels only provided virtio_snd. Current upstream Virtio
source also registers audio_forwarder callbacks, so HDA was not required. Both
launchers now retain Virtio. No real host microphone is enabled.

Older backend fully downloaded/extracted:
D:/AzeraEmulators/audio-backend-15261927/validation.json. Official archive
418625872bytes SHAe768552aed01356784c71ad26b6493340101cea56f38d17396efea638248f024.
No need to download again. It does not overwrite the installed SDK.

The existing ATD AzeraPhone/emulator-5556 is running on that older backend;
Windows launcher PID34892 (revalidate process before relying on it). Its session
metadata is D:/AzeraEmulators/android-session.json. Localhost gRPC8556 is enabled
and protected by the ephemeral token in its discovery INI. Never print/store the
token. Python test uses D:/AzeraEmulators/ble-venv/Scripts/python.exe; grpcio-tools
is now installed in that task venv. The test reads the actual backend's proto.

The iPhone VM was launched with Start-iOS.ps1 -Usb -Coordinated, Windows host
PID71028; its existing guard detected4854168KiB free RAM, requested clean shutdown
and terminated VPhoneLab. Launcher/guard exec session29508 reached exit0. No VM is
currently running from this unit. Old metadata is not a live process. Latest
new IPA has NOT been installed. Next VM attempt should avoid concurrent SDK
compilation and test the actual resource state; retain the Windows memory guard.

## Full image completed; forwarding failure remains

`prepare-android-audio-image.py` exec21878 reached terminal success. Full AOSP
Android35 default x86_64 revision2 is verified/extracted, separate AzeraPhoneAudio
on5558,2GiB RAM/two CPUs. Archive782404023bytes, repository SHA1
2d857d170c0d1b827149565da34b3383e5306f7f, SHA256
6dd7de33e63ef105cf2fabea6badda1dbe7665c96d8908e5f6e1407e63ff4556.
Metadata D:/AzeraEmulators/audio-image-validation.json. Do not download again.

Full image first boot with HDA/no Virtio had no ALSA cards and returned the same
220.183Hz HAL tone. Latest completed runtime report is for that full-image run:
captureFramesValidated=True,12 packets, permission/duplicate/stop checks pass,
but passed=False / injectedToneVerified=False. Its packet hash is unchanged from
ATD. Start-Android-Audio.ps1 then restored default Virtio; a new guest boot exposed
VirtIO SoundCard at pci0000:00:02.0. Despite that, injectAudio still terminated the
emulator after AudioRecord reported recording. Launcher PID3308 is confirmed
gone, and adb lists only emulator-5556. Full-image session metadata is historical,
not a live process. There is no active download, CE codec probe or full-image test.

The current capture test supports --full-image and validates500Hz waveform
identity, not just nonzero data. Keep this failure distinct from actual AudioRecord
API/packet processing success. Do not claim external injection works. Further
emulator routing diagnosis is possible, but prioritize real authenticated audio
transport/CE source integration using a clearly labeled emulated HAL fixture;
the test signal choice must not substitute for the actual phone-source feature.

Next implementation remains authenticated bounded Wi-Fi/USB audio transport,
CE phone source handover/worker integration, iPhone runtime capture tests,
speech SDK PCM routing, native regressions and package refresh. Native wired
CarPlay remains an explicit implementation deliverable in UI-CARPLAY-MIC-WORK.md.

## Native CarPlay framing progress during image preparation

`carplay-ce/ntb.c/.h` now port the first USB network framing component from pinned
public LIVI.76 vectors match the real Rust implementation, all5 original Rust
tests pass,26 malformed cases/500 mutations pass on ARM, and the actual port
passes an original-CE-ROM private codec probe. Its run34301 reached terminal
success; there is no live CE process. `carplay-ce/verify.py` passes, preserving
license/NOTICE/attribution and explicitly marking all USB backend/iAP2/auth/video/
full-session integration false. Details: STATUS-carplay-ntb.md. Normal app is
unchanged and not linked to this GPL component; add its required About attribution
when integrating. No native CarPlay session is established.
