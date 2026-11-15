# Live lyrics for G Market

Requested November 15, 2026, after the PC/audio/iPhone mirroring work. This is
an implementation backlog and feasibility assessment, not a shipped feature.
The repository is AzeraHeadunit; the K.K. Bossa native interface is currently
called G Market, with the older AzeraSkyMenu executable name. A final public
product name has not been recorded.

## Requirement

Display lyrics synchronized to music using the digital playback signal, never
the car microphone. Preserve smooth playback and touchscreen response. Show
missing lyrics or unavailable audio honestly; do not invent text for silence or
instrumental passages. No audio upload by default.

## Hardware and capture evidence

The original BSP identifies OMAP3530 / Cortex-A8 and maps 256 MiB contiguous RAM.
The exact physical operating frequency and available application RAM have not
been measured. See `analysis/capabilities/iphone-mirroring/decoder-check.md`.

The existing K.K. music-spectrum work observes decoded PCM before wave output
for the supported local decoder path. It is the appropriate software tap to
investigate for this feature. It does not establish a system-wide Stereo Mix
device or playback capture for radio, Bluetooth, other apps or phone sources.
Mixer labels returning success previously proved insufficient evidence of
actual loopback. See `analysis/internal-audio/field-journal.md` and its report.

The upstream whisper.cpp README currently lists approximately 273 MB memory for
the default tiny model, already above the headunit's mapped RAM before CE and
the interface. Quantization reduces weight storage but does not establish a
real-time compute budget, a CE port, or reliable transcription of singing over
instrumental music. Other smaller speech recognizers are not automatically
adequate for arbitrary song lyrics. No model has been downloaded or benchmarked
on the physical headunit. Native real-time transcription is unproven and is an
unlikely first implementation on this hardware.

Source: https://github.com/ggml-org/whisper.cpp#memory-usage

## Implementation order

1. Native offline synchronized lyrics: bounded UTF-8 LRC parsing from USB/SSD
   beside a track, seek/pause-aware playback clock and large centered current
   line with nearby lines. This avoids continuous inference on CE.
2. Optional metadata-based lyric retrieval and caching through a connected
   companion. LRCLIB is one candidate with synchronized lyrics; verify track,
   artist, version and duration before using a match. Respect source terms and
   cache only as permitted. User-supplied LRC must work without internet.
3. Optional transcription fallback on a phone or PC: bounded digital-PCM tap,
   mono downsampling off the audio callback, authenticated transport, timed
   partial/final text back to CE, explicit source availability and user enable.
   Confirm that the particular music source actually exposes its PCM. Phone
   operating systems do not imply arbitrary capture of every other app.
4. Benchmark a genuinely small native recognizer only if measured CPU/RAM
   headroom supports it. Test actual singing, instrumental music, silence,
   track changes, latency and false lyrics. Never block the playback callback
   or reuse the microphone as an undisclosed fallback.

Candidate API documentation: https://lrclib.net/docs

Acceptance must distinguish synchronized stored lyrics from generated live
transcription. The ESP32 is a transport bridge in this design, not the proposed
song-transcription processor. This backlog is not yet connected to G Market UI.
