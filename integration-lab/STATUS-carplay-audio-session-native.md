# Combined native audio session — November 15, 2026

One original-ROM run now combines actual production pair verification,
encrypted RTSP audio negotiation, shared stream-ID reservation, IPv6/UDP,
PCM conversion, the native CE waveOut driver and read-only DMA verification.
This joins the earlier separate [session admission](STATUS-carplay-audio-session.md)
and [native UDP/playback](STATUS-carplay-audio-ip6.md) proofs.

The synthetic phone completes ten control exchanges: pair M1/M3, initial
SETUP, RECORD, three PCM stream SETUPs, two audio-only teardowns and one full
session teardown. Six native checks verify that pairing, initial setup,
RECORD and each audio SETUP remain uncommitted after all but the final reply
byte is queued. The exact final byte then commits the corresponding state.
Every actual native reply matches an independently generated Rust RTSP/plist
and Python cryptographic phone response.

Audio keys are derived inside CE from its verified shared secret and fresh
stream IDs 800, 801 and 802. The guest does not load fixture audio keys. The
host-side keys retained with the evidence are independently derived synthetic
oracle material only. Thirty-six Ethernet packets deliver 20,736 signed
samples across 16k mono, 44.1k stereo and 48k stereo. The original driver
resamples them through its native path and produces 32 normal wave callbacks.
All 39 captured DMA reads match fresh original-driver renders, including
nonzero audio in both halves.

Two rounds drain normally. The final round revokes the explicit output grant
with four buffers queued, resets/unprepares/closes the real native driver,
then tears down the session. Keys and application wave handles retire. The
test reopens all released timing/audio UDP slots and verifies that the
independently reserved discovery slot remains owned. The shared ledger retains
three reservations through teardown. Production 250ms plaintext freshness,
500ms callback and 1500ms startup limits remain unchanged.

The TCP peer/listener metadata and control byte delivery remain explicit local
fixture boundaries. Native replies are copied to an owned output file before
the control channel is told those bytes have been queued. The real production
IPv6 wrapper source is privately compiled with only TCP export names changed,
letting fixture TCP callbacks coexist with actual lwIP UDP. No physical USB,
TCP phone peer or iOS emulator is involved in this particular test. It does
not establish a physical iPhone/MFi or audible speaker connection.

The [independent audit and saved artifacts](carplay-audio-session-native/)
verify pair signatures and shared-secret derivation, every encrypted request
and actual native reply, all negotiated stream IDs/formats, every Ethernet
checksum and PCM sample, source/host/ROM hashes, native cleanup counters and
every renderer/DMA snapshot. The prior ARM lifecycle and native DMA
negative-control audits remain passing. All credentials in the fixture files
are synthetic lab credentials.

```powershell
python carplay-ce/tests/build_audio_session_native_support.py
python carplay-ce/tests/run_audio_session_native.py --isolated-host
python carplay-ce/verify-audio-session-native.py
python carplay-ce/verify-audio-session.py
python carplay-ce/verify-audio-ip6.py
python carplay-ce/verify-audio-dma.py
```

Existing emulator hosts, original ROM and installed application stay unchanged;
the test uses the existing private DMA host on D:. Resident receiver integration
with its actual control transport and playback/resource coordinator is next.
The installed app still advertises screen-only capabilities. Device warmup
must be coordinated with session admission before a real phone can start
sending; this local fixture supplies packets only after warmup. Multi-stream
mixing, jitter/RTCP recovery, compressed codecs, native microphone capture,
factory arbitration and real phone/car acceptance remain unfinished. No
factory takeover or shipping installation was enabled.
