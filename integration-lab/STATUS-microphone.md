# Microphone gain and metering continuation

The current normal application candidate now includes microphone settings:
630,272 bytes, 111 original-ROM-verified imports, SHA-256
`3d73cc181323bdd0c513436000a8ca9862bf0a3b592faa738215f16e90757145`.
The last sealed UI/network ZIP is unchanged and predates this page;
`STATUS-storage-aero.md` describes that older sealed checkpoint. No firmware or
car installation was attempted. Full vehicle arbitration and phone microphone
streaming remain incomplete.

New runtime module: `usb-sky-menu/source-replacement/runtime/microphone.h/.c`.
It applies in-place PCM16 Q8 software gain 0.25x..4x, defaults to 1x, exposes raw
and processed peaks / mean absolute level / clipped samples, rejects source,
epoch and sequence mismatches, and blanks stale meters after 250 ms. One serialized
worker owns it. Gain updates invalidate displayed old levels without clearing
capture chronology. Epoch/sequence exhaustion requires retirement, not wrapping.

Current evidence:

- `validate-microphone.py`: 43 ARM cases / 299,536 PCM samples independently
  compared, including every signed PCM16 value at minimum/unity/maximum gain.
- `analysis/bluetooth-re/validate_microphone_gain_contract.py`: 28 original ARM
  cases confirm GetVolume/SetVolume return success on non-null context without
  any memory write or external branch. This API is a no-op, not real analog gain.
- `validate-microphone-fixture.py`: 33,337 isolated host boundary/descriptor checks.
- `analysis/emulator-tools/build-microphone-host.py`: separate source / object /
  host directories, synthetic +/-8192 ADC, other four host binaries unchanged.
- `build-microphone-test.py` / `run-microphone-native.py`: actual original CE
  saf7730wav.dll, original OS image, fixed capture-ring ownership and real DSP.
  Unique run `gmarket-microphone-1794630185445950000`; local capture-callback
  timestamps, 24 frames / 26,400 samples, raw peak 8192, processed peaks
  [2048,8192,32768], 4193 clipped samples at 4x. All leases returned, three closes,
  stale meter cleared, stopped source rejected. No PCM recorded or stored.
- `verify-microphone-core.py` checks source identities plus all of that evidence.
  Reports live under `source-replacement/build/microphone-*/`; the normal package
  is not rebuilt with a claim of microphone support.

The earlier core build and native runner reached terminal success. Native boot
exitCode=1 is the normal host
termination after private completion; the probe passed, boot completion marker
was observed, and no fatal/private guest exception was reported.

## Integrated UI and worker

`ui/microphone.c` now includes the real capture worker and settings page 19.
Only Play starts capture. Gain ranges 25%..400%, live bar uses actual processed
PCM, stale levels blank and clipping becomes orange with an animated detail icon.
Source cards show car/Android/iPhone, with selected and active states separate.
Phone backends honestly return unavailable (120). Source change, Stop, Back,
footer navigation and application shutdown cancel and join the worker. Sync
handles are retained between sessions and closed on app shutdown. The worker
retains exclusion and callback storage on failed/ambiguous driver cleanup.
Persistent cleanup failure can keep shutdown waiting. Full vehicle call/voice
arbitration and actual physical microphone routing remain unproven.

`integration-lab/probe-ce-microphone-ui.py` passed the normal candidate on the
isolated ADC host. Unique native run `gmarket-microphone-ui-1794630877493293600`:
all 14 checks passed; raw peak8192, processed peaks2048/8192/32768; 526 clipped
samples in the sampled4x frame. It checks no auto capture, explicit gain edits,
stop/Back/footer joined cleanup, phone unavailable/details, restart and joined
app shutdown while capturing. No guest exceptions. No PCM stored.

Seven reviewed images and proof/source hashes: `integration-lab/microphone-ui/`.
Representative `live.png`, `clipping.png`, `android-unavailable.png`.
`verify-microphone-ui.py` checks current application/source/ARM/native/visual
identities, and explicitly records wholeAppPackageRefreshed=False and phone
streaming/physical readiness false. The processing-core gate permits the old
non-executed deployment app hash to differ: that private probe ran only its own
executable; current integrated app identity is checked by the new UI gate.

All 11 existing ARM UI/core regression suites passed, including the 1,025-file
storage suite. `integration-lab/microphone-arm-regression.json` records them.
The new microphone ARM suite additionally tests capture acquisition, factory
owner appearance, stale input/stall and driver/thread cleanup faults.

Next: Android/iPhone capture senders and measured audio transport, then speech
PCM routing and full native regression/package refresh. Existing radio/sound/
network/storage/Wi-Fi native reports refer to the older app; do not call their
whole-app packaging checkpoint current until refreshed. Keep both the new mic
unit and older sealed package evidence. The old `pcm-in` contracts and existing
emulator hosts were not changed. Native wired CarPlay implementation remains on
`UI-CARPLAY-MIC-WORK.md`.
