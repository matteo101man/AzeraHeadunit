# Radio-owned volume and mute controls

`runtime/sound.c` and `.h` now implement the recovered volume/mute contracts.
The module is connected to the app's transport worker and a centered Sound
settings page. Normal deployment still starts with vehicle MIM transport
disabled. Only the marker-gated private app enables it in these emulator tests.

## Original behavior and bounded replacement

`analysis/radio-re/verify-original-sound.py` executes the original `LibSound.dll`
ARM instructions, with explicit send/logging import fixtures. It checks 1,110
cases against the actual ROM-era library:

- Basic status query: `D0 01 49`.
- Direct volume: `D0 03 A1 <value> 01`.
- Mute/audio-off: `D0 02 A2 00`; audio-on: `D0 02 A2 01`.
- Incremental volume status masks the byte with `3F`. It clears ordinary mute
  or audio-off state, preserving the special `99` AV-off state.
- Full status reads volume, mute and other sound fields from 12 payload bytes.

The original full-status parser at `00101D88` accepts shorter declared lengths
while still reading those backing fields. The analysis fixtures always provide
12 actual backing bytes; this demonstrates missing length validation without
causing an out-of-bounds native access. The replacement rejects short records
before reading fields and leaves its state unchanged on malformed input.

The standalone module limits volume requests to 0..63 and mute requests to a
boolean. It requires an explicit transport epoch, exclusive owner grant and
valid boot/status initialization contracts. Standalone ARM tests supply these
as fixtures. The integrated worker derives them from its current state and
requires radio authority, an exclusive radio grant, inactive voice routing and
no observed reverse. This is limited ownership policy; it does not establish
complete camera/call/audio arbitration or physical amplifier authority.

## Request and observation rules

Only one write/request can be outstanding. A successful full write produces
SUBMITTED, not confirmation. A later observation must update the relevant field
and match the requested value before the result becomes OBSERVED. An unrelated
mute status therefore cannot finish a volume request. Responses have no request
ID, so even a matching observation is not labeled CONFIRMED.

Short or failed writes revoke capability and do not retry. A submitted request
that has no matching observation after 2,000 ms becomes UNKNOWN. Read-only basic
queries can recover current state after that timeout, but do not retroactively
declare the earlier operation successful. New commands require explicit callers.

Volume and mute observations expire after 3,000 ms, inclusive at the boundary.
Status queries are paced at 1,000 ms. Initial acquisition and reacquisition have
a 5,000-ms window before revocation. These are local bounded policies, not
recovered factory timing. Revocation cancels unsent work, marks submitted work
unknown, invalidates observations and prevents late packets restoring authority.

`validate-sound.py` executes the maintained module as ARM code and passes 1,261
checks, including every allowed volume encoding compared with original ARM
vectors, mute codes, scalar parser comparisons, truncated/malformed records,
overlap, stale completion, timeout recovery, failure and freshness boundaries.
`integration-lab/verify-sound-foundation.py` pins both proofs and their sources.

## Worker and touchscreen evidence

The worker owns scheduling and state changes. Hardware writes occur outside
the runtime lock; the UI only reads cached state or queues typed requests.
Opening Sound copies the fresh observed volume into a local draft. Lower and
Higher edit that draft; Apply sends it, and Back discards it. Controls are
centered within 800x480, with 60-pixel primary buttons and a separate footer.
Expired or revoked observations disable mutations and hide stale volume.
Refresh requests a status read; it never reapplies volume or mute.

Six actual ARM UI groups check draft/cancel behavior, typed requests, overlap,
freshness, radio/voice/reverse guards and read-only refresh. The original CE ROM
executes the private app against a synthetic amplifier UART peer. Its exact
four mutations are volume 18, mute, unmute and volume 19. Local editing,
Cancel, refresh and authority loss add no mutations. Suppressing peer replies
leaves volume 19's outcome UNKNOWN without retry; a later refresh shows current
volume 19 while retaining the unknown prior outcome. Closing joins the worker.

`integration-lab/verify-sound-controls.py` checks current app/source hashes,
the ARM UI and foundation proofs, original-ROM packets and captured screens.

## Remaining work

Physical amplifier/audio acceptance is still separate. Full audio arbitration,
EQ/tone, balance/fader, ASL, fitted amp options, call audio and independent media
playback remain unfinished. These controls do not mark the Sound feature
group or complete factory replacement ready.
