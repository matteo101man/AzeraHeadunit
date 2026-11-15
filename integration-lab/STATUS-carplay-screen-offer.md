# Validated screen offer and paired key handoff — November 14, 2026

`bplist-view.c/.h` adds bounded, borrowed parsing for screen setup bodies.
`screen-offer.c/.h` validates a single main-screen offer, reserves its stream ID
and derives its screen key from the already verified control connection. These
are prerequisites for an RTSP SETUP handler; that dispatch/listener integration
is still pending, and the production endpoint continues to reject media setup.

The parser supports the reference bool, uint64, real/date, data, ASCII/UTF16,
array and dictionary representations. It bounds input to 65,536 bytes, objects
and total references to 1,024, and graph depth to 32 levels. It checks every
object, including unused ones. Cycles, object aliasing/overlap, duplicate keys,
malformed references/Unicode, truncated fields and invalid offset tables reject
the input. It rejects malformed text rather than using the reference's lossy
substitution. The scratch view is 42,008 bytes, lives outside the CE stack and
retains no input pointer after offer parsing or a denied preparation.

The current offer schema requires exactly one main-screen stream (type 110)
and an explicit `streamConnectionID`. It accepts printable ASCII or an exact
nonnegative numeric value; integer payload bits follow the reference's uint64
interpretation. Both eight-byte uint64 payloads and zero-extended sixteen-byte
encodings are supported. Integer IDs use canonical decimal text for the salt,
so numeric `71`, exact-real `71.0` and string `"71"` share one reservation.
For accepted real IDs above signed-64 range, conversion follows the reference
signed cast and clamps to `9223372036854775807`; integer IDs retain all uint64
bits. Numeric values outside the parser's uint64 range are rejected.
Missing IDs, fractional/oversized numbers, nonprintable strings, unsupported
stream kinds or multiple streams reject the entire offer. Audio and additional
stream negotiation remain separate unfinished work.

The 3,280-byte ID owner binds only to an active encrypted control channel after
the full M4 RTSP reply has committed and its cipher has claimed the keys. It
checks the channel epoch, pairing/cipher state and a fingerprint of the shared
secret before every preparation. It never copies the shared secret. Its 32
nonsecret ID reservations and secret fingerprint survive a local media stop and
rebegin for that same secret. The ledger must live for at least the control
owner's lifetime; it must not be recreated/reset on individual stream teardown.
A new verified secret begins a new namespace. An ID is reserved before the key
is returned and is never released on later setup failure; retry requires a new
ID. All errors clear the output offer/key and retire the borrowed parser view.

Validation passed:

- Ten ARM groups cover 15 independently encoded positive offers, Unicode/data/
  date extras, uint64 boundaries, numeric/string IDs, bad schemas, all fixture
  truncations, duplicate keys, cycles, malformed text/references, depth/object
  limits, 32-ID exhaustion, fresh/stale control bindings and 500 deterministic
  corruptions. These binding-state tests use explicit synthetic control state.
- The original-ROM native executable performs the actual control-channel
  M1-M4 cryptographic exchange with an independent Python phone fixture. Screen
  binding fails before verification, before M4 commit and with its last RTSP
  response byte still pending. It succeeds after the complete response commits.
- The actual paired control secret derives two distinct screen keys for IDs
  71 and 72. A string replay of ID 71 fails, and stopping/rebeginning the media
  ID owner still refuses ID 71. Retiring control denies subsequent ID 73 and
  clears key output.
- The ID-71 key decrypts six real 800x480 H.264 frames in the native CE receiver.
  Recovered bytes and codec config match the phone fixture. PC decoding yields
  exactly the source's 3,456,000 pixel bytes. No native DSP/display claim follows.
- Fifteen native control/key/media/cleanup observations, original-ROM imports,
  source/artifact hashes and private memory cleanup pass. No post-dispatch CE
  exception occurs. Independent verification checks the actual M2 accessory
  signature, M3 controller signature, both derived keys and every media tag.

Run `tests/validate_screen_offer.py`,
`tests/run_screen_offer_native.py --isolated-host` and `verify-screen-offer.py`.
Current small reports are in `carplay-screen-offer/`. Reference behavior comes
from the pinned LIVI [setup handler](https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/livi-cp/src/stack/setup.rs),
[stream ID conversion](https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/livi-cp/src/stack.rs)
and [plist decoder](https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/livi-cp/src/bplist.rs).

The native proof uses fixture identity/trust/entropy and file-driven control,
offer and media inputs, with a file sink. It does not receive a SETUP request
through an installed RTSP handler and does not combine this key owner with the
[existing TCP screen adapter](STATUS-carplay-screen-tcp.md). Next, the handler
must reserve/prepare an actual listener, commit its activation only after the
complete setup response is queued, and retire it with control/USB ownership.
Session timing/events, USB media integration, CE decoding/display, audio/input,
real accessory authentication and physical phone/car acceptance remain open.
