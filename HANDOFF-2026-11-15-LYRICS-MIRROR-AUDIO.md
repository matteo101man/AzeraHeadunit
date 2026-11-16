# G Market lyrics, iPhone mirroring and factory audio — paused November 15, 2026

The user explicitly requested a handoff and stopping point. Feature work and
test runs are stopped. Resume only when the user asks. This is the newest
handoff and supersedes older pause documents for these areas.

## Actual stopping point

The requested end-to-end feature set is **not complete**. This session added
working components and emulator evidence, plus an untested driver connection.
Do not describe component tests as an integrated G Market phone feature.

The latest pushed commit remains `9770115` on `main` in the private repository
https://github.com/matteo101man/AzeraHeadunit. This session's changes are local,
uncommitted and unpushed. No car hardware was connected or flashed. No unified
release package was sealed. No active goal exists and no new agents were used.

| Area | What exists now | What is still missing |
|---|---|---|
| Synced lyrics | Native G Market page 21, adjacent/manual LRC loading, verified OEM playback-clock observer, centered three-line display, timing adjustment, pause/seek/source-loss handling | Standalone USB/CD decoder/source ownership is absent, so real standalone playback cannot currently supply that verified clock |
| Android fallback | Explicit foreground paired LAN service; real offline Vosk engine consumes supplied digital PCM and returns timed text; production ARM message code tested against the actual Android AVD with mic denied | Continuous CE music tap/resampler, CE network/session worker and G Market result UI/enable control; physical phone and singing accuracy |
| iPhone fallback | Supplied-PCM, on-device-only Speech implementation compiles | It is not instantiated or wired to a paired service/UI; recognition authorization/model availability and runtime acceptance remain open |
| Wired iPhone video | Production ARM USBmux, mutual PSK crypto and RGB565 reassembly passed against actual iOS VM ReplayKit/CryptoKit over virtual USB | G Market display integration; full-phone broadcast extension; physical phone/CE timing, audio and touch acceptance |
| CE USB driver | New mode 5 uses existing native CE USB_FUNCS transfer/cancellation code, new ARM client and public frame mapping; actual CE DLL builds | New exact-driver live test is written but **has not run**; frame mapping has no G Market consumer; session/reconnect/stop UX needs testing |
| Factory audio | Prior wave output, buffering, codec and uplink components remain; new read-only OEM clock evidence | Actual non-radio factory source acquisition, amp/DAC route, call/reverse arbitration, source-owned continuous PCM capture and integrated acceptance |

## Passed evidence

1. `usb-sky-menu/source-replacement/validate-lyrics-core.py` passed 25 ARM
   checks: UTF-8/surrogates, repeated LRC timestamps, stable sort, offsets,
   blank cues, pause/seek selection and malformed-input clearing.
2. `validate-codec-clock-original.py` executed the actual original ARM getter
   and setter against seeded disposable memory. Verified position/duration
   units and pause/seek behavior; original DLL bytes unchanged.
3. `validate-lyrics-ui.py` passed five full integrated ARM UI groups. CE file,
   scheduler, source and memory-read APIs are explicit fixtures. Covered async
   load, adjacent file, manual selection, cue/timing updates, pause/both seek
   directions, source loss, track change, malformed/missing files and joined
   shutdown. Reports: `source-replacement/build/lyrics-core/*.json`.
4. `phone-bridge/tests/test_ios_stream.py` passed production ARM client tests
   against an independent synthetic USBmux/crypto peer: fragmented/coalesced
   reads, 32KB record, wrong proof/tag, revoked generation, wipe and stop.
5. `integration-lab/android-lyrics-validation.json`: actual AVD native model,
   synthesized speech fixture, microphone permission denied, all eight expected
   words matched; duplicate input refused and worker joined.
6. `integration-lab/android-lyrics-service-validation.json`: actual Android
   paired service, independent Python encrypted client, wrong-key refusal,
   fresh mutual PSK authentication, digital PCM input and timed text output.
7. **Latest Android proof:** `integration-lab/android-lyrics-native-validation.json`
   also executes `phone-bridge/ce/music-wire.c` as ARM code to generate the PCM
   messages and validate actual phone replies. All eight fixture words matched,
   mic permission denied/restored. Host sockets/crypto client remain a boundary;
   this is not a CE network worker or source-tap test.
8. **Latest iPhone proof:** `integration-lab/ios-native-app-stream-validation.json`
   passed actual VM USB -> production ARM USBmux/PSK -> production RGB565
   reassembler: three distinct 208x480 frames, mutual auth, 15 keepalives and
   authenticated stop. Host callbacks provide USB transfers, entropy and ticks.
   App-only; no native CE callback, physical timing, full-phone capture or audio
   claim. Files in `D:/AzeraEmulators/ios-native-mirror/1794779175512611400`.
