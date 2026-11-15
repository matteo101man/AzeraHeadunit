# Authenticated audio session admission — November 15, 2026

The optional `audio-session.c` router now connects paired/encrypted CarPlay
SETUP and RECORD to the production UDP audio backend. It composes the existing
initial timing/event and screen router without changing their structures or
the control channel ABI. Screen plus one PCM audio stream can coexist, using
the same stream-ID reservation ledger.

Audio ports and keys prepare under the verified session. Only the final
encrypted SETUP reply byte commits UDP; authenticated RECORD must also commit
before packet processing begins. An already-recorded session starts a later
audio stream at that stream's final SETUP reply byte. Pre-RECORD datagrams are
discarded without consuming an authenticated packet nonce. Successful replies
return type, data/control ports and the original integer/string ID, encoded
against an independent Rust binary-plist oracle.

Audio-only teardown closes audio while preserving screen, timing/events,
RECORD and the shared nonce ledger. Screen teardown preserves active audio.
An empty streams array retires both stream children while retaining the
initial session. Full teardown/stop withdraws all children and start state.
Reusing a screen ID for audio, or an audio ID for screen, fails before transport
allocation. A failed second-port open rolls back the first port and burns its
reserved ID; retries require a fresh ID.

The router retains retryable socket cleanup outside an erased control channel,
while keys, PCM and send authority withdraw immediately. A changed network
generation never closes replacement slots. A pre-RECORD flush failure at final
reply commit rolls back the entire session, including RECORD state.

Fourteen ARM fault/lifecycle groups pass with a real independent phone-side
pair-verify handshake, control AEAD, RTSP and Rust reply oracles. A separate four
groups compose that negotiated-key session with actual lwIP UDP and complete
independently checksummed Ethernet packets. Bad checksums, foreign addresses,
replays and old-key packets cannot produce PCM after a fresh-ID setup. Timing
and audio ports release at full teardown while a separately reserved discovery
slot remains owned.

TCP/control byte delivery and peer metadata remain explicit fixture boundaries
in the UDP composition test. Its original IPv6 wrapper source is compiled with
only TCP exports renamed to isolate the fixture stubs; UDP and lwIP packet
processing are real ARM code. No UDP-call stub is used in that test.

The [independent audit and transcripts](carplay-audio-session/) replay 23
synthetic pair handshakes, verify both pair signatures, derive control keys,
decrypt 81 request/reply exchanges, check 20 audio setup replies and inspect
partial/final-byte commit traces. Two negotiated-key Ethernet captures are
independently decrypted and checksummed. Transcript private keys belong solely
to deterministic lab fixtures and are not real device credentials.

```powershell
python carplay-ce/tests/validate_audio_session.py
python carplay-ce/tests/validate_audio_session_wire.py
python carplay-ce/verify-audio-session.py
python carplay-ce/verify-audio-ip6.py
python carplay-ce/verify-audio-dma.py
```

The earlier [original-ROM network-to-waveOut proof](STATUS-carplay-audio-ip6.md)
and DMA negative-control audit remain passing. They are separate evidence:
the new authenticated session router has not yet been exercised together with
native CE waveOut in one run, or bound into the installed application. The
native combined session/playback and resident receiver integration are next.
Single-stream SETUPs remain the supported transaction unit; mixed/multiple
audio offers reject as a whole. Multi-stream mixing, jitter scheduling, RTCP
recovery, compressed codecs, native microphone capture, resource arbitration,
capability advertisement, MFi and real iPhone/car acceptance remain open.
Pairing/RECORD grant no factory audio or microphone permission, and the new
router does not enable shipping installation or factory takeover.
