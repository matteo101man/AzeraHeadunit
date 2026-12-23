# G Market cloud API (contract between car, ESP32 gateway and Firebase)

Car (G Market on WinCE) → plain HTTP/1.0 → ESP32 gateway `http://10.77.0.1:8080/<path>`
→ HTTPS → Firebase Cloud Function `api` (`https://<region>-<project>.cloudfunctions.net/api/<path>`).

The car never does TLS. The ESP32 adds nothing except forwarding; the car sends its own key.

## Authentication
- Every request carries header `X-Car-Key: <64 hex chars>`.
  - The key is generated once by G Market and stored in `\DiskA3\GMarket\car-key.txt`.
  - It is registered in Firestore `cars/{sha256(key)}` with `{name, enabled:true}`.
  - Unknown or disabled key → `401`.
- Secrets (the OpenAI key) live only in Firebase Secret Manager (`OPENAI_API_KEY`). They never appear in this repo, on the car or on the ESP32.

## Responses
- Binary bodies are raw bytes (`Content-Type: application/octet-stream`).
- Text bodies are UTF-8. "kv" bodies are `key=value` lines (CRLF or LF) so the car needs no JSON parser.
- Errors: HTTP status plus kv `error=<code>` and `retry_after=<seconds>` (on 429).

## Limits (checks and balances)
| Layer | Limit |
|---|---|
| Function | `maxInstances: 2`, timeout 60 s (voice 90 s), memory 512 MiB |
| Per car, per endpoint (Firestore counters, 1-minute and 1-day windows) | ping/time 30/min; weather 10/h; lyrics 60/h; art 60/h; radio (list, countries, stations) 600/h; update 20/day; logs 20/day, max 5 MB each; music manifest 30/h; fetch 300/h; voice 6/min and **40/day**; chat 6/min and **80/day** |
| OpenAI (global per day, Firestore `budget/{yyyy-mm-dd}`) | voice ≤ 40 calls; translation ≤ 100 calls; audio ≤ 8 s (256 KB PCM); answer `max_tokens` 80, ≤ 158 characters (text only, no TTS). Over budget → 429 `error=budget` |
| Upstream fetches | 10 s timeout, max 3 MB, no redirects to non-https |
| Caches | lyrics/translations forever (`lyrics/{hash}`); art 30 days; weather 15 min per city; geo-IP 1 day |
| ESP32 gateway | one request at a time (`503 busy` otherwise); forwards only to the api host, plus plain-HTTP radio URLs listed by `/radio`; 120 s per request cap |
| G Market | weather ≥ 15 min; update check ≥ 6 h; time ≥ 1 h; lyrics once per song; voice button disabled while a request runs; exponential backoff (30 s → 30 min) after any error or 429 |
| Billing | Firebase budget alert at $5/month; user sets an OpenAI project monthly limit |

## Endpoints
| Method / path | Request | Response |
|---|---|---|
| `GET /ping` | – | kv `ok=1`, `version=<api version>` |
| `GET /time` | – | kv `utc=<unix seconds>`, `tz_offset_min=<minutes>`, `tz=<IANA name>` (from geo-IP of caller) |
| `GET /weather` | – | kv `city=`, `temp_f=`, `temp_c=`, `code=<WMO code>`, `text=<short words>`, `hi_f=`, `lo_f=`, `rain_pct=`, `updated=<unix>` |
| `GET /lyrics?artist=&title=&duration=<s>` | – | text LRC (UTF-8 BOM). Lines `[mm:ss.xx]text {English}`, English only when the song isn't English. `404` when none found |
| `GET /art?artist=&title=&size=96` | – | binary RGB565 little-endian, size×size pixels, with header kv line `w=96 h=96` first ending `\n` |
| `GET /radio` | – | kv repeated: `station=<name>\|<http url>\|<genre>` |
| `GET /update/latest` | – | kv `version=`, `size=`, `sha256=`, `path=update/file` |
| `GET /update/file` | – | the `.azup` bytes (latest) |
| `POST /logs?name=<file>` | body = file bytes (≤ 5 MB) | kv `ok=1` |
| `GET /music/manifest` | – | kv repeated `file=<ascii name>\|<size>\|<sha256>` |
| `GET /music/file?name=` | – | file bytes |
| `GET /radio/countries` | – | kv repeated `country=<CC>\|<name>\|<station count>\|<lat>\|<lon>` (Radio Browser; lat/lon = 999 when no station is located; the car uses its own map outline) |
| `GET /radio/stations?country=CC` | – | kv repeated `station=<name>\|<http url>\|<genre>\|<lat>\|<lon>\|<id>`, up to 40, MP3/AAC over plain http only, most listened first (lat/lon 999 = unknown) |
| `GET /radio/stations?country=CC&offset=N&limit=L` | – | 2.0.17 paging: `total=<n>` (up to 100), `offset=<N>`, then up to L (1–20) `station=` lines from N |
| `POST /chat?rate=16000&conv=<8-32 hex>&context=` | body = 16-bit mono PCM (0.5-15 s) | lines `heard=<transcript>`, `text=<answer, ≤ 600 chars>`, then zero or more actions: `play=<station name>\|<http url>` and `download=music\|<ASCII file name>\|<size>\|<sha256>\|<fetch id>` (the car saves it to `\DiskB\Music`) and `sync=1` (the car runs its music sync) |
| `GET /fetch/file?id=<20 hex>` | – | a file the assistant prepared (ranges, like `/update/file`) |
| `POST /voice?rate=16000` | body = 16-bit mono PCM (≤ 8 s) | `text=<answer>\n` only (≤ 158 characters, about 25 words). The car shows it as a large toast; no speech audio |