9. `python iphone-usb/ce/build-ce.py` passed after the new mode-5 driver code.
   All named imports resolve in the supplied original ROM. DLL SHA256:
   `7f2cf49debec39cbcacec984b6f3baa2c8c6aabfe7e2724d40792427866f4e03`.
   This is a build result, not a passed new driver runtime test.

The full G Market build passed earlier in this session, but should be rebuilt
after the final lyrics shutdown/poll edits. The historical phone UI test also
passed; refresh final source pins only after final changes. Do not overwrite
old passed evidence with claims about later source revisions.

## Main code added or changed

- `usb-sky-menu/source-replacement/runtime/lyrics.{h,c}`: bounded no-I/O LRC
  parser/selector. `runtime/codec-clock.{h,c}`: read-only exact-build observer.
- `ui/lyrics.c`: retained file worker, page rendering and lifetime. Integrated
  through `ui/pages.c`, `ui/storage.c`, `ui/scene.c`. `gm_lyrics_phone_enabled`
  currently exists but is unused: there is **no functional phone fallback UI**.
- `phone-bridge/android/src/local/azera/bridge/`: `MusicModel`,
  `MusicTranscription`, `MusicWire`, `MusicServer`, `PairedChannel`, two
  instrumentation runners, MainActivity service controls. Manifest and build
  package pinned Vosk/JNA/model assets and full license texts.
- `phone-bridge/ce/music-wire.{h,c}`: no-I/O ARM protocol owner. New nonzero
  source epoch, readiness, strict sequence/timestamp checks, 16k mono S16LE,
  UTF-8 result validation and stale-text clearing. Needs network and UI owners.
- `phone-bridge/tests/music-arm.c`, `music_native.py`: ARM harness used by
  `test-android-lyrics-service.py --native`.
- `phone-bridge/iphone/AzeraMusicTranscription.swift`: supplied PCM only,
  Speech consent and on-device recognition required, bounded queue. Compiled
  but not connected. Package/plist/build files include it.
- `phone-bridge/ce/ios-stream.{h,c}`: serialized USBmux + shared PSK protocol.
  Caller supplies bounded cancellable I/O, RNG, clock and generation lease.
- `iphone-usb/ce/app-screen.h`: public pixel/status mapping, no keys.
- `iphone-usb/ce/app-worker.h`: **new, runtime untested**, included from
  `driver.c`; command 5 starts, command 6 stops; reads `AzeraMirror.pair` beside
  the DLL (40 bytes: ASCII `AZMR0001` + 32-byte app-session PSK); original native
  transfer lifetime retained. `build-ce.py` now links existing crypto archive.
- `integration-lab/test-ios-native-driver-stream.py`: **written, never run**.
  Attempts actual built DLL callbacks against actual VM USB with CE API
  fixtures. It needs a fresh active capture/key. Debug this before any claim.
- `integration-lab/test-ios-native-app-stream.py`: passed portable native
  client proof; `copy-ios-mirror-key.py`: private VM key setup helper.

## Important constraints and findings

- `ui/music-spectrum.c` copies 1024-sample visualization snapshots every ~80ms.
  This is not continuous PCM and must never be fed to recognition as if it were.
  In standalone mode its controller-authority gate is unavailable anyway.
- `runtime/ce-runtime.c` implements `gm_port_start` for **radio only**.
  `gm_mode_port.authority` is null. Source dispatch or LOCAL software authority
  alone does not establish a real speaker route. Do not mint an audio lease or
  keep a voice route open to make a music test appear integrated.
- Supplied original `LibMMCodec.dll` SHA256 is
  `c12b131c530494b81b8f50f13ec337111d40633da087cf554ef29785226419f7`.
  Class object RVA `0x506068`; path +4, status +0x10, duration +0x14,
  current position +0x1c. Export image-width RVA `0x138e0` anchors the base.
- Wave ring evidence: wave handle RVA `0x525a7c`, four headers `0x5259fc`,
  type/rate/channels `0x140ca0`, four buffers of `0x4800` bytes. A future tap
  needs verified contiguous played deltas, refill/teardown/seek race checks,
  overrun rejection, resampling, real ownership and source epochs.
- Android generic SpeechRecognizer may ignore supplied input and open the mic.
  Do not use it. Vosk consumes supplied PCM with no capture/cloud fallback.
- Current Android service is foreground-only and stops when Activity pauses.
  Actual singing recognition quality is unmeasured; all words matched a
  synthesized speech fixture, not a song. Missing LRC does not guarantee useful
  lyrics from the model. Android API 28+ for current encrypted service.
