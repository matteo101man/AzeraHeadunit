# G Market standalone replacement development

The [main-window touch checkpoint](../../integration-lab/STATUS-carplay-main-touch.md)
adds projection contact capture and a bounded input worker, matched to the
currently displayed video. Native tests verify gesture/cancel behavior and a
stalled-UI release watchdog. The matching encrypted HID backend and actual
phone-side interaction still need integration.

The [live USB main-page integration](../../integration-lab/STATUS-carplay-usb-main-video.md)
now delivers video through the emulated USB receiver to this actual interface
across one enrollment and two trusted reconnects. All 18 GDI captures are
checked against independent pixels. The installed receiver package, touchscreen
forwarding, audio, real MFi and physical acceptance remain unfinished.

The [main CarPlay video checkpoint](../../integration-lab/STATUS-carplay-main-video.md)
adds a persistent frame worker and centered 600x360 video above the existing
navigation icons. Original-ROM tests exercise the actual app and pixel readback.
The resident receiver still needs to publish this channel; touch/HID, audio,
real MFi and physical phone acceptance remain open.

Earlier November 14 work adds Phone → CarPlay with centered icon controls and a bounded
worker for public receiver status/pairing commands. ARM tests and an original-ROM
native app/policy-publisher run pass. The [combined app/USB test](../../integration-lab/STATUS-carplay-app-usb.md)
also passes touch-driven pairing and trusted reconnects. Verified control and
unavailable projection have separate animated icons with tappable explanations.
Production receiver startup and projection remain unfinished.

November 13 continuation adds a native Phone → File transfers inbox through the
existing ESP32 BLE/USB mailbox, plus the USB/SSD browser and larger centered
navigation. See [the latest integration checkpoint](../../integration-lab/STATUS-file-transfer.md)
and [file-transfer protocol](../../phone-bridge/FILE-TRANSFER.md) for current proof
scopes and remaining release/hardware work. This optional inbox does not enable
the unfinished factory hardware takeover or the MIM transport.

Static-page painting is paced independently of worker polling. Native pen input
now requires a complete captured contact, cancels drags/interruption, and keeps
the original target during small release wobble. See
[pen-input rules and evidence](PEN-INPUT-NOTES.md). The combined Android BLE →
original CE inbox regression also passes with these changes.

This is maintained source for a separate native ARM Windows CE candidate. The
application owns its process, controller worker, command queue and pages. It no
longer needs HGAMedia to create or host its window. The existing G Market v2
source, package and factory backups are separate.

The radio control page now provides centered AM/FM1/FM2 and tune/seek targets,
with preset navigation and observed-state display. Actual ARM queue/page tests
and a private original-ROM tuner-peer run cover these controls. Normal vehicle
transport remains disabled and physical tuner/audio acceptance is unfinished;
see [the radio notes](RADIO-NOTES.md).

**The complete factory replacement is unfinished.** The MIM transport module is
implemented and integrated with the controller worker, but normal app startup
leaves transport disabled. Live feature adapters,
camera/call/voice arbitration and independent
Bluetooth/voice/CD/satellite services are not implemented. Controls report
unavailable. The candidate cannot activate itself as the factory startup stack.
Refer to the generated candidate's `COVERAGE.md` and `replacement-contract.json`
for all required feature groups and their current evidence.

The target is HGA feature parity except navigation. Navigation, route guidance,
and launching HMA2Navi/DrFish are excluded from replacement acceptance. Original
navigation files and earlier compatibility modules remain preserved as reference
material. Radio, satellite, media, phone, voice, camera, vehicle, settings and
verified recovery remain required.

Settings currently provides manual local date/time editing and actual CE version
and RAM information. The clock writes only on Apply and verifies readback; its
year range follows the original OEM driver's 2000-2099 limit. Invalid current
time shows an editable draft without writing automatically. The integrated
original-ROM test checks editing, Cancel, Apply, readback and private fixture
restoration, together with system-information refresh. These are partial clock
and diagnostics features; full clock synchronization, preferences, persistence
and hardware diagnostics still require separate evidence. Time-zone presets and
US DST rules now have a separate Apply/readback page preserving current custom
rules until explicitly replaced. A saved 12/24-hour display preference uses the
standalone application's registry key; process-restart loading is covered by
the integrated native test. Seasonal transition execution and power-loss
retention remain unverified.