## Formats the car already understands
- LRC with `{translation}` → `usb-sky-menu/source-replacement/ui/usb-music.c`.
- `.azup` signed bundle → `install/update.h`; the car drops it in `\DiskA3\GMarketInbox` (`.part`, then rename).

## Now playing (USB)
The ESP32 subscribes to Apple Media Service on the bonded iPhone link (Track: Artist, Title, Duration; Player: PlaybackInfo) and keeps one mailbox. It works for any app playing on the phone. G Market reads it with an endpoint-zero vendor/device IN request; nothing goes over the network. Use the result for `/lyrics` and `/art` (`artist`, `title`, `duration` = `duration_ms/1000`).

- Request `0x4b`, IN, `wIndex = 0`. Since 2.0.8 the car reads it as three 64-byte chunks: `wValue = 1, 2, 3`, `wLength = 64` each, in order. Chunk 1 takes the snapshot that chunks 2 and 3 slice. A 192-byte multi-packet control read stalled after its first packet and hung the car's USB stack. The old single read (`wValue = 0`, `wLength = 192`) is still accepted. Any other length or direction stalls, and firmware without this service stalls too. The same chunking (`wValue` = chunk + 1) applies to the 256-byte network frames (0x49 PUT, 0x4a PEEK) and the 112-byte Wi-Fi command (0x45).
- Integers are little endian. CRC32 is the bridge's IEEE CRC (same as zlib `crc32`) over bytes 0..187.
- Text is UTF-8, never cut inside a character, zero padded, with no terminator. Control bytes are replaced by spaces.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 4 | `AZNP` |
| 4 | 1 | Version 1 |
| 5 | 1 | Flags: subscribed=1, track=2, player=4, title cut=8, artist cut=16 |
| 6 | 1 | Playback state: paused=0, playing=1, rewinding=2, fast-forwarding=3, unknown=255 (always 255 without the player flag) |
| 7 | 1 | Reserved, 0 |
| 8 | 4 | Generation (uint32); changes on every accepted update and on disconnect |
| 12 | 4 | Duration ms (uint32); 0 = unknown |
| 16 | 4 | Elapsed ms when sampled (uint32); 0 without player |
| 20 | 4 | Playback rate × 1000 (int32), e.g. 1000 normal, 0 paused, −1000 rewinding |
| 24 | 4 | Sample age ms (uint32, saturating): position now = elapsed + age × rate / 1000 |
| 28 | 1 | Title length 0..80 |
| 29 | 1 | Artist length 0..76 |
| 30 | 2 | Reserved, 0 |
| 32 | 80 | Title |
| 112 | 76 | Artist |
| 188 | 4 | CRC32 |

Rules for G Market:
- Reject a bad magic, version or CRC, and retry later.
- A changed generation means "re-read"; do not request lyrics/art again unless artist, title or duration changed (lyrics once per song).
- Flags 0 means no iPhone link or AMS not available (the mailbox is cleared on disconnect).
- The ESP32 does one AMS discovery per secure link, with no retries or polling. Reconnecting the phone tries again.
- Poll at most once per second.
