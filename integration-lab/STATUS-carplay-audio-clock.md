# Native audio clock correction - November 15, 2026

The CarPlay PCM backend now passes its original-ROM waveOut delivery and cleanup test on a separate,
clock-corrected emulator. The earlier [audio port](STATUS-carplay-audio.md)
recorded a real failing test; those results remain unchanged. This checkpoint
fixes an emulator mismatch and establishes emulated native PCM delivery. RTSP
audio negotiation, UDP audio, codec admission and factory routing remain open.

The existing Ghidra audio corpus was checked against the unchanged
`saf7730wav.dll` SHA-256
`ebbe4d73617c054eb06705bfcace52f4a4a4d3c09690093019ea6818b0cbd33a`.
A new read-only headless inspection exports metadata for two original functions:

| Address | Role | Observed result |
|---|---|---|
| `0xc08737b0` | Playback pitch/rate step | Unity Q15 advance at nominal 44,100 Hz |
| `0xc0878ca0` | Audio serial-port setup | Device 1 uses the same serial registers for 16k, 22.05k, 44.1k and 48k sources |

The actual original ARM instructions execute in the verification harness. The
pitch calculation has step 32768 at 44.1k, 11888 at 16k and 35666 at 48k. The
device-1 setup writes SRGR1 `0x0f43`, SRGR2 `0x101f`, PCR `0x0a02`, XCR1 `0x00a0`
and XCR2 `1`. These establish the driver's nominal software PCM clock contract;
they do not measure the physical oscillator or speaker latency. MMIO, Sleep and
an ADC gain query are explicitly controlled boundaries in this ARM test.

The emulator had obtained this headunit's audio rate from the EVM TWL4030 codec
model, whose unprogrammed value selects 8kHz. Azera's SAF7730 driver does not
configure that codec. The emulator also started DMA audio before the McBSP
transmitter had been enabled. This made the small-buffer playback test a poor
representation of the headunit's configured output path.

The separate build recognizes the exact observed Azera serial profile and
selects its nominal 44.1k PCM clock. Unknown profiles retain the original TWL
path. DMA audio waits for the transmitter's enable transition. The profile
matcher passes 672 ARM checks against the original instruction results,
including every one-bit register mutation, invalid element sizes and null
configuration. It does not change guest return values, sample data, callback
headers or production deadlines, and adds no synthetic WOM_DONE completion.

Build sources, objects and executable are on D: under
`D:\AzeraEmulators\carplay-audio-*`. The original emulator source is read-only
input; generated changes are confined to that private copy. Its existing license
and third-party notices are copied with it. Hashes confirm that the normal,
microphone, radio, brightness, vehicle, CarPlay and composite host executables
stay unchanged. The guest uses the original ROM, SHA-256
`3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c`.

The new native test supplies encrypted PCM packets from local fixture files,
then uses production packet decryption, endian conversion, copied playback
buffers and the real CE waveOut API/driver. It exercises 16k mono voice, 44.1k
stereo and 48k stereo. The original driver resamples source formats into its
native PCM path; the test does not replace that driver operation with a mock.
There are 36 verified encrypted packets containing 20,736 signed samples. The
driver reports 32 normal buffer completions. Two rounds drain fully; the final
round revokes the output lease with four buffers queued and resets/unprepares/
closes them. All application wave handles and headers retire.

Warm-up remains limited to 1500ms, steady-state callback waiting to 500ms and
pending plaintext freshness to 250ms. None was increased for this correction.
The kernel's DMA clock can remain running across waveOut client closes; the
trace therefore establishes the configured clock rather than requiring one
hardware start per client open.

The [independent audit](carplay-audio-clock/checkpoint.json) checks original ARM
and Ghidra evidence, exact profile matching, private host/source hashes, unchanged
firmware and other hosts, every authenticated packet/sample, native cleanup and
the production timing limits. Supporting reports are in
[carplay-audio-clock](carplay-audio-clock/). Earlier failed measurements remain in
[carplay-audio](carplay-audio/); they are not relabeled as passes.

```powershell
python carplay-ce/tests/validate_audio_clock.py
python carplay-ce/tests/run_audio_clock_ghidra.py
python carplay-ce/tests/validate_audio_clock_model.py
python carplay-ce/tests/validate_audio_dma_halves.py
python carplay-ce/tests/build_audio_clock_host.py
python carplay-ce/tests/run_audio_clock_native.py --isolated-host
python carplay-ce/verify-audio-clock.py
```

This test uses synthetic keys and an explicit local output lease. It does not
establish a negotiated CarPlay audio session or grant authority over factory
audio. The default/native playback runner still uses the unchanged EVM host;
use the dedicated clock runner for this checkpoint. Device 0's separate host
stack-overflow failure remains unresolved. The installed UI does not advertise
CarPlay audio yet. No physical phone, speaker, microphone or car was tested.
The original ARM interrupt loop also confirms an 8320-byte half-buffer contract:
CSR bit 4 renders half 0 and bit 8 renders half 1; coalesced flags select a half
using the DMA source counter. A new five-case original-instruction test records
that behavior. The generic emulator player currently signals full-frame events.
Its half/frame cadence and post-driver PCM stream fidelity must be verified
before declaring continuous audio correct. This checkpoint verifies samples
before waveOut, native callbacks and cleanup; it does not verify post-DSP PCM.

Next work is that DMA half/frame model and post-driver sample verification, then
RTSP/UDP audio admission and lifecycle, input capture, codec negotiation and
factory audio-resource/app-state routing.
