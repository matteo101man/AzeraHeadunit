# Pair verification owner — November 14

`carplay-ce/pair-verify.c/.h` now implement the pair-verify M1/M2/M3/M4 protocol
using the production TLV8 and pinned cryptography backends. The owner accepts
only an existing controller public key from a caller-supplied lookup and fresh
ephemeral entropy from a caller-supplied random source. It does not enroll a new
phone or supply an identity/pairing database yet.

Eight independent Python phone handshakes execute the production ARM code.
M2/M4 bytes, accessory signature, encrypted submessages, complete transcript and
both directional control keys match independently computed results. Read/write
keys stay unavailable until the exact M4 output token is committed as sent.
Pending output blocks further requests. Stale epochs/tokens cannot commit or
read current keys; counters never wrap. Restart replaces ephemeral state and
rejects the old M3. Ten-second idle/M3/M4 waits expire across clock wrap.

Another seven test groups cover malformed/out-of-order messages, forged tags
and signatures, unknown controllers, failed lookup, malformed authenticated
fields, partial entropy callback failure, restart, stale ownership and token
exhaustion. Terminal errors and stop erase keys, controller identity, scratch,
plaintext and transcript. Temporary signing and ephemeral private keys are
wiped. The 38,068-byte context must live outside a small CE thread stack.

Run `python carplay-ce/tests/validate_pair_verify.py`; current evidence is
`carplay-ce/build/pair-verify-tests/validation.json`. It pins the current source,
crypto archive and upstream protocol reference. Valid handshake bytes are tested
against an independent Python cryptography peer; this is not an execution of
the unchanged Rust pair-verify state machine.

The bounded adaptation deliberately rejects truncated TLV input and malformed
field sizes and clears state on failure. The caller must commit output only
after the full plaintext RTSP response is sent, then install the derived cipher
before consuming encrypted input. That RTSP delivery/upgrade boundary, actual
native USB pairing, persistent identity/controller storage, target entropy
integration, pair-setup SRP/enrollment and MFi mutual authentication remain open.
Only deterministic test identities and synchronous fixtures were used; no real
phone/car or normal application integration is claimed.

The subsequent control-cipher checkpoint adds one-time `claim_keys` after M4
commit and a CLAIMED state that refuses key re-export/restart. The pairing owner
erases its control-key copies while retaining transcript/shared material until
stop. See `STATUS-carplay-control-cipher.md` for current ARM and original-ROM
pair/cipher interoperability evidence. Actual TCP/USB upgrade remains open.
