# Active continuation — November 15, 2026

User request: implement synced lyrics in G Market; connected-phone live
transcription when stored lyrics are unavailable, using music PCM only; continue
native wired iPhone mirroring and factory audio routing. No physical car is
available. Do not relabel fixtures as physical acceptance.

## Current edits and verified results

- `runtime/lyrics.c/.h`: bounded UTF-8 LRC, repeated timestamps, offsets,
  stable ordering, blank cues, borrowed UTF-16, seek/pause selection from supplied
  actual position. `validate-lyrics-core.py` passed 25 ARM checks.
- `runtime/codec-clock.c/.h`: read-only exact-build observer with four code
  anchors, bracketed original codec state/path reads. Requires independent
  selected-decoder source authority. No loading OEM DLLs or calling audio APIs.
- `validate-codec-clock-original.py` executes the original ARM getter/seek bytes
  in disposable memory, checks pause and both seek directions, original file hash
  unchanged. Original SHA c12b131c530494b81b8f50f13ec337111d40633da087cf554ef29785226419f7.
  Object RVA 0x506068; path pointer +4; status +0x10; duration +0x14;
  position +0x1c. Status 2 pauses; playing states observed 0/3; 1/6 closed or
  unavailable. Units are milliseconds, supported by original jump producer's
  msTime/actualTime log and setter path. Evidence report has imports/exports.
- `ui/lyrics.c`: page 21, Settings seventh icon, automatic adjacent song.lrc,
  .lrc selection from storage browser, centered three-line view, large earlier/
  reset/later/browse controls, asynchronous bounded reader and joined shutdown.
  Full UI ARM test passed five groups with explicit filesystem, scheduler,
  source and codec-read fixtures. No physical music proof.
- `ui/pages.c`, `storage.c`, `scene.c` integrate that page. Scene retains original
  CRLF; do not normalize pinned older source files casually.
- Current build succeeded before the final close/poll edits; rebuild app after
  remaining edits. Phone UI baseline passed, but refresh its source pins after
  final changes. New lyric UI uses O0 and a 16M interpreter budget because its
  deliberate erasure loops are costly with Python per-instruction hooks; no
  production timeout was relaxed.

## Important discovery

The old `ui/music-spectrum.c` is not a ready standalone digital-audio source:
the maintained controller adapter deliberately sets controller_authority=-1,
and the standalone mode port implements only radio. Do not claim that old
observer currently delivers standalone USB playback or a lossless transcription
stream. Its 1,024-sample snapshots every 80ms are for visualization, not contiguous
audio; they cannot be repurposed as an ASR stream without continuity work.

`runtime/ce-runtime.c` still has radio-only source/sound ownership and closed
normal transport startup. Factory PCM route acquisition/release, USB/local
source composition and actual playback are unfinished. Preserve takeover gates
until independently implemented/tested. Do not just assign a factory lease.

## Native wired iPhone work started

New `phone-bridge/ce/ios-stream.c/.h`: portable serialized USBmux app-port client
using existing `iphone-usb/core/wire.h` and PC/CE Monocypher channel. Version/SYN,
bounded partial USB I/O, retained packet payload, mutual PSK auth, record reads/
writes and key/buffer wipe. Ports 32414/32415 only. Not compiled or tested yet.
Next: ARM synthetic-peer tests, actual iOS VM USB test, then native CE USB driver
callback and G Market mirror-page integration. Existing driver already has
cancel/abandoned USB ownership; preserve it. No new USB role or mode-switch
claim. Existing live Swift->PC USBmux proof is in STATUS-pc-audio-iphone.md.

The wire helper's TCP window is encoded as 256 and its peer window decoding
scales by 256. Keep the established encoding; do not advertise 65535 in pursuit
of a presumed 64K window (that would imply far more queued data).

Audit the new ios-stream implementation before tests: empty write uses a
nonnull zero-byte sentinel for azpc_seal; authentication error is distinct from
I/O; pointer alias/overflow checks and plaintext-output wipe on early I/O failure
still need strengthening. Send currently fails on exhausted peer window; a
duplex PCM sender will need ACK pumping/buffering rather than assuming this
mirror client's small outbound messages generalize to continuous audio.

## Remaining implementation

1. Finish lyrics UI error/retry edges and native CE acceptance; retain honest
   waiting state when selected codec/route is unavailable.
2. Build phone recognition engines accepting supplied digital PCM only.
   iOS: SFSpeechAudioBufferRecognitionRequest with on-device support required,
   explicit speech authorization, no AVAudioEngine inputNode or mic capture.
   Android: on-device recognizer plus EXTRA_AUDIO_SOURCE supplied pipe, API33+,
   verify support before start; never omit source and fall back to mic.
   Add authenticated PCM/result transport, track/seek epochs, bounded queues,
   partial/final text and unsupported-model states. No default cloud upload.
3. Implement a continuous, source-owned digital PCM tap and clock mapping;
   cancel on track/seek/source/reverse/call changes. Prefer stored LRC over ASR.