Manual brightness now has an asynchronous CE worker, explicit Apply, mandatory
readback, and Cancel without a hardware write. Original-ROM native tests cover
six brightness levels and restoration, the original one-second reply timeout
(signed return -1/error1460), and the actual standalone page's edit/Cancel/Apply
and readback. These tests use a private SPI/GPIO display-controller peer and a
declared eight-byte driver initialization wrapper; the original dispatch table
and ExtEscape methods are preserved. The private renderer also models display
shadow timing and the original 3200-byte row stride. The ordinary emulator is
unchanged. Physical panel dimming, automatic illumination, LCD-off, and saved
brightness/power-loss behavior remain unverified. See BRIGHTNESS-BOOTSTRAP-NOTES.md
and DISPLAY-SHADOW-NOTES.md for the exact fixture boundaries.

Saved brightness now has its own explicit registry Save/readback and draft
selection page; using a saved value still requires hardware Apply. The Dimmer
page offers Day, Night and Auto with explicit Apply/Disable. Its pure target
policy passes 156 ARM checks including 66 original LibVideo combinations, while
the integrated page/controller passes 52 ARM checks. Auto follows only fresh
attached illumination data through the shared asynchronous display worker and
mandatory getter readback. Expiry/disconnect queues no fallback write; actual
manual brightness editing disables following. The final private original-ROM
MIM/SPI UI run passes all16 scenarios (maskFFFF), with exact setter/readback
evidence, zero readiness and current app/host/source pins. Native selective
readback-failure coverage remains false. Dimmer mode/level are process-local;
restart persistence is not claimed. Package acceptance requires that current
report and the other final native checks.
Physical automatic dimming, LCD power and reboot retention remain pending.

Radio is now integrated into the worker together with a source/mode coordinator
reimplemented from original LibSystem (MODE-NOTES.md). The coordinator matches the
original ARM on 19,202 differential cases. The radio module passes 791 ARM checks
plus 87 original LibRadio/LibSound checks. The integrated worker passes 146
controller checks, including exact radio write ordering and fault paths. A private
original-ROM test on an isolated CERF host with a synthetic tuner peer covers the
full path: source-on, coordinator ACK, the four OEM startup writes, basic/preset
readback, a real Seek tap with an observed (not confirmed) result, 3000ms authority
expiry, a non-radio source and power-off ModeEnd. Normal startup still keeps the
transport disabled. Physical tuner reception, audible routing, source-freshness
renewal on a real MCU, presets/band UI and HD/RDS remain pending. See RADIO-NOTES.md.

A separate unused Bluetooth service foundation passes 289 production ARM checks
and seven original HGaPcom/btNeo registration checks. It validates managed owner
epochs, endpoint identity proofs and bounded copied AB messages, while keeping
registration separate from actual COM4/module/controller dependencies. Pending
timeouts become unknown without retries. Original registration sends `30 31`
from PCom and `30 32` from btNeo, while PCom's next-state check expects `30 31`;
the foundation does not invent successful second-stage completion. Actual CE
service authentication, lifecycle and Bluetooth/phone/audio acceptance remain
pending, and normal owner admission is unchanged. Original PCom's independent
GPIO reset timer still needs managed lifecycle handling.

Phone now opens the maintained saved-phone, music, dial/call and saved-contact
views. Dial editing stays local; an unmanaged endpoint may supply read-only
observations but cannot enable pairing, playback, calls or source switching.
Eight grouped ARM suites execute the production UI and worker guards. Package
acceptance additionally requires the normal-app eleven-step native test to
prove absent/unmanaged endpoint behavior, zero capability/readiness/mutations,
and actual joined exit while a read-only worker is pending. A managed Bluetooth
backend, synchronized contacts, physical calls and audio remain pending.
See PHONE-UI-NOTES.md.

