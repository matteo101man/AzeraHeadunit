# CarPlay native DMA audio verification — November 15, 2026

The separate emulator now models the original audio driver's alternating
8320-byte half buffers. Every captured DMA read matches the most recent
original-driver render, and every reused half has a new render. This closes the
post-driver memory-handoff gap in the [clock checkpoint](STATUS-carplay-audio-clock.md).
It does not establish physical speaker output or a negotiated phone audio session.

The original ARM interrupt loops at `0xc0878148` and `0xc0878264` pass ten cases:
HALF bit 4, FRAME bit 8, coalesced flags with either source-counter position, and
no interrupt. Device 1 uses halves 2/3 of the common allocation. The private host
recognizes only the measured 44.1k serial profile and 16640-byte, one-frame,
four-byte-element descriptor. Other layouts retain the original model.

The host snapshots one half, plays it, then raises the corresponding interrupt.
It checks descriptor ownership and generation before signaling. Read-only hooks
at original renderer entry/exit copy actual guest memory; they do not change
samples, registers, return values or completion callbacks. Capture is disabled
unless `CERF_AZERA_AUDIO_CAPTURE` is set. Sources, objects and executable are on
D: under `D:\AzeraEmulators\carplay-audio-dma-*`; prior hosts and the ROM remain unchanged.

The native test uses production decryption/playback and the original CE waveOut
driver, with 36 encrypted packets and 20,736 signed samples across 16k mono,
44.1k stereo and 48k stereo. The capture records 40 native renders and 39 DMA reads;
both halves contain nonzero audio. All 39 snapshots match byte for byte. Normal
drain, in-flight revocation and native handle/header retirement pass with the
existing 250ms plaintext, 500ms callback and 1500ms startup limits.

A separate negative control deliberately signals FRAME for both halves. Native
wave callbacks still pass, but one half renders only once, stays silent and is
reused without refill. The capture verifier rejects it for wrong interrupts and
stale halves. Its playback result remains **failed**; only detection of the
intentional fault passes. This demonstrates why callback success alone was
insufficient.

The [audit and captures](carplay-audio-dma/) retain both runs, their hashes,
original-instruction proof and private build metadata. Captures contain only
synthetic fixture audio. The verifier replays the capture comparisons, decrypts
the input packets and checks original-ROM, source and executable hashes.

```powershell
python carplay-ce/tests/validate_audio_dma_contract.py
python carplay-ce/tests/build_audio_dma_host.py
python carplay-ce/tests/run_audio_dma_native.py --isolated-host
python carplay-ce/tests/run_audio_dma_native.py --isolated-host --frame-only-control
python carplay-ce/verify-audio-dma.py
python carplay-ce/verify-audio-clock.py
```

The memory comparison does not independently prove resampling waveform accuracy,
physical DAC timing or speaker latency. RTSP/UDP audio negotiation, codec
admission, microphone capture, factory resource ownership and actual MFi/phone
acceptance remain open. The installed UI still does not advertise CarPlay audio;
factory takeover and shipping installation remain disabled. Device 0's earlier
separate host stack-overflow remains unresolved. Next work is negotiated audio
admission/lifecycle on the existing verified session transport.
