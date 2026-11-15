# Authenticated audio ownership — November 15, 2026

The receiver now has a main-audio ownership parser and a separate local output
authority gate. Both authenticated phone ownership and a nonzero local factory
lease are required before a playback token exists. A paired phone, RECORD,
permanent ownership metadata or a successful command acknowledgment supplies
neither local authority nor permission to open the microphone.

The public schema maps main audio to resource 2 and current phone ownership to
entity 1. This follows the pinned [CarDeck phone implementation](https://github.com/shaonialife/CarDeck/blob/503ed3730d5a9365272294b79306cea5fcce115b/app/src/main/java/io/github/shaonialife/cardeck/airplay/AirPlayClient.kt).
It is an open-source protocol model, not captured acceptance from this car or a
real iPhone. The exact source and MIT license hashes are pinned in the new
reference manifest, without changing earlier reference caches.

`media-resources.c` stages screen and audio snapshots together before applying
either. A malformed screen entry cannot partially grant audio, and a malformed
audio entry cannot partially grant the screen. Duplicate current snapshots and
permanent/screen-only changes preserve the current audio token. Unknown audio
ownership is unavailable. Pairing, cipher, event epoch and generation checks
withdraw local ownership when the authenticated channel is lost.

`audio-resource-gate.c` exposes a stable output-lease address to the existing
playback coordinator. It issues monotonic tokens only while both authorities
remain valid, revokes them on loss, and rotates them if the local factory
generation changes. Stop/rebind retains the token ledger; exhaustion fails
closed. It changes no factory device or phone resource itself. The serialized
worker order is event service, resource gate, playback coordinator, then gated
control transport.

Ten ARM groups pass under the actual paired-event AEAD/service, independent
phone crypto and Rust replies. They cover both-resource atomicity, unrelated
notifications, successful ACKs granting nothing, missing/replaced factory
authority, token reuse/exhaustion, malformed input, authentication loss and
replacement generations. The existing resource backend remains untouched.

The combined original-ROM run now accepts and replies to two actual encrypted
`modesChanged` notifications through the production event service. The first
names phone screen/audio ownership while the local factory lease is zero:
output stays disabled and waveOut remains unopened. Supplying the independent
local grant then permits three warmed PCM streams and 36 negotiated packets.

The second notification leaves the phone owning the screen but returns main
audio to the accessory. The local factory grant remains unchanged. The derived
output token withdraws, and the production coordinator retires the stream and
four queued native buffers. Screen ownership and authenticated RECORD remain
valid. Normal stream/full-session teardown then releases all wave and UDP
ownership. All original-renderer/DMA comparisons pass in that same run.

The [audit and saved synthetic artifacts](carplay-audio-resource/) independently
verify pairing/session keys, both encrypted event requests and exact replies,
the main screen/audio fields, negotiated PCM packets and native cleanup. The
prior three-cycle screen/USB regression remains separately verified; it does
not imply that this new audio policy is installed in the resident USB worker.

```powershell
python carplay-ce/tests/fetch_audio_resource_reference.py
python carplay-ce/tests/validate_audio_resource.py
python carplay-ce/tests/build_audio_resource_native_support.py
python carplay-ce/tests/run_audio_resource_native.py --isolated-host
python carplay-ce/verify-audio-resource.py
```

TCP/phone queues and the local factory grant are explicit test fixtures.
Pairing, event decryption/service, ownership parsing, UDP, playback coordination,
waveOut and the original CE driver are actual production/native code. Resource
requests, factory acquisition and resident-worker wiring remain open. Installed
capabilities stay screen-only; physical iPhone/MFi/car acceptance, mixing,
jitter/RTCP, compressed codecs and native microphone capture remain unfinished.
No factory takeover or shipping installation was enabled.
