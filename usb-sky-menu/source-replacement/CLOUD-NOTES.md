# Cloud features (car side)

G Market reaches the internet through the ESP32-S3 bridge. The car sends plain
HTTP/1.0 over PPP-over-USB to `http://10.77.0.1:8080`, and the ESP32 forwards it
to the Firebase function. The contract is `cloud/API.md`. Nothing here has been
tested in the car or with a real ESP32 yet; the evidence is listed at the end.

## Files

| File | What it does |
|---|---|
| `runtime/net-http.c` | Pure HTTP client: non-blocking connect, `select()` waits (SO_RCVTIMEO is unsupported on this CE), GET/POST to memory or to a file (`.part`, SHA-256 check, then rename), `X-Car-Key`, kv/UTF-8/URL helpers, SHA-256, version order |
| `runtime/cloud-sched.c` | Pure scheduler: online gate, minimum intervals, 30 s to 30 min backoff, `retry_after`, voice limit of 40 per day |
| `ui/cloud.c` | Worker thread, Winsock bound from `ws2.dll` at run time, car key, every endpoint job, UI hand-off, clock apply, phone now-playing (stub), art, logs |
| `ui/cloud-weather.c` | Home weather box and its partial-redraw hook |
| `ui/cloud-voice.c` | Hold K.K. to talk: capture, send, play the answer |
| `ui/cloud-pages.c` | Page 29 (Internet radio) and page 30 (Podcasts / music sync) |
| `install/ops-logs.h` | `op_collect_logs_stage`: copies the logs into `\DiskA3\GMarket\logstage` for upload; `car-key.txt` is never copied |
| `install/boot.c` | `boot_stage_logs`: also stages logs on every automatic or requested log copy, but only when `car-key.txt` exists |
| `install/update.h` | Anti-downgrade: `ia_bundle_not_older` refuses a bundle older than the installed manifest |
| `install/net-bridge.h` | Setup registers or removes `AzeraBridgeNet.dll`, using phone-bridge's helper DLL |
| `install/package_usb.py` | Adds the four network DLLs to the stick. Wi-Fi `.azup` bundles leave them out, because CE keeps them loaded |

## Rules kept

- **Threads:** one worker makes every request, one at a time (the gateway answers 503 otherwise). The UI thread never waits: it only tries the mutex (`WaitForSingleObject(...,0)`), and every file-system call runs on the worker.
- **Online gate:** nothing is sent unless `gm_wifi_view.network.state==AS_ONLINE`. The Wi-Fi worker (`gm_wifi_open`) now starts 15 s after G Market starts, not only on the Wi-Fi page, so the PPP link can come up.
- **Intervals:** these follow API.md exactly, with car-side minimums for the other endpoints (all below the server counters):

  | Endpoint | Minimum interval |
  |---|---|
  | time | 1 h |
  | weather | 15 min |
  | update check | 6 h |
  | lyrics, art | once per song |
  | radio list, podcast list, music manifest | 10 min |
  | log upload | 5 min (faults: 30 min apart, at most 4 per start) |
  | voice | 10 s apart, 40 per day |
  | file downloads | 5 s apart |
- **Backoff:** any error or 429 rests every endpoint for 30 s, doubling up to 30 min, or for the server's `retry_after` when that is longer (capped at 24 h). One success clears it.
- **Logs:** they go to `\DiskB\GMarketLogs` as before. The upload stage is `\DiskA3\GMarket\logstage` plus one bundle file, `\DiskA3\GMarket\logupload.tmp`, which is deleted after a successful POST.
- **File names:** downloads are plain ASCII (`[A-Za-z0-9 ._()-]`, at most 70 characters, audio or `.lrc` extensions only).
- **No markers:** there are no `*EMULATOR-ONLY*` markers.
- **Memory:** the big buffers (about 1.3 MB: voice answer, recording, lyrics, art, lists) are one `VirtualAlloc` block (`GM_CLOUD_MEM`, `gm_cm`), made when the worker starts. Only about 24 KB of statics stay in the image. As image statics they pushed the whole-app ARM harnesses (`validate-phone-ui.py` and those built on it, which map 0x10000..0x510000) past their memory map.

## Car key

The first worker start creates `\DiskA3\GMarket\car-key.txt` (64 hex digits from `CryptGenRandom`, or `CeGenRandom` as fallback) with `CREATE_NEW`. A damaged key file is left alone: the car is never re-keyed silently.

The car ID is SHA-256(key). It is written to `car-id.txt`, logged in full, and its first 16 digits appear on the Information page. Register it as Firestore `cars/{id}`; until then every request answers 401, which the Information page reports.

## Features

