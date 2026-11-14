# Microphone implementation

The current application candidate includes a manually started microphone settings
page, software input gain and a real capture-driven meter. The previous sealed
network/UI ZIP predates this integration and has not been refreshed. Phone
microphone streaming and full vehicle audio/call arbitration remain unfinished.

## Original software behavior

`analysis/bluetooth-re/validate_microphone_gain_contract.py` executes the original
`audioin.dll` ARM exports `lhs_audioinGetVolume` (0x10002670) and
`lhs_audioinSetVolume` (0x10002684). Across null/non-null contexts and seven
arguments, each returns 1001 for a null context or zero otherwise, without any
memory write, API call or branch outside its five instructions. Thus this API
cannot provide the requested adjustment or a trustworthy gain readback.
This finding does not rule out a separate hardware/analog gain API.

## Maintained processing core

`runtime/microphone.c` processes actual little-endian mono PCM16 buffers in
place. Q8 gain ranges from 64 to 1024 (0.25x to 4x), default 256 (1x). This is
software input gain: it cannot improve the analog signal-to-noise ratio or
recover a signal already clipped before capture. The UI must say input gain.

Each accepted frame publishes raw peak, processed peak, processed mean absolute
level, clipped sample count and frame sample count. Signed multiplication fits
32 bits; saturation prevents wraparound. The fixed maximum is 1,100 samples;
there is no allocation, floating point, recording storage or host audio API.
The processed PCM, rather than only a rescaled meter, is available to recognition.

One serialized worker owns the state. Caller-controlled activation follows real
backend acquisition and previous source shutdown/join. Active sources cannot be
replaced in place. Stop clears levels, and restarting requires a greater nonzero
epoch. Source/epoch mismatches, duplicate/reordered sequence numbers, late frames,
future timestamps and backward capture timestamps are refused without modifying
PCM or state. Sequence/epoch exhaustion requires retirement rather than wrapping.
Local monotonic capture ticks tolerate the normal 32-bit timer rollover.

Meter snapshots clear every visible field after 250 ms without fresh captured
audio, after stop, and on a gain change. Silence remains valid captured audio.
Gain changes retain sequence and capture-clock history. Timestamping must occur
at the capture callback or local transport ingress, not when a delayed queue is
drained. The snapshot must be copied under the owner lock before UI rendering.

`validate-microphone.py` compiles the production core for ARM7TDMI and executes it
with Unicorn. Its independent Python PCM oracle covers all 65,536 signed PCM16
values at 0.25x, 1x and 4x, randomized gain/frame sizes for all three source IDs,
silence, clipping, invalid bounds, untouched-buffer refusal, stale input, source
handover, sequence/epoch exhaustion and timer rollover. The current report is
`build/microphone-tests/validation.json`. Source IDs in these tests do not prove
that an Android or iPhone audio transport exists.

## Isolated nonzero native input fixture

`analysis/emulator-tools/build-microphone-host.py` creates a separate emulator
source copy and host. Only that copy emits a synthetic alternating +8192/-8192
ADC word in both 16-bit halves. It retains the original descriptor, writable
memory, interrupt acknowledgment and worker-freeze guards. The existing normal,
radio, brightness and vehicle host executables are checked unchanged by the build.
It never opens the computer's microphone. The original CE OS image is unchanged.

`build-microphone-test.py` builds `private/microphone-test.c` separately and checks
that the deployment executable remains unchanged. `run-microphone-native.py`
uses the cooperating native-runner lease, a unique disposable USB test folder,
an explicit emulator-only marker and the new isolated host. It exercises the
actual original wave driver and maintained capture buffer leases, processes eight
nonzero frames at each gain, returns all leases, and closes capture three times.
Only numerical diagnostics are stored. The probe wraps the input-open callback
to publish a local capture tick before publishing the owned ring's completion.
It uses that timestamp for processing and meter freshness, rather than borrow time.

The native run passes: 24 nonzero frames / 26,400 samples, raw peak 8,192,
processed peaks 2,048 / 8,192 / 32,768, and 4,193 clipped samples at 4x. All
24 frame leases are returned; all three driver lifecycles close with no retained
wave handle, no capture error and no cleanup error. Stale snapshots and stopped
source frames are rejected. This is a synthetic ADC proof, not a real microphone.
`build/microphone-native/native-validation.json` pins the probe, source and host
identities. `verify-microphone-core.py` verifies current ARM, original export,
fixture guard and native evidence together without asserting finished UI/phones.

## Remaining integration

- Full vehicle voice/call arbitration remains required. The new single-owner
  worker holds the named microphone exclusion and a newly created
  `Voice_Handler` mutex, refuses known factory owners, periodically rechecks
  them, and uses the driver's exclusive open as the final acquisition check.
  Cleanup retains exclusion and callback storage until driver close succeeds;
  persistent ambiguous cleanup can therefore keep shutdown waiting.
- Feed the processed PCM into the speech path with its existing lease contract.
- Add foreground Android/iPhone microphone permissions and actual bounded audio
  senders, transport capacity measurements and CE ingress handling. The existing
  BLE file transfer and iPhone USBmux handshake are not live microphone streams.
- Prove source handover, old queue discard, reconnect and permission denial in
  the coupled phone/CE emulators, then refresh native UI proofs and package.
- Physical microphone routing, analog gain and vehicle call coexistence remain
  separate acceptance work when the car is available.

## Integrated settings candidate

`ui/microphone.c` owns the CE capture worker and copied UI snapshots. Settings
routes its microphone icon to page 19. Opening the page does not capture audio;
the Play icon starts capture explicitly. Plus/minus edit software gain in 25%
steps, from 25% to 400%. Gain changes blank old levels until a processed frame
at the new gain arrives. The bar is drawn only from fresh captured PCM; clipping
turns it orange and adds an animated warning with details on tap.

Car/Android/iPhone source cards distinguish the selected source from the active
source. Phone choices currently report that streaming is unavailable. Selecting
a source, Stop, Back, footer navigation and app shutdown cancel the car capture.
Restart cannot reuse the worker or callback storage until its thread is joined
and its handle closes. Ordinary page exit keeps two synchronization handles for
reuse; app shutdown closes them before destroying the application window.

Factory checks and wave I/O run on the worker. The UI only polls zero-wait locks
and thread joins. Active microphone painting uses the existing 40-ms animation
cadence; static pages retain their 200-ms refresh policy. This is a software
cadence, not a measured physical headunit frame-rate claim. No input PCM is saved.
The processed PCM is currently consumed by the meter; the speech SDK connection
remains pending.

`validate-microphone-ui.py` exercises the actual integrated ARM page and worker,
including failed acquisition, factory-owner appearance, stale input, input stall,
reset/unprepare/close retries, thread-handle close failure and navigation cleanup.
The wave boundaries and callback completion state in that test are fixtures.

`integration-lab/probe-ce-microphone-ui.py` drives the normal application using
real CE touch messages on the isolated synthetic-ADC host. Its original-ROM run
passes all 14 checks: no automatic capture, gain changes at 0.25x/1x/4x with peaks
2048/8192/32768, clipping indication, stop, footer and Back cleanup, Android/iPhone
unavailable states and details, restart, and joined app shutdown while capturing.
Seven reviewed screenshots and their source/proof hashes are under
`integration-lab/microphone-ui/`. `verify-microphone-ui.py` checks current source,
ARM, native, application and visual identities; it is not a whole-app packaging
checkpoint.