## Build and verify

Run these commands from the workspace root:

```powershell
python usb-sky-menu/source-replacement/build.py
python usb-sky-menu/source-replacement/build.py --component manager
python usb-sky-menu/source-replacement/inventory.py
python usb-sky-menu/source-replacement/validate.py
python usb-sky-menu/source-replacement/validate-bootstrap.py
python usb-sky-menu/source-replacement/validate-status-init.py
python usb-sky-menu/source-replacement/validate-display.py
python usb-sky-menu/source-replacement/validate-stream.py
python usb-sky-menu/source-replacement/validate-lifecycle.py
python usb-sky-menu/source-replacement/validate-vehicle.py
python usb-sky-menu/source-replacement/validate-camera-signal.py
python usb-sky-menu/source-replacement/validate-mim.py
python usb-sky-menu/source-replacement/validate-controller.py
python usb-sky-menu/source-replacement/validate-legacy.py
python usb-sky-menu/source-replacement/validate-nav-owner.py
python usb-sky-menu/source-replacement/validate-nav-route.py
python usb-sky-menu/source-replacement/validate-nav-voice.py
python usb-sky-menu/source-replacement/validate-pcm-in.py
python usb-sky-menu/source-replacement/build.py --component pcm-in-test
python usb-sky-menu/source-replacement/run-pcm-in-native.py
python usb-sky-menu/source-replacement/run-pcm-in-native.py --synthetic-input
python usb-sky-menu/source-replacement/validate-pcm-in-fixture.py
python usb-sky-menu/source-replacement/validate-speech-output.py
python analysis/bluetooth-re/validate_speech_stream_contract.py
python usb-sky-menu/source-replacement/validate-speech-events.py
python analysis/bluetooth-re/validate_speech_vad_contract.py
python usb-sky-menu/source-replacement/validate-speech-vad.py
python usb-sky-menu/source-replacement/build.py --component speech-vad-test
python usb-sky-menu/source-replacement/run-speech-vad-native.py
python analysis/bluetooth-re/validate_speech_dialogue_contract.py
python usb-sky-menu/source-replacement/validate-speech-dialogue.py
python analysis/bluetooth-re/validate_speech_generic_contract.py
python usb-sky-menu/source-replacement/validate-speech-prompts.py
python analysis/bluetooth-re/validate_speech_name_contract.py
python usb-sky-menu/source-replacement/validate-speech-name.py
python usb-sky-menu/source-replacement/build.py --component speech-name-test
python usb-sky-menu/source-replacement/run-speech-name-native.py
python analysis/bluetooth-re/validate_speech_file_contract.py
python usb-sky-menu/source-replacement/build.py --component speech-root-test
python usb-sky-menu/source-replacement/run-speech-root-native.py
python usb-sky-menu/source-replacement/prepare-speech-ppl-fixtures.py
python usb-sky-menu/source-replacement/build.py --component speech-ppl-test
python usb-sky-menu/source-replacement/run-speech-ppl-native.py
python usb-sky-menu/source-replacement/validate-speech-vde.py
python usb-sky-menu/source-replacement/prepare-speech-dialogue-fixtures.py
python usb-sky-menu/source-replacement/build.py --component speech-dialogue-test
python usb-sky-menu/source-replacement/run-speech-dialogue-native.py
python usb-sky-menu/source-replacement/build.py --component speech-engine-test
python usb-sky-menu/source-replacement/run-speech-engine-native.py
python usb-sky-menu/source-replacement/build.py --component speech-output-test
python usb-sky-menu/source-replacement/run-speech-output-native.py
python usb-sky-menu/source-replacement/build.py --component mim-test
python usb-sky-menu/source-replacement/run-mim-native.py
python usb-sky-menu/source-replacement/build.py --component controller-test
python usb-sky-menu/source-replacement/run-controller-native.py
python usb-sky-menu/source-replacement/build.py --component display-test
python usb-sky-menu/source-replacement/run-display-native.py
python usb-sky-menu/source-replacement/build.py --component nav-test
python usb-sky-menu/source-replacement/run-nav-native.py
python usb-sky-menu/source-replacement/validate-maintenance.py
python usb-sky-menu/source-replacement/validate-clock-ui.py
python usb-sky-menu/source-replacement/validate-time-zone.py
python usb-sky-menu/source-replacement/validate-clock-format.py
python usb-sky-menu/source-replacement/run-native.py
python usb-sky-menu/source-replacement/run-maintenance-native.py
python usb-sky-menu/source-replacement/package.py
```

