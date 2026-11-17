# Reverse camera, K.K. visualizer, Karaoke (2026-11-16)

## Reverse camera (`ui/rear-camera.c`, `ui/rear-camera-policy.h`)

Media mode only, when G Market takes HGaMedia's seat and UComH runs.

- **Reverse signal.** UComH forwards the car's `E0/95` report. Bit 2 of its first payload byte is reverse gear, as in LibSystem `0x101c9c`. `runtime/ucomh-media.c` decodes it into `gm_um.reverse`.
- **Loading.** When Media becomes ready, G Market loads the factory `\DiskA\Application\AV\LibVideo.dll` once. It preloads `LibComm`, `LibBackup` and `LibMMCodec` from the same folder first, then calls `lVideoInit(app window)`.
- **Reverse.** G Market calls `lVideoSetRearviewStatus(2)` and `lVideoShowRearView(1)`, as the factory does. LibVideo's worker opens `CAM1:` and shows a DirectDraw overlay on top of everything (UpdateOverlay `DDOVER_SHOW` 0x400, no colour key).
- **While the camera shows.** G Market paints black and ignores touches.
- **Leaving reverse.** `lVideoShowRearView(0)` runs and the UI repaints.
- **Failures.** A failed load never shows anything and retries every 30 s.
- **Tests.** `tests/camera_host.c` has 272 checks on decoding every first byte and on the show/hide/retry policy.
- **Still needs the car.** The emulator has no camera device, so the live overlay, timing and the parking-guide overlay are untested.

## K.K. visualizer (`ui/kk-listen.c`, `ui/kk-fx.c`, `runtime/audio-tap.h`)

- **Internal audio only, no microphone.** G Market's own players write what they send to the speakers into the shared ring `AzeraAudio.Tap.v1`, along with their output latency.
  - Writers: `AzeraMusic.exe` (USB music and Karaoke) and the mirror sound in `AzeraIPhoneVideo.exe`.
  - Every 80 ms K.K. analyses the 1024 frames being heard now with the existing six-band FFT (`music-spectrum.c`).
- **Mouth.** It opens with the 500–4000 Hz energy. Its shape (viseme) comes from where the energy sits: O (low), A (mid), E (bright), U (quiet).
- **Notes.** Every detected strum/onset launches 1–3 music notes from the guitar. They arc out, bounce once, then pop into sparkle debris. They are drawn in the stage band, restored from the backdrop each frame.
- **Radio, Bluetooth audio, CD and AUX.**
  - These are mixed inside the SAF7730 DSP under the car's controller, so their samples never reach a CPU buffer.
  - Evidence: `analysis/internal-audio` report F-003. The wave driver's line-in/CD selections are no-ops and it has no level readback.
  - For those sources K.K. plays a steady 96 BPM groove.
- **Emulator preview.** `KK-GROOVE-EMULATOR-ONLY.marker` next to GMarket.exe forces the groove. `package_usb.py` refuses it.

## Karaoke (`ui/karaoke.c`, `runtime/karaoke-lyrics.c`)

- **Formats.** UltraStar `.txt` with syllable timing (ms = GAP + beat × 15000 / BPM, P1 only for duets), and plain or enhanced LRC. Text is UTF-8 or Windows-1252.
  - Research basis: usdx.eu/format, the UltraStar Deluxe and Performous docs. UltraStar has the largest free song supply.
- **Library.**
  - Locations: `\DiskB\Karaoke` (USB) and `\DiskA3\Karaoke` (head-unit drive). Each song is a folder, or a loose `Artist - Title.lrc` + audio pair.
  - The scan runs in the background and reads only headers. It is sorted by title, holds up to 600 songs, and searches title and artist case-insensitively.
- **Pages.**
  - 26: library, with the search box, a four-row list, paging and Rescan.
  - 27: sing. The current line is in large type with a gold left-to-right wipe through each syllable, the next line is previewed, and there's a progress bar plus Back / Pause / Restart.
  - 28: search keyboard.