- `ios-stream` transmit currently fails if the peer window is exhausted rather
  than pumping ACKs. Fine for this mirror receive/stop test; continuous duplex
  music PCM needs proper flow control before reuse.
- New driver mode 5 is one attempt per attachment under the existing worker
  policy. Reconnect, UI stop acknowledgement, malformed data, stale-frame
  clearing, abandoned transfer and cleanup behavior require new runtime tests.
- Existing iPhone capture is ReplayKit **app content only**. A properly
  provisioned Broadcast Upload extension and its shared owner/transport are
  required to mirror other apps. Do not label this full iPhone mirroring.

## Resume order

1. Test exact new CE DLL mode 5 with `test-ios-native-driver-stream.py`, then
   negative/cancellation regressions. Fix the code/test as needed; do not treat
   its existence as evidence. Preserve previous passed client report.
2. Add G Market public frame-map consumer and centered display/page with
   explicit start/stop, freshness checks and joined shutdown. Test actual
   native rendering/readback. Add full-phone broadcast extension separately.
3. Implement actual factory source/audio route and arbitration. Use recovered
   original commands and native audio drivers; validate radio/music/call/reverse
   transitions. Physical acceptance still needs the car.
4. Supply continuous source-owned digital music PCM, resample to 16k, add CE
   paired transport worker and result publication. Prefer LRC; restart source
   epochs on track/seek/pause/source/reverse/call changes. Never fall back to mic.
5. Connect iOS transcription to the same authenticated protocol/service/UI;
   test authorization and unsupported offline-model states in actual VM.
6. Refresh integrated tests, full G Market build, reports/status/package.
   Review changes, commit and push the coherent milestone to private GitHub.

Useful commands (run only after the user resumes):

```powershell
python usb-sky-menu/source-replacement/validate-lyrics-core.py
python usb-sky-menu/source-replacement/validate-codec-clock-original.py
python usb-sky-menu/source-replacement/validate-lyrics-ui.py
python phone-bridge/tests/test_ios_stream.py
python integration-lab/test-android-lyrics-service.py --native
python iphone-usb/ce/build-ce.py
python iphone-usb/tests/arm_test.py
python integration-lab/test-ios-native-app-stream.py --uncoordinated
python integration-lab/test-ios-native-driver-stream.py
```

## Emulator, disk and workspace state

- Android task AVD `emulator-5556` was already running and remains open.
  No new AVD was created. Last tests restored its prior microphone grant and
  removed their own adb forwarding; instrumentation exited.
- iOS VM remains running under the existing guarded launcher, session `53518`,
  host WSL PID recorded as `16888` in `D:/AzeraEmulators/ios-session.json`.
  Guest memory 3G. No active capture/test remains: the passed client sent stop
  and a subsequent screenshot showed “App mirroring stopped.”
- Current known-working launch is `integration-lab/Start-iOS.ps1 -Usb`, **without
  -Coordinated**. QMP:
  `/opt/vphone/work/devices/iphone16-dozen-shadow-test/control.qmp`.
  Do not start another VM, bypass RAM guards, or pause this original controller
  profile for USB testing. Private coordinated profile stalled reset/control
  requests before any ARM client executed; original profile passed enumeration
  and actual streaming after restart.
- Guest control is WSL `VPhoneLab`, Python module in
  `/mnt/d/iOS-research/native-mint`. `screen.unlock` takes `timeout_ms`.
  apps.launch can time out while the UI launches later. Inspect screen before
  retrying. QMP coordinates assume 1290x2796; actual image is 448x932.
- Fresh capture/key required for another test. The previous private key at
  `D:/AzeraEmulators/ios-runtime/mirror-session.key` is stale after stop; do not
  print or commit it. Copy helper explicitly uses the app's masked-key button.
- Latest APK SHA256:
  `32ddf21d7ed4d0b5440743e605f00248a6720d4050415d186131c809617287b0`.
  Latest IPA SHA256:
  `5cf0ea22543f32488e468635825afaaa35805ee5525a3de82595280d895557ef`.
- Dependencies/model downloaded about 55MB into
  `D:/AzeraEmulators/lyrics-phone-deps`; pinned checksums/license notices live
  in Android source. Preserve these, the existing Xcode archive and research VM.
- **Do not touch** independently owned `Cleanup-Azera-Generated-Files.bat` or
  `maintenance/`. Neither was modified or executed here.
- Preserve CRLF in old pinned source (`* -text`), and use explicit UTF-8 for
  Python document reads/writes (Windows default is cp932). Avoid broad format
  changes, wildcard rg paths and large unscoped artifact searches.
- More historical detail: `integration-lab/WORK-lyrics-mirror-audio.md`.