Build reads `ui/scene.c` and maintained modules directly. `seed-ui.py` was a
one-time import and refuses to overwrite them. `maintenance/payload.h` is a
generated embedding of the exact app and original configuration. Build the app
before its manager. The PE builder checks each COREDLL import against the
recovered original ROM. ARM tests execute production C, with explicitly
simulated APIs for the maintenance fault tests. Native tests use independent
emulator hosts and disposable guest volumes, without the factory media owners.

## Runtime contract

`runtime/protocol.h` defines inline 32-bit little-endian command/status data.
The window class `GMarketController-v1` is independent of factory window names.
`WM_COPYDATA` with tag `GM_MAGIC` accepts only an exact `GM_COMMAND`, with
matching version/size/session, monotonic nonzero sequence and valid arguments.
The handler copies data into a 16-entry queue before returning. An accepted
request is not a hardware acknowledgement. Replays are refused; queue-full
admission does not consume the sequence. Results occupy a bounded history.

Message `0x8401` exposes scalar discovery: version (0), session (1), snapshot
revision (2), valid fields (3), source (4), volume (5), frequency (6), last
sequence (7), last result (8), takeover enabled (9; currently zero).
Clients read on their worker and bracket reads with session/revision checks.
Message `0x8402` reads a retained result using sequence in `wParam` and session
in `lParam`; -1 means unavailable or busy. Internal UI reads a copied snapshot
under a zero-wait mutex. Hardware/storage waits do not run on the UI thread.

Source requests never synthesize active source or volume. Parsed status is
transactional and independently expires radio, volume, mute and source fields.
Matching returned state is still an observation because these factory packets
have no request ID. An unacknowledged submission becomes unknown after two
seconds and is not retried automatically.

Only selected packet encoders and status decoders are recovered so far. There
is no general raw MCU command endpoint. The production worker's hardware and
initialization gates remain closed.

`runtime/stream.c` assembles bounded application packets across MIM reads.
`gm_ingest` delivers complete packets in order, ignores unimplemented semantic
messages, and closes the logical connection after a malformed length without
guessing a resynchronization point. Disconnect invalidates hardware state,
cancels queued commands and marks submitted commands unknown. ARM tests feed
fragments returned by execution of the original MIM driver, including its
cancellation branch. The emulator-only MIM probe also verifies exclusive ownership,
reader cancellation, reopen and bootstrap/lifecycle handoff on the original ROM,
with an explicitly synthetic MCU peer. This does not verify the car's MCU.

`runtime/bootstrap.c` implements the initial UCom handshake. It queues the
recovered `E0 01 03` ALIVE, waits for completed transport submission and the
independent `E0:13` and `E0:12` events in either order, then queues `E0 01 02`
ACC. Only an exact completed ACC write reaches the post-handshake handoff.
ACC data remains an opaque byte; it does not invent an ignition enum. A caller
chooses a bounded wait, which is a local policy rather than a claimed factory
timeout. Short writes, late completions, disconnects and session changes cannot
automatically resend a request. Normal app startup leaves transport disabled.
Failed or short driver writes remain unknown even when the API reports zero
bytes, since the driver may have started UART submission before failure.

The differential test runs the original ARM `0x152C8` state branch, original
packet accessors and original ALIVE/ACC serializers. It checks all 256 ACC byte
values in both orders. OS/log/write and next-state entry boundaries are stubbed.
This establishes the initial branch contract, not the subsequent factory
`CStateStandBy` entry (`0x1612C`), retained-library initialization or real MCU
behavior. Full hardware readiness remains false after successful handoff.

