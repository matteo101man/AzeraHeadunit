# Audio SETUP admission — November 15, 2026

The new `audio-offer.c` parses a single CarPlay audio stream offer and reserves
its keys against the same ledger used by screen setup. Screen and audio both
use `DataStream-Salt<ID>` and the same output-key HKDF label. Independent
ledgers could therefore permit a key/nonce restart across stream types. The new
API requires the actual screen ledger and tests both directions of reuse.

Stream types 100, 101 and 102 accept exact implemented PCM16 formats: 16k, 24k,
44.1k and 48k mono/stereo. Format combinations, unknown rates, AAC and Opus
reject until their actual backends exist. There is no implicit 44.1k fallback.
The format table is checked by executing the original Rust `pcm_format`
function from the pinned LIVI commit
`64a05b68358db52ed887169143afd5944fd6f1f7`.

Printable string or uint64 IDs retain their response identity and canonical
HKDF salt. Numeric `71` and string `"71"` reserve the same key. Both direction
keys match independent Python HKDF. All 32 reservations survive stream stop,
later allocation failure and same-secret rebind. Only a fresh verified secret
starts a new namespace. Secret replacement, closed control input, wrong cipher
epoch and incomplete pairing retire the old binding without yielding keys.

The offer retains media/call/speech/alert routing labels, requested latency,
optional main-stream phone microphone destination and optional packet frame
count. Supplied frames must fit the existing 50ms/8192-byte PCM owner; missing
frames remain unspecified. These values grant no factory output or microphone
access. A transport adapter must also enforce its UDP payload capacity.

Eleven compiled ARM test groups pass, including 24 type/format combinations,
every truncated fixture, duplicate dictionary keys, invalid-offer output/key
erasure, shared screen/audio ID reuse, reservation exhaustion and 400 mutated
plists. The [report and manifest](carplay-audio-offer/) pin sources and the ARM
test executable. Existing DMA and original-clock audits remain passing.

```powershell
python carplay-ce/tests/fetch_audio_setup_reference.py
python carplay-ce/tests/validate_audio_offer.py
python carplay-ce/verify-audio-dma.py
```

This is a required admission component, not a completed RTSP audio backend. It
is not yet bound to the composite session router. Multi-stream transactions,
UDP data/control ownership, negotiated RECORD/teardown lifecycle, codec and
playout scheduling, factory audio routing and native microphone capture remain
open. The production IPv6 backend currently has four UDP slots and a 1452-byte
payload limit; the next transport work must account for timing/discovery plus
audio data/control slots and reject oversized negotiated packets. Installed
capabilities remain screen-only. No real phone, car or MFi acceptance was tested.

Primary reference: [LIVI stack.rs](https://github.com/f-io/LIVI/blob/64a05b68358db52ed887169143afd5944fd6f1f7/native/crates/livi-cp/src/stack.rs)
and [setup.rs](https://github.com/f-io/LIVI/blob/64a05b68358db52ed887169143afd5944fd6f1f7/native/crates/livi-cp/src/stack/setup.rs).
