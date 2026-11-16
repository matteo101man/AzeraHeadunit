# G Market sound, sources, live mirror, files — November 15, 2026

Everything below runs in the CE emulator. Nothing was installed on the car.
Items marked **car** or **phone** still need a physical check.

## What works now (emulator-verified)

| Feature | How it was verified |
|---|---|
| Live iPhone picture in G Market | Real iPhone 13 over the PC bridge. FFmpeg H.264 decodes on CE; the picture fills the mirror view. |
| Landscape mirror (default) | The picture is turned 90° (phone top on the left) and fills 800 px wide. The top-right button switches to portrait. |
| Mirror audio, playback half | A harness wrote a 48 kHz stereo 440/660 Hz stream into `AzeraIPhone.Audio.v1`. The emulated DAC received 14.6 s of continuous audio at exactly 440.1/660.1 Hz. |
| UI sounds (demoscene / Dreamcast style) | 10 synthesized effects. They reached the DAC at the correct pitch (tap 1573 Hz vs 1568 synthesized; back 784 Hz). The prompt route is leased from the car as recorded: `D0 02 FD 02` → `D0 12`, `FD 03` → `D0 13`. Counters are on the Info page. |
| USB music player (`AzeraMusic.exe`) | MP3, AAC/M4A, FLAC and WAV each played to the end. Next and Quit work. Pitch is exact (220.0 Hz test chord) at the DAC. |
| CD / AUX / Bluetooth audio sources | Requests come from the factory libraries: AUX `C0 01 01` (LibAUX), CD `A1 01 01` (LibCDP), USB `AD 02 01 00` (LibUSB), BT `C9 01 01` (btNeoP). The car's `E0 14 <src>` reply is acknowledged; BT gets `E0 02 04 C9`. **The emulator's car replies are simulated.** |
| Settings > Files | Browses all drives. Recursive copy (byte-identical), move (copy+delete across drives), delete with confirm, and play audio on a second tap. |
| Info > Open CE desktop | Hides G Market, starts `explorer.exe` if it isn't running (the car boots without it), shows a Back to G Market button, and closes the shell it started on return. |
| Bluetooth calling | The manual keypad is removed (as requested). Contacts → choose a number → Call / Answer / Hang up / Mute / Audio transfer remain. |

## 30 fps mirroring — where it stands

* The phone always sends 1170x2532 H.264 High. It ignores the 800x480 we request, and every slice is a reference frame, so frames can't be skipped.
* Emulator decode: 155 ms/frame full, 112 ms/frame without deblocking (synthetic clip). The real capture gives 170/120 ms. The emulator runs NEON through helpers, so the car should be faster, but nobody has measured it yet.
* Already applied:
  * deblocking skipped (invisible after a 5x downscale);
  * only the newest frame is converted;
  * the decoder jumps to the newest keyframe when it falls behind;
  * G Market repaints only when a new frame arrives;
  * audio runs on its own thread.
* **Next (car):** run `iphone-usb/decoder/stage_car_benchmark.py`, copy `build/car-benchmark/AzeraDecodeBench` to USB, and run `decode_test.exe` from the CE desktop. Its `decode-test.txt` gives the car's real ms/frame (33 ms is needed for 30 fps).
* **Measured:** the same decoder on an 800x368 H.264 Main clip runs at **22 ms/frame (≈45 fps)**, or 19 ms with deblocking skipped, even in the emulator. Compare 155 ms at 1170x2532.
* **30 fps achieved end to end on the head-unit side (emulator).** `video_feed_test.exe` plays the driver's role and feeds the 800x368 stream into `AzeraIPhone.Video.v1` at 30 records/s. `AzeraIPhoneVideo.exe` decoded 599/600 and published 598, measured at **29.95 pictures/s** with 0 resyncs. Colors were checked from the published RGB565 frame. Two changes made this possible:
  * a NEON YUV→RGB565 fast path for streams that already fit the screen;
  * a publish rule of "newest frame, or at least 30 ms since the last one".
* So 30 fps needs only a landscape-sized stream from the phone.
* The phone's USB (QuickTime) mirror stream is fixed at native resolution, so the smaller stream must come another way:
  * an iOS Broadcast Upload extension encoding about 800x370 at 30 fps over the existing USB link (the ReplayKit/usbmux transport already exists in `phone-bridge`), or
  * an AirPlay-mirroring receiver over Wi-Fi, where the receiver advertises its resolution (a large port: FairPlay setup).
* The OMAP3530 DSP decoder is limited to roughly 720p, below the phone's native size, so it can't replace this.

## Still needs the car or the phone

1. **phone:** driver-side audio extraction from real `eat!` packets (AFMT says 48 kHz stereo 16-bit LPCM). Plug in, start the mirror with sound playing, and run with `CERF_AZERA_AUDIO_CAPTURE`.
2. **car:** that the car answers the source requests and the prompt-route lease the way the recorded factory traffic shows, and that sound is audible.
3. **car:** USB music on wave device 0 (the factory music output). The emulator can't model device 0 (its host stack overflows), so emulator runs use device 1 via the `AzeraMusic.device1` marker; never copy that marker to the car.
4. **car:** Bluetooth pairing/calls need the factory Bluetooth stack (btNeoP), which standalone G Market's transport currently excludes. Only the audio-source request is wired.

## Deploying to the car

Next to `GMarket.exe`, copy:

* `AzeraIPhone.dll` (`iphone-usb/dist`)
* `AzeraIPhoneVideo.exe` and `AzeraMusic.exe` (`iphone-usb/decoder/build`)

Never copy `GM-TRANSPORT-EMULATOR-ONLY.marker` or `AzeraMusic.device1`. The evidence-pinned `package.py` doesn't include these yet.

## Tools added

* `analysis/emulator-tools/iphone-passthrough/run_watch.py` runs the emulator unattended. It stops on a guest exception (reporting module+offset), on an emulator halt, on a done marker, or on a timeout.
* `build_host.py` adds the CarPlay DMA audio model (`CERF_AZERA_AUDIO_CAPTURE`), an interpreter for ARMv6 media instructions, `CERF_AZERA_ALIGN_LOG`, and Micom replies for the prompt route and source requests (emulator only).
* `iphone-usb/decoder/ce_build.py`:
  * every Cortex-A8 exe enters through `__ce_entry`, which realigns SP to 16 (CE starts threads 4-aligned and faults on NEON stack stores);
  * the C shim builds with `-fno-builtin` (`pow(2,x)` was being rewritten into a recursive `exp2`).
* `ffmpeg_ce_patch.py` re-applies all FFmpeg changes to a fresh 7.1 tree. A second tree, `D:/AzeraEmulators/ffmpeg-src/audio`, holds the audio decoders and demuxers.

## Pitfalls hit this session

* Bash heredocs halve backslashes. Write C/Python containing `\\` with the Write/Edit tools. This caused a broken `explorer.exe` path that the emulator hid, because the shell was already running there.
* `git worktree remove --force` deletes through junctions. It wiped `analysis/collector-tools`, which I restored as Zig 0.13.0 plus pyelftools; the rebuilt GMarket.exe hash is identical.
* Heartbeats written as `tick|1` can be ahead of the reader's clock. Compare with signed differences.