`runtime/lifecycle.c` is integrated into the core: the worker tick begins it
after bootstrap handoff, MCU observations enter through `gm_receive`, and
authenticated app intent enters through `gm_app_event`. Power messages require
four payload bytes. Observations expire independently; off events revoke old
radio/power authority immediately. It does not implement shutdown storage,
process notifications or audio/display arbitration. See `LIFECYCLE-NOTES.md`.

## Factory IPC

`runtime/legacy.c` accepts inline copies of the separate factory COPYDATA
registration and application-packet formats, and implements the recovered
NAV/media handle introduction plus initial ACC event. It requires authentication
before registry changes and reserves output capacity before mutation. Ordinary
app packets are only classified; this does not grant a raw MCU forwarding path.
The adapter is not connected to the main app yet. Original ARM comparison is
limited to the introduction helper; full retained navigation remains pending.

## Candidate maintenance

The separate manager stages the candidate under
`\DiskA3\GMarket-replacement-v1`, preserves a verified original `systemCfg.xml`
backup, and saves an independent self-copy under
`\DiskA3\GMarketReplacementRecovery-v1` for offline maintenance. It writes
through a writable aligned RAM buffer, flushes/closes, compares every byte and
rejects trailing data before publishing a staged file.

Quarantine renames only an exact managed app; uninstall deletes only an exact
managed app. Unknown app/recovery/backup bytes are refused and retained. Failed
stages, quarantines, original configuration and recovery manager remain.
Maintenance uses a worker, refuses a running standalone app, and saves unique
reports independently of app logging.

`Activate replacement` is locked. These maintenance operations do not install
a hook, replace factory applications, alter registry startup or remove maps.
This manager's recovery evidence applies to the standalone candidate; complete
factory-stack rollback remains future work.

## Remaining implementation dependency

The maintained TTS sound-use scheduler now matches original voice worker
requests, three one-second response waits, and start/end event branches in
compiled ARM tests. It is separate from the opaque navigation request queue;
controller integration and speech rendering remain unavailable. Bounded
guidance records, text, phonemes and tone tags also have original ARM comparison
evidence. See `SPEECH-USE-NOTES.md` and `SPEECH-BODY-NOTES.md` for evidence,
cleanup, decoding and disconnect limits.

The retained speech asset owner selects the six actual factory inputs for
ENU/FRC/SPM, bounds file reads and protects allocations referenced by an engine.
Its ARM tests compare the original language selector and inject file faults.
The original-ROM probe passes native reads, allocation, pinning and cleanup
with exact original configuration/prompts and synthetic optional user data.
Full engine initialization remains outstanding. See `SPEECH-ASSETS-NOTES.md`.

The engine owner now implements the factory creation sequence and conservative
handle cleanup while pinning its assets. Its compiled ARM tests compare the
actual original initializer's creation arguments and cleanup order. DLL calls
are fixtures. Native binding now resolves the retained DLL and all ten exports
over three original-ROM load/unload rounds. Working callbacks and composed
speech initialization remain outstanding. See `SPEECH-ENGINE-NOTES.md` and
`SPEECH-LIBRARY-NOTES.md`.

Profile, DSM, and cache service callbacks now have bounded maintained owners
and 117 compiled ARM checks, including comparisons with the original callback
arguments and lifetime behavior. A bounded, versioned CE storage provider now
passes 104 ARM record tests, 27 CE namespace/budget tests, and 49 native CE file
and service checks. The native probe uses disposable RAM; compaction, persistent
headunit power-loss behavior and real engine callback execution remain
outstanding. See `SPEECH-SERVICES-NOTES.md` and `SPEECH-STORE-NOTES.md`.

