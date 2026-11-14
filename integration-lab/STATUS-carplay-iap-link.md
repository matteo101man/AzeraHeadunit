# Bounded iAP2 link layer on native CE

`carplay-ce/iap-link.c/.h` port the pinned LIVI iAP2 link engine to bounded C for
the actual CE ARM target. The current ARM/reference and native CE verifiers
pass. Native run:
`analysis/prototypes/usb-startup/carplay-iap-1794654754085531700`.
Current hash-pinned evidence: `carplay-ce/build/iap-tests/checkpoint.json`.

The unchanged reference is
`analysis/carplay-research/livi/native/crates/iap2-link/src/lib.rs`, from LIVI
commit `dc1a302909f754c86be7c3e56bf36871f6aa382b`. Its hash is checked against
the previously fetched upstream manifest before compiling the oracle/peer.

## Implemented behavior

The engine implements iAP2 detection markers, SYN/LSP negotiation, header and
payload checksums, cumulative ACK, EAK requests, retained unacknowledged sends,
ordered delivery, duplicate suppression, sequence wrap, retransmission limits,
ACK/detection/negotiation timers and reset/EOF retirement. Session payloads
remain owned wire data; EA retains its two-byte stream ID for the higher layer.

The default profile advertises control session10/version1, external accessory
session11/version1 and file-transfer session12/version2, matching the reference.
The generic event API also reports other wire session IDs for higher-layer
validation; a payload event is not proof that its application message is valid.
Negotiated maximum packet size and retry/ACK parameters govern sends. Oversized
payloads fail explicitly so the control layer can segment them; no bytes are
silently truncated. Session-message framing and permission/authentication rules
belong in that next layer.

There are no dynamic allocations, OS imports or borrowed input/output spans.
The fixed context is 168,492 bytes: at most eight unacknowledged packets, eight
receive-reorder slots, sixteen output frames and eight application events.
The maximum wire frame is4096 bytes, leaving4086 payload bytes. Full queues
apply explicit backpressure, retaining a complete received frame when output
space is unavailable. A slow application holds the next receive window until
events drain. Callers serialize all access and retain unconsumed input bytes.

The owner supplies monotonic uint32 milliseconds and a device epoch. Timeouts
work across tick wrap; mismatched epochs cannot mutate the link. Partial frames
expire after eight seconds. Terminal reset/EOF/retry failure discards queued
output and events. The transport owner still must retire already-pulled USB IO
before resetting storage or starting a new device epoch.

## Hardening relative to the reference

The C port deliberately tightens several behaviors instead of reproducing
unbounded or ambiguous cases:

- The outgoing window admits exactly its negotiated capacity. Full sends return
  WAIT rather than joining an unbounded application queue.
- ACKs cannot establish a link before valid SYN parameters, acknowledge an
  unsent sequence or free packets outside the outstanding window.
- Repeated out-of-order packets are stored once and cannot deliver twice.
- Malformed lengths, checksum errors, duplicate session IDs and invalid LSP
  fields cannot overrun buffers or change accepted ACK state.
- An identical retransmitted SYN is acknowledged after normal state, recovering
  a lost final handshake ACK without renegotiating or resetting session data.
- EAK retransmissions rearm their timeout; terminal output cannot be replayed
  into a subsequent epoch. Reinitialization safely copies a saved configuration
  even when it resides inside the retired context.

These changes have independent negative/boundary tests. Valid common wire/event
traces match the unchanged Rust engine; tests do not claim byte-for-byte
equivalence for the deliberately hardened cases.

## Evidence and reproduction

The ARM suite compares1570 actions and768 valid payload exchanges with the
compiled reference, across three session types, multiple sequence wraps,
reordered delivery, cumulative/delayed ACK, EAK and retry exhaustion. Nine case
groups also cover600 single-bit corruptions, output/event saturation, zero-retry
peers, packet limits, partial-input expiry, stale epochs and terminal cleanup.

The native probe runs the production C implementation in the unchanged original
CE ROM against an executable built directly from the pinned Rust source.
The peer deliberately drops the final handshake ACK and first data packet and
fragments its replies into1/2/7/19/64/257-byte chunks. CE recovers both losses,
delivers ten exact echoes totaling7414 bytes (six control, three EA, one file
payload), reports one data retry and a repeated SYN, and preserves context
guards. There are no post-dispatch exceptions or unreleased protocol packets.

```
python carplay-ce/tests/build_iap_peer.py
python carplay-ce/tests/validate_iap_link.py
python carplay-ce/tests/run_iap_native.py
python carplay-ce/verify-iap.py
```

The native test transport is an explicit local byte-file bridge. It is not the
USB controller, a physical iPhone, accessory authentication or a CarPlay session.
The independent USB IPv6 proof remains in `STATUS-carplay-usb-ipv6.md`.

## Next integration boundary

Connect this engine to the owned vendor-interface USB bulk transport and test
it through the original USBD/HCD path, including fragmentation, retries and
reset. Then port the control-session message layer, accessory identification,
valid authentication provider and CarPlay session setup. Media decoding,
audio/microphone/touch routing and the enclosing production USB/detach owner
remain open. No normal headunit app integration or physical installation has
occurred.

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI).
This port is GPL-3.0-or-later; retain `carplay-ce/LICENSE` and `NOTICE`.