- **Audio and sync.** `AzeraMusic.exe` plays the song (MP3 now uses FFmpeg's fixed-point decoder). The time is `position_ms` advanced by the local clock between updates.
- **Tile.** Sources hub tile 6, with a new aero-style icon (`draw-karaoke-icon.py` → `assets/aero-v2/karaoke.png` → `pack-aero-icons.py`).
- **Demo song.** `install/make_demo_karaoke.py` synthesizes public-domain "Twinkle Twinkle Little Star" as MP3 with a matching UltraStar file. `package_usb.py` puts it in a `Karaoke` folder beside `GMarketSetup`.
- **Tests.** `tests/karaoke_host.c` has 21 checks. On emulated CE the library, sing page and syllable wipe were verified.
- **Not done yet.** A library cache file (a rescan reads every header), pitch scoring, a "copy to head unit" button, and CDG.

## Emulator audio speed (fixed 2026-11-16, `iphone-passthrough/build_host.py`)

Played audio and song positions ran at about 1/8 and later about 40% of real time, sounding slow and pitched down. There were two causes:

1. **Wrong sample rate.** The stock CERF player took its rate from the TWL4030 `CODEC_MODE` register. This unit's audio goes McBSP → SAF7730 and never programs that codec, so the field read 0, which maps to "8000 Hz". It now uses 44.1 kHz, the McBSP setup the factory driver actually programs.
2. **Missing half-buffer interrupts.** The factory `saf7730wav` driver refills each half of its 16640-byte buffer on its own interrupt. The stock player signalled once per whole buffer and kept only one buffer in flight. It now plays and signals halves, through `SignalAzeraAudioHalf`, which accepts only that exact channel, and keeps both halves queued.

Measured through `AzeraMusic.log` "speed" lines and `CERF_AZERA_PLAYED_PCM` (an emulator-only dump of what reaches the PC speakers):
- Playback runs at 96–104% of real time.
- The demo melody is recovered note for note, with a mean pitch error of −0.06%.
- The DMA audio model (`--dma-audio`) is still not needed, and the USB bridge is unaffected.

## Song library (2026-11-16)

- **`install/karaoke_library.py import-ultrastar`** converts UltraStar song folders.
  - It writes 128 kb/s MP3s, because the player has no Vorbis decoder and fixed-point MP3 decoding is cheap.
  - It drops video, cover and background references (no images on the stick) and keeps each `license.txt`, plus a combined `CREDITS.txt`.
  - Imported: the 39 Creative Commons songs from github.com/UltraStar-Deluxe/songs (`D:\AzeraKaraoke\library`, about 122 MB). All parse with the real parser (14–87 lines, 101–669 syllables per song).
- **`install/karaoke_library.py import-music`** handles your own music.
  - It reads the tags with ffprobe and fetches time-synced lyrics from LRCLIB (lrclib.net). It sends only title, artist, album and duration.
  - It writes `Artist - Title.lrc` + `.mp3` and lists any songs without synced lyrics.
  - Checked against LRCLIB: "Code Monkey" returned synced lines.
- **Packaging:** `package_usb.py --karaoke-library D:\AzeraKaraoke\library` copies the library into the stick's `Karaoke` folder next to the demo song.

## Rendering speed: measured (emulator, 2026-11-16)

`GM-PERF.marker` next to GMarket.exe logs frame timing every 10 s to `GMarketPerf.log`.

| Home screen with K.K. animating (visualizer + notes) | Average frame |
|---|---|
| Before | 440–670 ms |
| Font cache in `label()` + brush/pen cache in `shape()` (`gm_cached_gdi`) | no change on this screen |
| K.K. body cached per nod pose, only forearm/hand/mouth live (~30 triangles instead of ~200) | 124 ms |
| Those moving parts filled in software into a DIB in the display's own depth (565 on the car), then one blit | 75 ms |

Notes are stamped from pre-rendered sprites with `TransparentImage` (one call each). Emulator GDI costs about 5–10 ms per call, so the car will be much faster than these numbers.

## Rendering speed: plan (from research, 2026-11-16)

The OMAP3530's DSS has no 2D blitter, and TI's CE display drivers do GDI on the CPU (GPE emulation), so every GDI call costs CPU. In order:

1. **Measure per-frame time** for home, K.K., text, AlphaBlend and the final BitBlt.
2. **Quick wins:**
   - Cache fonts, pens and brushes. Fonts are done in `label()` via `font_cached`.
   - Pre-render static text.
   - Use one RGB565 DIBSection back buffer with one BitBlt and one dirty rectangle per frame.
   - Build the app for `-mcpu=cortex-a8 -O2` instead of ARMv4T `-O1`.
3. **Medium:**
   - Replace K.K.'s ~200 GDI `Polygon` calls with a fixed-point scanline triangle rasterizer writing straight into the 565 buffer.
   - Bake icons to 565 + alpha instead of AlphaBlend.
   - Use NEON fills and copies.
4. **Probe DirectDraw** (primary surface Lock/Flip, overlay caps) on the car's `ddi.dll`. Skip OpenGL ES: the car ROM almost certainly lacks the SGX530 driver stack.