The separate PCM owner copies into a bounded queue and retains driver-owned
buffers on uncertain outcomes. Its ARM fault tests use simulated wave APIs;
CE bindings now compile and have ABI checks. The original-ROM wave probe
now passes three full open/drain/close rounds with 24 completed buffers and
in-flight reset/cleanup. Its audio grant is synthetic and its samples are zero;
speaker output and actual audio arbitration remain unverified. Earlier timeout
traces remain preserved. Exclusive controller ownership and
SpeechPAK initialization remain pending. See `PCM-OUT-NOTES.md`.

The maintained SpeechPAK output table now composes this PCM owner with bounded
queue waits, draining, cancellation and explicit revocation. Its ARM fault
checks and separate original-ROM callback probe cover copied output and cleanup;
SDK invocation and main-controller composition remain outstanding. See
`SPEECH-OUTPUT-NOTES.md` for units, limits and the exact native evidence.

The stream callback table now publishes the recovered lifecycle messages to a
bounded session queue. Its original ARM ABI and maintained ARM ordering,
overflow and retirement checks pass. It is a separate component; speech SDK
callback threading, dialogue state and controller delivery remain pending.
See `SPEECH-EVENTS-NOTES.md`.

The VAD callback table now handles owned voice-tag copies, append/reset image
updates through an injected private commit provider, and bounded recognized
phone-number text. ARM fault checks pass, and a separate original-ROM probe
passes 41 CE private tag storage, fresh-owner reload and number copy checks.
Disposable RAM records establish file IO behavior; power-loss durability, SDK
callback execution and actual dialing remain pending. See `SPEECH-VAD-NOTES.md`.

The recovered phone/training prompt policy now runs in a maintained worker
state machine. It preserves all 42 original transition rows, delayed training,
number correction and suppression clearing, with differential ARM evidence.
The generic callback adapter now composes this policy with copied prompt/slot
records and ordered notifications, with ARM evidence. Real SDK dialogue-name
lookup provider now has exact-module export binding and native loader/reference
evidence; live root invocation and production event sinks are still required. See
`SPEECH-DIALOGUE-NOTES.md` and `SPEECH-PROMPTS-NOTES.md`.

The name provider separately pins the original SDK DLL through callback
lifetime and distinguishes valid null names from unavailable bindings. Native
CE checks verify reference retention across primary library close; actual
name lookup was formerly unverified. The separate owned phone-session probe
now invokes the getter with its live dialogue and checks the exact name. See `SPEECH-NAME-NOTES.md`.
It now requires a provider of the current owned dialogue handle; the earlier
engine-root argument was wrong. The actual factory callback confirms this
boundary. The corrected SDK microphone-token adapter now permits VDE
construction/cleanup (211 native checks) and the full production SDK creation
sequence including VAD/VDE/CNC (215 native checks). The separate session probe
adds owned phone-dialogue creation and name lookup; dialogue execution and
recognition remain pending. See
`SPEECH-DIALOGUE-NATIVE-NOTES.md` and `SPEECH-ENGINE-NATIVE-NOTES.md`.

The original-ROM dependency probe now creates and closes a real SpeechPAK root
and plain prompt handle through maintained engine steps. Partial-root name
lookup is refused because the getter requires an owned live dialogue token.
Configured prompt creation now passes 117 native checks with exact RealSpeak
resources and mapped read-only voice-font copies. Live dialogue/recognition
execution remains pending. See `SPEECH-ROOT-NOTES.md` and `SPEECH-PPL-NOTES.md`.

The VDE dialogue table now resolves the two factory global-command contexts,
refuses navigation/address resources, and forwards owned command vectors to a
required synchronous provider. ARM ABI, bounds and fault checks pass; dialogue
SDK invocation and actual non-navigation command interpretation remain pending.
See `SPEECH-VDE-NOTES.md`.

The microphone owner now has a bounded capture ring and a maintained SpeechPAK
input callback table, with 241 compiled ARM ownership, fault and ABI checks,
including original SDK constructors calling the maintained token adapter.
The CE native probe compiles and its imports resolve against the original ROM;
its native runner now passes 107 original-ROM driver/capture checks with an
explicit synthetic ADC source (24 frames across three rounds). The no-ADC
control still times out and cleans up, with failure recorded separately.
Main-app capture, real microphone arbitration, callback
thread integration and recognition remain unavailable. See `PCM-IN-NOTES.md`.