- **Clock:** `/time` (UTC + `tz_offset_min`) is applied like the iPhone time: `SetLocalTime`, then `gm_clock_save`, then a toast. The clock is left alone when it is within 20 s.
- **Weather:** the box sits at x 646..790, y 222..330. The upper part of the strip (y 84..218) is shared with the animated title and the lyrics bubble. `gm_home_partial` redraws the box only when a new reading arrives or it goes stale (3 h).
- **Updates:** `/update/latest`, compared with the installed manifest version (only when G Market was installed by Setup). The bundle goes to `\DiskA3\GMarketInbox\GMarket-<v>.azup` (`.part`, size and SHA-256 checked, then rename). A version the launcher already rejected (`.azup.rejected`) is not downloaded again. Information then offers "Restart to install update" as before. The launcher refuses downgrades.
- **Logs:** Information > Send logs. Under the launcher it also drops `collect-logs.txt`; the launcher stages the logs and G Market waits up to 20 s for `ready.txt`. Faults (`gm_autolog_request`) upload automatically. After a crash the launcher stages the logs, and the next start uploads them once online.
- **Phone lyrics and art:** **STUB.** `cloud/API.md` has no "Now playing (USB)" section yet. `ui/cloud.c` reads a placeholder shared block, `AzeraBridgeLab.NowPlaying.v1` (`GM_NOWPLAY`), that nothing writes yet. Replace `GM_NOWPLAY` and `gm_np_read` when the format is documented.
  - The LRC from `/lyrics` goes into `usb-music.c`'s song with `gm_usb_src=1`, so the bubble, word colours and mouth follow the phone's clock. USB Music always wins.
  - `/art` (96x96 RGB565) is fetched for the phone song or the USB song (tags), and drawn on Now playing in place of the disc icon.
- **Internet radio:** `/radio` stations with plain `http://` URLs only (the car does no TLS). Tapping one calls `gm_music_play(L"http://...")`. Playback depends on the AzeraMusic stream input that another session is adding.
- **Podcasts and music sync:** episodes download to `\DiskB\Music\<Show - Title>.mp3`. `/music/manifest` files are downloaded when missing or a different size (size and SHA-256 checked), at most 40 per run. The ESP32 caps each request at 120 s, so a large episode can fail on a slow link.
- **Voice:**
  - A short K.K. tap still starts the factory voice command. Holding for 700 ms records 16 kHz mono (up to 8 s) through the same `waveIn` device as `kk-listen.c`.
  - The answer (22050 Hz) plays as `GM_SFX_VOICE` on the UI-sound device, and no click can cut it. `kk_listen_poll` feeds those samples to K.K.'s mouth.
  - While a request runs, K.K. taps are swallowed. Taps elsewhere are not.

## Evidence

ARM validators (unicorn, the shipped code):

- `validate-net-http.py`: 54 checks against a fixture socket peer.
- `validate-cloud-sched.py`: 164 checks.
- `validate-weather-ui.py`: 89 checks, layout and redraw.
- `validate-cloud-voice.py`: 34 checks, the voice flow.

`validate-redraw-ui.py` now treats `gm_cloud_poll` as one of its stubbed worker polls, like `gm_wifi_poll`, and checks it runs on every timer tick. `validate-pen-ui.py` uses the same UI class.

`install/tests/test_install.py` adds a downgrade refusal, log staging with a car key, and `car-key.txt` never being copied.

Full validator run on 2026-11-19: 78 of 91 pass. The 13 failures all trace to causes outside this work:

- **Compile errors** (`gm_status_label` undeclared in `ui/clock.c`, `ui/time-zone.c`, `ui/vehicle-status.c` and others; earlier uncommitted work): `validate-clock-ui`, `validate-clock-format`, `validate-brightness-ui`, `validate-dimmer-control`, `validate-time-zone`, `validate-vehicle-ui`.
- **Harness memory map:** `validate-carplay-ui`, `validate-carplay-admission`, `validate-carplay-touch` and `validate-carplay-navigation` read `gm_carplay_screen_seen_session` at 0x5ABA68. That is past the 0x510000 map of `validate-phone-ui.py` even without the cloud code; this is carplay-ui's "unknown" crash.
- **Stale expectations:** `validate-keyboard-ui` expects 11 Settings targets but there are 12 (the "Files" tile came earlier). `validate-aero-ui` expects 24 icon DIBs from `gm_aero_icon`.
- **Maintenance:** `validate-maintenance` maps 1 MB, and the manager that embeds today's 1.1 MB GMarket.exe does not fit. At HEAD its payload was already older than the app. The manager was rebuilt here, which regenerated `maintenance/payload.h`.

Not tested:

- a real ESP32 or the Firebase backend;
- `ws2.dll` TCP in the emulator;
- Setup's driver registration on the ROM;
- wave capture/playback on the car;
- the Now playing mailbox (stub).