4. Complete CE USBmux client, driver callbacks and native mirroring page.
5. Finish actual factory route provider and integrate audio receiver/microphone
   owners with it. Keep physical performance and hardware acceptance open.
6. Refresh relevant tests/reports, package, commit/push to private AzeraHeadunit.

## Workspace constraints

Do not touch cleanup-owned `Cleanup-Azera-Generated-Files.bat` or `maintenance/`.
SDKs/cache downloads go on D:. Preserve Xcode archive and iOS research VM inputs.
Last pushed milestone is 9770115. Current lyrics/iOS-stream changes are uncommitted.
The iOS VM was cleanly stopped after the last milestone; its normal launcher is
`integration-lab/Start-iOS.ps1 -Usb -Coordinated`. Honor the 10 GiB free-RAM
launch threshold and 5 GiB running guard. No CUA session is active.

Reverse-engineering skill was announced/read at
`C:/Users/Matteo/.agents/skills/reverse-engineering/SKILL.md`; its workflow was
read. Missing adjacent field-journal references were found under
`reverse-skill-router/field-journal`. tool-index is absent (only template);
already installed pefile, Capstone, Unicorn and Zig paths were verified in use.
Scope is the supplied original DLL, offline read-only analysis and disposable
emulator memory. No new tools needed and no approval is pending.

## Later verified updates, same continuation

- ios-stream now compiles and passes ARM USBmux/PSK tests with independent Python
  peer: 32K record, coalesced records/keepalives, fragmented I/O, incorrect
  proof/tag, stale lease, output wipe, authenticated stop. Native CE USB callback
  and actual-VM test still pending.
- Actual Android AVD offline Vosk PCM recognition passed with RECORD_AUDIO
  permission denied, then restored to its previous grant. All eight expected
  words matched a synthesized speech fixture; worker joined and duplicate PCM
  was refused. Report `integration-lab/android-lyrics-validation.json`. This is
  engine input proof, not singing accuracy or headunit delivery.
- Android packages pinned Vosk 0.3.75/JNA 5.18.1/small-en-us 0.15. About 55MB
  downloads, cached on D:/AzeraEmulators/lyrics-phone-deps. Model extracts into
  app-private storage after SHA check. Never use generic Android SpeechRecognizer:
  documented fallback may open mic if supplied PCM is ignored.
- iOS `AzeraMusicTranscription.swift` compiles. Supplied PCM only; authorized
  on-device Speech required; bounded queue and source epochs. Not yet connected
  to a service/UI.
- iOS VM relaunched through standard guarded launcher, session 49539. Latest IPA
  installed. `screen.unlock` with timeout_ms 45000 succeeded. Auto-lock already
  Never. SwiftUI launch screen was slow but wait helper now reports content.
- `integration-lab/test-ios-native-app-stream.py` is written, not run. Needs
  active mirror capture and fresh private 32-byte key at
  D:/AzeraEmulators/ios-runtime/mirror-session.key. Do not run USBmuxd concurrently
  with its direct VUSB peer. It executes ARM USBmux/PSK and production RGB565
  reassembler, with host USB/entropy/tick callbacks. Full aligned USB reads are
  buffered in the callback; never truncate physical bulk packets to header size.
- Latest Android APK includes engine/instrumentation, but no authenticated
  lyrics service/UI or continuous CE music tap yet. Factory route remains
  radio-only. New changes remain uncommitted.
- Windows default text encoding is cp932; explicitly use UTF-8 for project
  documents/source containing Unicode. Preserve CRLF in older pinned files.

## Paired service and USB investigation update

Android MusicServer, MusicWire and PairedChannel are implemented and wired into MainActivity with explicit Enable/Stop/Copy-key. Foreground-only service on port32415; keepalive, separate read/write crypto locks and bounded write deadline. Actual Android service test passed wrong-key rejection, mutual PSK proof, encrypted PCM input and timed text return with all8 fixture words matched, mic permission denied/restored, no cloud. integration-lab/android-lyrics-service-validation.json is current. Native CE source/tap and result UI still pending.

Private coordinated QEMU USB backend stopped acknowledging reset AND direct control descriptors before ARM code ran. Stage diagnostics added to ios-usb-peer.py. Proper guest shutdown also failed to finish; QMP quit ended that owned test instance. Original controller build was restarted using Start-iOS.ps1 -Usb (NO -Coordinated), launcher session53518. Actual USB enumeration PASSED immediately on original build (05ac:12a8,5 interfaces includingMux andNCM). Use native test --uncoordinated on this profile; never pause it with the old original-controller VM-presence bug. New app launch/unlock request session4409 and wait-helper may be pending. Private session key was deleted before restart; need new ReplayKitStart/consent/Copy before native client test.

Do not claim the private-controller failure proves a C client failure; ARMClientExecuted is false in those negative reports. Native C test script now supports --uncoordinated. No new agents were started.