The original controller corpus identifies `MIM1:` open at UComH `0x14470`,
receive loop at `0x13c14`, and write path at `0x1a214`. The controller startup
state requires E0:13 and E0:12 events (`0x152c8` onward). The initial handshake
now has differential ARM evidence. Complete the later startup stages, receive routing,
shutdown, hard-key handling and audio/display priority before enabling a live
adapter. Then implement each required non-navigation feature group against
the hashed original binaries, with native and car acceptance evidence.

The maintained controller now observes reverse and illumination from recovered
E0:95 bits. It expires them and revokes them on disconnect without switching
camera/display hardware. Original-ROM worker, injected status/snapshot, MIM,
standalone UI/IPC and recovery-manager checks were refreshed for this build.
See `VEHICLE-STATUS-NOTES.md` for the limits; actual car MCU delivery and camera
presentation are still unverified.

The controller, MIM, standalone and maintenance native runners now reuse the
installed emulator host by default, with a Windows host lease and an active
emulator check. Run them sequentially. `--isolated-host` explicitly creates a
separate host when needed. The standalone runner no longer creates periodic
frame dumps. Existing results and failure evidence remain preserved.

Retained video lifecycle and switch branches now have original ARM evidence.
The bounded camera signal parser rejects failed reads instead of trusting a
partially written byte. It is not connected to a camera backend; DLL initialization,
worker shutdown and actual frame presentation remain pending. See `VIDEO-NOTES.md`.

The maintained session owner now creates and closes a real factory phone main
menu dialogue and lends its exact token for name lookup. It passes 71 ARM fault
checks and 226 native constructor/name/cleanup checks. Dialogue execution,
recognition and command delivery remain pending. See `SPEECH-SESSION-NOTES.md`.

A guarded blocking phone-dialogue Run entry now retains its handle while active
and forbids duplicate execution or close. The native no-ADC attempt reaches
Run preparation but has no completion before the private emulator's deadline;
this remains incomplete evidence. SDK output dispatch now has 147 ARM checks
confirming context and PCM byte conversion. See `SPEECH-RUN-NOTES.md`.

A coordinated Stop control path now passes 235 native Run/Stop/join/cleanup
checks after correcting output Break to publish interruption without closing
the device on the control thread. Run and Stop both return zero.
Recognition and command delivery remain pending. See `SPEECH-STOP-NOTES.md`.

The result owner copies the SDK choice into bounded owned storage and closes
the result before the dialogue. It also copies bounded slot arrays, including
each returned string. It passes 85 ARM checks and 243 native
cancellation/result/empty-slot-query/cleanup checks. Recognition, populated
native slots and command semantics
remain pending. See `SPEECH-RESULT-NOTES.md`.

A longer synthetic-input experiment submits output and reaches output drain,
but starts no capture within forty guest seconds. Legacy listening remains unverified.
Factory configuration identifies the CNC/QDC phone menu as the active path;
the legacy DialogMainMenu probes establish resource lifetime only. See
`SPEECH-LISTEN-NOTES.md`.

The active CNC/QDC MainMenuVAD path now passes 71 ARM ownership checks and
244 original-ROM capture/cancellation/result/cleanup checks. The SDK consumed
and returned five synthetic zero frames (5500 samples). An empty capture ring
now reports a successful zero-byte read while waiting for a frame, matching
the original SDK contract. Input validation has 241 checks including original
SDK Read/Return execution. The factory entry prompt, recognized commands,
populated results and controller integration remain pending. Navigation stays
excluded. See `SPEECH-QDC-NOTES.md`.

The default factory entry sequence now plays <F_say_command> through the
configured PPL before starting CNC listening. It passes 92 ARM checks and
247 native prompt/capture/cancellation/result/cleanup checks. Native output
is submitted and drained, then five synthetic input frames are consumed and
returned. Spoken recognition and QDC transition dispatch remain pending.
See `SPEECH-ENTRY-NOTES.md` for default versus expert-suffixed behavior.

