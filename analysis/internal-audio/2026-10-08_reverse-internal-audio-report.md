# Internal music PCM and K.K. spectrum experiment

The updated GMarket candidate contains a decoder PCM observer, six-band FFT
and a smooth jointed guitar stroke. The latest owner revision requests an
independent looping head nod: the head pivots gently around the neck every
1.8 seconds while the body and guitar remain planted. Spectrum attacks drive
an eased 140 ms downstroke and 240 ms return from a fixed elbow, with an arcing
wrist and continuous retriggers. Idle sway and idle strumming remain removed.
The microphone no longer drives music
animation. Bluetooth and radio are still outside the verified PCM path.
This is an experimental implementation awaiting physical playback validation.

## Scope and evidence

The owner authorized analysis of supplied firmware and continued development
of Homebrew, including a guitar spectrum experiment. Work used local original
binaries, recovered CE drivers, ARM execution and the original-ROM emulator.
No physical headunit, USB, firmware, registry or original backup was changed.
The current Bluetooth/call UI was preserved in the regenerated candidate.

| Evidence | Artifact | Meaning |
|---|---|---|
| E-001 | `manifest.json`, `corpus/*/coverage.json`, original codec and driver functions | Input hashes and original audio call flow |
| E-002 | `native-abi-validation.json`, referenced original-ROM log | Real CE module loading, addresses and read APIs |
| E-003 | `../../usb-sky-menu/GMarket-v2-candidate/music-spectrum-validation.json` | Current candidate ARM copying, FFT, poses and fault handling |
| E-004 | Current candidate `native-validation.json` and `package-validation.json` | Installation/readback and exact packaged identities; neither proves physical audio |
| E-005 | `spectrum-preview.json`, generated WAV and GIF | Generated-song experiment using actual candidate ARM FFT and mesh |

Ghidra recovered 899 codec, 275 waveform-driver and 105 McBSP functions, with
zero decompile failures and all supplied unwind seeds covered. Gaps, data,
compiler approximations and non-seeded ranges remain documented in coverage
and semantic-warning files. Successful decompilation alone is not validation.

## F-001: Internal decoded PCM exists before wave output

`LibMMCodec.dll` SHA-256:
`c12b131c530494b81b8f50f13ec337111d40633da087cf554ef29785226419f7`.
Preferred image base: `0x100000`.

- Original VA `0x1163e8` opens wave output device 0 with PCM tag 1, 16-bit,
  decoder sample rate, and mono/stereo format. It allocates/prepares four
  `0x4800`-byte buffers and prefills from the decoder/DSP queue.
- VA `0x116bc4` queues headers 0–3, then fills and requeues completed headers
  using a cyclic index. VA `0x1149ec` handles output completion.
- Header array: RVA `0x5259fc`; wave handle: RVA `0x525a7c`;
  codec type/rate/channels: RVA `0x140ca0`.
- VA `0x117968` tears down playback and frees buffers.

The supported optional MatMessage hook runs in HGAMedia, which imports this
codec. The observer can use that process's existing wave handle. It does not
load a new codec or output stream in production.

## F-002: CE handles and addresses require separate treatment

A standalone native check initially failed with error 126 because LibComm
was not in its dependency search path. Explicitly loading the original
LibComm before the original codec resolved that fixture issue.

The next check exposed an incorrect assumption: HMODULE is opaque on this CE
build. Treating it as an image base failed ReadProcessMemory with error 87.
The fix derives the base from the original `lmmCodecGetImageWidth` export
(RVA `0x138e0`) and verifies four code anchors before using it.

The final original-ROM test loaded an opaque codec handle and found base
`0x40d00000`. It read all four anchors, verified the relocated state pointer
`0x40e40c78` and read 12 bytes of actual codec state with a real process
handle. It also resolved waveOutGetPosition. No music/capture stream was
opened by this compatibility probe. Production additionally checks the
relocated playback-header pointer.

## F-003: Recording controls do not establish music loopback

