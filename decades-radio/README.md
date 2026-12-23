# Azera Decades Radio (USB Offline Vintage Radio)

Turn real off-the-air 1970s–1990s radio recordings ("airchecks") into a live-feeling multi-region FM radio dial on your USB stick (`\DiskB\Decades\`).

## How it works

1. **Real recordings (`sources.json`)**: Curated off-the-air cassette and FM broadcasts complete with period DJs, jingles, commercials, and music across **1970s**, **1980s**, and **1990s** in **United States**, **Japan**, and **Italy** (18 core stations across all 3 decades × 3 countries, plus optional bonus 80s stations).
2. **WinCE-optimized CBR MP3 (`build_decades_usb.py`)**:
   - Encodes every station into a single **128 kbps CBR, 44.1 kHz stereo MP3** (use `--no-normalize` for fast encoding).
   - Uses pure ASCII filenames (`70s\US\us-70s-kfrc.mp3`, `80s\US\us-80s-z100.mp3`, `90s\US\us-90s-kroq.mp3`) to avoid the Windows CE `FindFirstFileW` hang on non-ASCII characters.
   - Stitches multi-tape stations with a short 1.2-second vintage FM static transition.
   - Writes `Decades\catalog.txt` with exact millisecond durations AND per-segment `SEG|` rows (`station_freq`, `location`, `date`) so the 2-line vintage tuner toast displays the exact station, FM frequency, city, and airdate for whichever broadcast is playing.
3. **Station logos & native G Market decade icons (`build_logos_and_icons.py`)**:
   - Packs the 4 native G Market cel-shaded icons (`All`, `70s` vinyl LP, `80s` cassette, `90s` CD) into `usb-sky-menu/source-replacement/assets/decades/packed.h`.
   - Renders `48×48` premultiplied BGRA `.argb` retro station badges into `staged/Decades/logos/<station_id>.argb` (drop a custom PNG into `decades-radio/custom_logos/<station_id>.png` to override any station logo).
3. **Real-time radio feel (`live_offset_ms`)**:
   - Tuning to a station (or pressing Next / Previous to seek to the next station) calculates:
     ```
     start_ms = (fnv1a_32(station_id) % duration_ms + clock_ms) % duration_ms
     ```
   - Switching from US Rock to Japan FM for 4 minutes and flipping back drops you in **4 minutes later**, just like a live broadcast, and each station loops seamlessly at the end of its tape.

## Quick start (PC)

List all configured starter stations:
```powershell
python decades-radio\fetch_decades.py --list
```

Download the 80s starter pack (all three regions, or start with one station to test):
```powershell
# Test with one station from each country first (~150 MB):
python decades-radio\fetch_decades.py --station us-80s-z100 jp-80s-jwave it-80s-stereonotte

# Or download all 13 starter 80s stations (~32 hours total):
python decades-radio\fetch_decades.py --decade 80s --region US JP IT
```

Build the WinCE-ready `Decades/` folder (and optionally copy directly to your USB stick with SHA-256 readback verification):
```powershell
# Build locally to decades-radio\staged\Decades\:
python decades-radio\build_decades_usb.py

# Or cap each station to 90 min / 96 kbps for a smaller USB footprint, and stage to E:\Decades:
python decades-radio\build_decades_usb.py --bitrate 96 --max-minutes 90 --usb E:
```

Preview the live-clock dial right on your PC:
```powershell
python decades-radio\preview_radio.py --status
python decades-radio\preview_radio.py
```

## Finding more 70s / 80s / 90s recordings

Search Internet Archive directly from the fetch script:
```powershell
python decades-radio\fetch_decades.py --search-ia "aircheck 1970s rock"
python decades-radio\fetch_decades.py --search-ia "aircheck 1990s pop"
```

Add new entries to `sources.json` with `"decade": "70s"` or `"90s"` (supports `"type": "archive"`, `"type": "youtube"`, or `"type": "local"` for your own MP3/WAV/FLAC files), then re-run `fetch_decades.py` and `build_decades_usb.py`.

## On-USB layout (`\DiskB\Decades\`)

```text
\DiskB\Decades\
  catalog.txt          # decade|region_code|region_name|station_id|station_name|subtitle|duration_ms|rel_path
  tune-static.mp3      # 0.35s synthesized FM static burst for station switches
  80s\
    US\
      us-80s-z100.mp3
      us-80s-kyuu.mp3
      us-80s-kmel.mp3
      us-80s-kfog.mp3
      us-80s-kroq.mp3
    JP\
      jp-80s-jwave.mp3
      jp-80s-fm-tapes.mp3
      jp-80s-nhk-sound.mp3
      jp-80s-tokyo-yokohama.mp3
    IT\
      it-80s-stereonotte.mp3
      it-80s-lady-radio.mp3
      it-80s-base101.mp3
      it-80s-studio-b4.mp3
```