The result-to-transition planner now preserves 140 non-navigation factory rows
and rejects 111 navigation rows. It passes 270 ARM checks against the original
factory lookup routine and returns copied prompt/dialogue plans with slot and
history requirements. It does not dispatch hardware commands or claim spoken
recognition. See `SPEECH-FLOW-NOTES.md`.

The next-dialogue owner now validates copied plans against the reviewed
non-navigation table, closes the old dialogue, and selects the exact factory
VAD/CNC device for the next constructor. It passes 34 ARM ownership/fault
checks. Prompt playback, subsequent Run, slots and command delivery remain
separate. See `SPEECH-NEXT-NOTES.md`.

The original-ROM next-dialogue probe passes 258 checks, including exact-name
verification after replacing MainMenuVAD with CNC Phone then VAD
DialogDialNumber. These are explicit test choices after cancellation, not
recognized speech or proof of subsequent dialogue execution.

Dialogue history now owns bounded transition and argument copies. Back restores
the previous non-navigation frame; Repeat retains the current frame. Root and
full-stack refusal leave history unchanged. All 34 ARM checks pass; SDK slot
mapping and prompt expansion remain pending. See `SPEECH-HISTORY-NOTES.md`.

The original-ROM history probe passes 269 checks, including Back and Repeat
restoring CNC Phone after VAD DialogDialNumber construction, exact name lookup
and complete cleanup. The transitions use fixture choices; speech recognition
and subsequent dialogue execution remain unverified.

Prompt preparation now produces owned PlayPrompt/SpeakText segments from
canonical non-navigation templates and copied arguments. It preserves factory
slot placeholder numbering and skips present empty standalone text. All 158
ARM checks pass, including all 140 retained factory rows. Missing arguments
clear the entire output. SDK slot-prompt playback remains pending; see
`SPEECH-RENDER-NOTES.md`.

The native prompt-preparation sequence passes 273 checks, including the
restored Phone prompt, slotted AM-frequency fixture, missing-slot rejection
and final cleanup. Prepared slot segments have not yet been played by the SDK.

The owned playback dispatcher now calls SDK PlayPrompt/SpeakText from validated
copied segments in order. It passes 19 ARM ownership/fault checks and refuses
duplicate or uncertain jobs. Native fixture playback is tracked separately;
no recognized command or main-app integration is claimed. See
`SPEECH-PLAY-NOTES.md`.

The original-ROM owned playback probe passes 281 checks. Explicit AM-frequency
and XM-category fixture values now reach SDK PlayPrompt/SpeakText, with five
output open/close cycles across the full sequence and complete cleanup.
No recognized phrase, audible output or physical car acceptance is claimed.
Main-app worker integration and controller command delivery remain pending.

The result-to-frame adapter now reads the actual copied SDK choice and derives
slot keys from the matched non-navigation factory row. It selects the first
bounded copied value, preserves empty versus absent values, and clears partial
frames on failure. All 261 ARM checks pass, including 19 slotted rows. Native
cancellation-result invocation is tracked separately; populated recognized
slots remain pending. See `SPEECH-FRAME-NOTES.md`.

The original-ROM result-frame sequence passes 283 checks, including adapter
invocation on the actual cancellation result and complete cleanup. Populated
recognized slots remain unverified; fixture playback values remain separate.

The reusable joined voice-turn collector now creates, copies and closes the
SDK result after successful Run/Stop join. It distinguishes unsupported choices
from SDK getter errors and refuses duplicate/uncertain collection. All 17 ARM
checks pass. Native cancellation collection is tracked separately; main-app
worker integration remains pending. See `SPEECH-TURN-NOTES.md`.

The original-ROM turn-collection sequence passes 287 checks, including actual
joined cancellation-result collection, duplicate refusal, result close and
complete cleanup. Main-app worker integration, populated recognized slots and
controller command delivery remain unfinished.