Registry WaveDev names `saf7730wav.dll`. Its input initialization at
`0xc0878ca0` configures the AK5701 microphone ADC; `0xc0879940` initializes
microphone input. Driver dispatch at `0xc087537c` reports two output devices
and one input device.

Mixer labels include LineInput, Microphone and CD. But the Input Mux setter
at `0xc08790a4` accepts `0x1002`, `0x1003`, `0x1009` by returning zero, and
rejects other values with 11. It does not write state or call a routing
operation. Executing the unchanged ARM function confirms zero writes.
Therefore a successful mixer selection is not evidence of loopback capture.

The supplied Bluetooth owner exposes control/state operations but has no
verified PCM export or wave input/output imports. Its established streaming
operations submit control requests to the module. This does not establish
that music samples traverse readable CE buffers. No guessed DSP/ADC routing
registers were written. The universal “whatever song is playing” goal is
unresolved for Bluetooth/radio without further module/headunit evidence.

## Implemented path

```mermaid
flowchart LR
  A[Original decoder PCM queue] --> B[Original four playback buffers]
  B --> C[Existing wave output]
  B --> D[Read-only cursor-aligned copy]
  D --> E[1024-frame Hann FFT]
  E --> G[Midrange attack: guitar stroke]
```

Only source authorities `0x0a` and `0x13`–`0x16` permit the observer. Unknown,
radio, satellite, AUX and Bluetooth sources clear music motion. Checks require
the expected module signatures, state pointers, format, queue flags, playback
cursor and consistent headers before/after copying. Read failure, changed
format/code, teardown race, silence or a stalled cursor fail closed. Copies
are app-owned; OEM memory, callbacks and wave routing are never modified.

The fixed-point FFT removes DC, applies a Hann window, and analyzes stereo
channels separately. Six bands span 35–180, 180–500, 500–1400, 1400–4000,
4000–8000 and 8000–24001 Hz. Bass remains available as a frequency band but
does not drive body movement. Midrange onset
drives one eased down/up guitar stroke. The decorative head loop uses elapsed
animation time independently of audio. Analysis runs at most every 80 ms while
the app is visible and foreground. Stale data clears after 300 ms.

## Validation and practical limits

Run `python validate-spectrum.py --production` from this directory. It
executes original codec ARM queue code with explicitly generated decoder PCM
and simulated CE waveform boundaries, then the actual candidate ARM observer,
FFT and pose code. It verifies exact copies, a crossed header boundary, six
test frequencies, five sample rates, mono/stereo, opposite stereo phase,
independent motions, silence/DC, pause, source gates, seven fault classes,
no OEM writes, and offscreen analysis suppression.

Existing maintenance, loader, voice/touch, Bluetooth and call/contact tests
are separately regenerated for the current binaries. Native installation
uses disposable RAM volumes and the original ROM. Actual device music,
Bluetooth PCM, audible output and frame timing are not part of these tests.

The snapshot begins at the playback cursor and reaches one FFT window ahead
(about 23 ms at 44.1 kHz). Header rechecks reduce teardown/refill races but
cannot prove all real scheduling/lifetime behavior. Physical validation must
include seeks, repeat, pause/resume, source changes, long playback and CPU/UI
latency. Streaming Bluetooth/radio needs its own validated PCM boundary.

## Reproduction

1. `python usb-sky-menu/source-local/build.py`
2. `python analysis/internal-audio/validate-spectrum.py --production`
3. Run the candidate's maintenance, regression, Bluetooth/call UI and native
   installation checks described in its README and BT-INTEGRATION.
4. `python analysis/internal-audio/preview-spectrum.py --production`
5. Seal Bluetooth evidence and run `source-local/package.py` only after all
   exact-identity checks pass.

The main source is `source-local/music-spectrum.c`; lookup tables and exact
codec anchors are committed alongside it. `build-spectrum.py` preserves an
independent experimental build. Preview audio is generated test PCM, not an
owner recording or a captured Bluetooth song. Preview rasterization is an
approximation of CE GDI; FFT and K.K. mesh commands execute compiled ARM.
