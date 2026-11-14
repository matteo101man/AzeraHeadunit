# Encrypted control records — November 14

`carplay-ce/control-cipher.c/.h` now implement the owned encrypted record layer
used by the pinned LIVI control channel: a two-byte little-endian length used as
authenticated additional data, ciphertext plus a 16-byte tag, and a 12-byte nonce
containing four zero bytes followed by a little-endian 64-bit direction counter.
Outgoing records are at most 16 KiB; incoming records support the reference
decoder's complete unsigned 16-bit payload range, including 65,535 bytes.

The heap-free owner retains one authenticated plaintext record and one outbound
record independently. Partial input reports its exact consumed prefix and stops
at one record; the caller keeps any pipelined suffix. Empty records remain valid
ready records. Plaintext is not exposed before authentication. Output is retained
under partial writes/backpressure and can only advance with its exact epoch and
record token. A rejected size does not consume a nonce. The last 64-bit nonce is
usable once, with no wrap; completion-token exhaustion is terminal. Stale epochs
and tokens cannot mutate a replacement record.

Partial encrypted input expires after eight seconds; authenticated but unconsumed
plaintext and unsent output expire after ten seconds. Clock wrap is handled.
EOF rejects a truncated header/body/tag, allows an authenticated record to drain
and permits an outbound half-close response. Authentication/timeout/limit errors
and stop erase all keys and wire/plaintext/output buffers, preserving only the
monotonic completion-token counter. The 147,640-byte context must be allocated
once outside a small CE stack; no per-frame allocation is used. Borrowed views
expire on consume/advance/retirement; caller-provided data and out-parameter
storage must remain separate from this context.

`cp_cipher_from_pair` requires the pair-verification owner's matching M4 sent
commit. The new `cp_pair_verify_claim_keys` transfers control keys once, erases
the pairing owner's copies, and enters CLAIMED state. Even after cipher stop or
failure, the same handshake cannot initialize a new cipher with reset nonces.
The pairing transcript/shared secret remain for later mutual-authentication
proofs and are erased on stop. The lower-level raw-key begin API requires fresh
connection keys; it does not authenticate a peer or enforce caller key freshness.

## Evidence

Fourteen production ARM groups pass against an independent Python
ChaCha20-Poly1305/Ed25519/X25519/HKDF peer. They cover 40 exact outbound and 33
fragmented inbound records, empty/max lengths, pipelines, partial writes,
backpressure, stale ownership, forged bodies/tags/lengths, replay/reordering,
EOF, exact deadlines, high-word counter byte order/carry, nonce/token exhaustion,
and erasure. A real independent pair-verification handshake then hands off keys
and exchanges encrypted RTSP-shaped bytes. This is actual protocol execution,
with explicit deterministic entropy/controller-lookup fixtures. It is not an
execution of the unchanged Rust control-cipher implementation.

Original-ROM native run:
`analysis/prototypes/usb-startup/control-cipher-1794679318134809300`.
Native proof SHA256:
`116b724652ab92ad863bc10b69b794bdff48b625a5b5285bf694addb16e10e19`.

CE executes pair verification, refuses early key handoff, commits M4, then uses
the derived directional keys to authenticate four fragmented/pipelined input
records containing 81,951 plaintext bytes. It emits eight records totaling
82,095 encrypted bytes, including an empty record and a 65,535-byte input split
into outbound chunks. All M2/M4 and encrypted output bytes match the independent
PC reference exactly. There are 323 partial output acknowledgements. The native
probe verifies secret erasure and refuses a second handoff after cipher stop.
All imports exist in the original ROM; no post-dispatch CE exception occurs.
The original ROM is unchanged, with no private ROM patch used in this CPU probe.

```
python carplay-ce/tests/validate_pair_verify.py
python carplay-ce/tests/validate_control_cipher.py
python carplay-ce/tests/run_control_cipher_native.py --isolated-host
python carplay-ce/verify-control-cipher.py
```

The strict checkpoint validates current source/archive/ARM hashes, raw native
records, independently generated expected files and actual captured bytes,
original-ROM identity, erasure and explicit unfinished scope. Summaries copied
to this directory preserve the checkpoint in Git; local generated artifacts
remain under `carplay-ce/build/control-cipher-tests`.

## Required integration

This native proof exchanges binary fixtures through files. It does not carry
encrypted control over TCP or USB and establishes no physical CarPlay session.
The existing unpaired RTSP USB proof is unchanged. Its parser must not consume
prefetched ciphertext after M3 as plaintext: retain the unread raw suffix, send
the complete plaintext M4 RTSP response, then commit pairing and enable this
cipher before consuming that suffix. Body-only output commit in this CPU test
does not prove that network boundary.

Next: the RTSP connection upgrade and generation/partial-write lifecycle;
persistent identity/controller records and target entropy; pair-setup SRP/
enrollment and mutual authentication; stream SETUP, video/audio/touch; normal
application integration and physical phone/car acceptance. PC access, Android,
ESP32 Wi-Fi, SSD/Bluetooth and interface work remain part of the overall goal.

The next checkpoint, `STATUS-carplay-control-channel.md`, now proves the full
RTSP M4 boundary and encrypted control over three native emulated USB epochs.
The CPU/file evidence above remains scoped as recorded; the subsequent channel
proof supersedes its missing TCP/USB integration.
