# VAD voice-tag and recognized-number callbacks

`runtime/speech-vad.c` provides the factory 40-byte table: size, stable context,
load, release, save, number delivery and four zero reserved words. Its load
signature is `(context, void **data, uint32 *bytes, uint32 *valid)`. The factory
load reads context + 0x0c and sets valid to one when helper 0x42f64 returns zero,
including a missing file. Release frees its second argument. Save receives
five ARM arguments, with byte count on the stack; a nonzero reset uses `wbc`,
otherwise `abc`. It writes bytes, flushes and closes. The number callback
passes its second argument as the string payload of synchronous 0x8010,
wParam 4. These facts have 32 original ARM checks with fixture boundary calls.

The maintained owner borrows the initially loaded voice-tag asset, which must
remain alive until SDK close. Each SDK load gets a separate allocated copy.
Only the known outstanding pointer can be released, and it remains valid across
tag updates. One outstanding load is permitted; unexpected or duplicate
operations latch failure instead of releasing unknown memory.

Save copies reset/append data into a new image, bounded to 16 MiB, and invokes
an injected full-image private storage provider. Only a successful commit and
successful retirement of any previously owned image adopt the replacement.
Factory asset bytes are never modified or freed. Failed candidate images
remain recorded and are not retried. Unknown commit or release results retain
all uncertain ownership and prevent clearing. Known failed candidates may be
released after revocation and SDK close. Empty saves do nothing.

Number delivery strips the factory delimiters: space, comma, hyphen, underscore,
period, tab, LF and CR. It accepts ASCII digits, `*`, `#` and an initial `+`;
an empty number or solitary plus is refused. The scan is capped at 256 source
bytes and normalized numbers at 32 bytes plus terminator. This is stricter
than the factory's unbounded strtok/strcat handling. Caller text is never
modified. One copied number may await consumption; attempting to overwrite it
latches failure. A matching session is required to consume it. The phone
controller must recheck current authority and user intent before dialing.
This callback does not initiate a call.

Functional callbacks return one for refused operations; the original generally
returns zero even on file failures. Actual SDK error handling must be verified
before integration. All calls require owner-worker serialization; SDK callback
threading remains unverified. Revocation clears queued number text, rejects
further loads/saves/numbers, but permits SDK release of a known buffer. Keep the
table and owner alive until SDK close. Clearing requires revocation and no
borrowed allocation; rebind is refused even after clear. Reinitialize only
after the SDK releases every reference.

79 compiled ARM checks cover ABI, copying, append/reset, outstanding buffers,
successful revision retirement, allocation/commit/release faults, unknown
ownership, no replay, byte budgets, number normalization and length limits,
session mismatches and permanent retirement. The package validates original
binary, report, producer and runtime hashes. Real SDK invocation, recognition,
dial delivery, headunit power-loss durability and physical-car behavior remain
pending; no generic, VDE or CNC dialogue callback readiness is implied.

The CE provider `runtime/speech-vad-store-ce.c` now saves full tag images under
the private logical key `/vad/tags`, reusing the existing fixed
`SpeechStore-v1` root and record generation/checksum/budget rules. Include it
after `speech-store-ce.c` in the exclusive owner translation unit. This shares
the store owner with profile/cache callbacks and requires serialization. It
does not modify `myvoicetags.vtg` or other factory files.

Load a successful private revision into the initial assets before SDK creation
and pinning. Those allocations remain asset-owned until engine close; VAD only
borrows them. Only `GM_UNAVAILABLE` permits the factory fallback. Corruption or
uncertain IO must stop initialization. Failed loads may return caller-owned
allocations that must be accounted for. Do not treat error output as valid tag
bytes. This provider is not yet composed with the main engine/application.

The separate original-ROM CE probe passes 41 checks through the actual VAD
table, native LocalAlloc/LocalFree, versioned file writes, flushes, publication,
enumeration and rereads. It verifies append/reset/adoption, a borrowed buffer
across update, normalized number copying and wrong-session refusal, revocation,
fresh VAD owner reload, interrupted-stage skipping and corrupt-latest refusal.
Exact completion: `PASS VAD native store T41 S0 E0 K13`. K13 is the intentionally
corrupted record rejection; stage zero indicates all assertions completed.
The probe requires an emulator-only marker, absent DiskA/DiskA3, an exclusive
Voice_Handler mutex and no factory owners. It creates only disposable CE RAM
directories. The runner uses the native host lease and seals original ROM,
probe/source/producer bytes, completion and absence of private exceptions.
No tags or phone numbers come from user data; no call is initiated. The probe
executable is excluded from the development ZIP. Tests do not establish real
storage persistence through reboot, wear, power loss or SDK threading.
