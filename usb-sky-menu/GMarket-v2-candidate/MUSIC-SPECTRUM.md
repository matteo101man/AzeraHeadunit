# Internal music spectrum experiment — October 8, 2026

K.K. strums to internal decoder PCM. Midrange attacks trigger a smooth eased
guitar stroke: a 140 ms downstroke and a relaxed 240 ms return. The forearm
pivots from a fixed elbow and the wrist follows an arc across the strings.
Retriggers interpolate from the current hand position without snapping.
His head independently nods in a gentle 1.8-second sine loop around the neck.
The body and guitar stay planted. Idle sway and idle strumming remain removed.
The microphone is used only for voice commands. No source/volume status is
used as fake audio; the head loop is decorative, not a beat detector.

This is an experimental decoder feed, not universal system-audio capture.
Bluetooth, AM/FM, satellite and AUX have no verified PCM feed through this
path. His picking hand rests without an internal music feed. Physical-headunit playback
and synchronization have not been tested.

## What the app reads

Homebrew's supported optional hook runs inside HGAMedia. The observer locates
the already loaded original `LibMMCodec.dll` through `lmmCodecGetImageWidth`.
CE DLL handles are opaque; the exported code address supplies the image base.
Four original code signatures and two relocated state pointers must match.

For decoder source authorities `0x0a` and `0x13`–`0x16`, the app reads the
existing playback handle, format, four prepared/queued headers and the
playback cursor. It copies 1,024 frames into app-owned storage and rechecks
the headers and handle. It never changes codec code, callbacks, buffers,
volume, driver routing or the output stream. A failed check stops analysis.

A fixed-point Hann FFT separates six bands, from bass through treble. Stereo
channels are analyzed separately so opposite phase does not cancel the
response. Pause/stalled position and missing frames clear the guitar stroke after
300 ms. The observer and FFT run only while Homebrew is visible and foreground.

The snapshot reaches up to one FFT window ahead of the playback cursor
(about 23 ms at 44.1 kHz). Cursor behavior, buffer reuse and CPU/render latency
need a parked physical test, including seek, repeat, pause and source changes.

## Evidence and boundaries

- `music-spectrum-validation.json`: original codec ARM queue code and compiled
  candidate observer/FFT/poses; decoder samples and CE audio APIs are explicit
  test boundaries, not a real Bluetooth stream.
- `music-native-abi-validation.json`: original CE ROM; real module loading,
  export-derived addressing, relocated data pointers, process-memory reads
  and playback-position API resolution. This does not test audible playback.
- `native-validation.json`: current recovery manager installation, exact
  internal payload readback, scene loading, recovery reopening and restoration
  of the original Bluetooth owner in disposable emulator storage.

The recovered recording path initializes the microphone ADC. Its labeled
Input Mux setter returns success for several selections but makes no writes.
Consequently, switching its label cannot create music loopback. No supported
Bluetooth PCM export was found. The unresolved next step is a verified PCM
tap in the Bluetooth/radio audio path; headunit/module evidence is required
before treating either as a supported spectrum source.

Reproduce the spectrum tests:
`python analysis/internal-audio/validate-spectrum.py --production`.
The generated-song preview in `analysis/internal-audio` executes the candidate's
actual ARM FFT and mesh code, with approximate PC rendering of CE drawing calls.
