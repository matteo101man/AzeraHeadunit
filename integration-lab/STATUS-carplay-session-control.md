# Wired session readiness port — November 14

Recovered the missing LIVI session-flow source at the existing pinned commit
`dc1a302909f754c86be7c3e56bf36871f6aa382b`. The separate
`analysis/carplay-research/session-reference/manifest.json` records 41 files,
403,647 bytes, original URLs and hashes. Fetching these files did not change
the previous reference archive or invalidate its proofs. Reproduction:
`python carplay-ce/tests/fetch_session_reference.py`.

In `livi-helper-stack/src/ident.rs`, SENT includes 0x4301 and RECEIVED includes
0x4300, 0x4E0D and 0x4E0E. `bringup.rs::run_accessory` performs identification
and authentication, then handles a phone availability offer by sending a
start request. `carplay_start_session` includes the receiver's address, port,
device identifier, public key and source version; optional theme metadata and
mutual authentication are separate fields. It requires a USB network address
for wired operation. This resolves the earlier message-direction uncertainty.

`carplay-ce/session-control.c/.h` now implement the bounded serialized-owner
readiness/output state around the existing production authentication control:

- Wait for this epoch's accepted identification and completed authentication.
- Accept a wired availability offer, retaining readiness while the owner waits
  for its actual USB-network listener. Wireless-only offers do not start wired
  operation. Unexpected incoming start requests are rejected.
- Prepare one owned start frame from a listener-generation-scoped endpoint,
  with IP, TCP port, device id, public key and source version. Strings are copied
  into the frame. Empty public key is permitted by the reference wire schema;
  it does not establish trust. No identity or source version is fabricated.
- Peek output without consuming it; capacity failure preserves the pending
  frame. Once peeked, output is leased until the exact epoch/token/generation
  commits reliable-queue acceptance. Repeated peek retains the token.
- Do not automatically replay a committed start or a duplicate offer. An
  unavailable offer cancels an unleased start; after leasing it requires
  terminal retirement because bytes may already have escaped.
- Auth failure/regression, replaced auth epoch and explicit stop clear output
  and borrowed references. Token sequence survives reinit and exhaustion is
  terminal rather than wrapping. Endpoint/link loss requires owner stop.

This policy is stricter than the reference: a positive explicit wired offer is
required, and starts are not automatically retried. It does not claim that
queue acceptance establishes a projection session. The owner must still bind
and validate the actual address/listener; this module has no OS handles.
Owner calls are serialized, borrowed auth storage must outlive stop, and a new
device uses a new epoch.

`python carplay-ce/tests/validate_session_control.py` passes 14 ARMv4T groups
(mask 16383). It runs actual production identification/certificate/challenge
control with explicitly synthetic credential bytes, followed by session state
tests covering readiness, output/backpressure, token/generation checks,
duplicate offers, revocation before/after lease, old epoch, auth failure and
regression, stop erasure, invalid endpoints/strings and token exhaustion.
The report pins all C sources, ARM executable and the separate reference
manifest, and verifies every file in that manifest. The existing wire codec
also passes 326 reference comparisons and 279 malformed-frame rejections.

Still required: route messages/output through `csm-iap` with shared output
arbitration and retirement, bind the actual USB-network listener, extend the
native Rust-peer/CE proof, and enable only implemented identification message
capabilities. No existing receiver, ROM, app binary, fixture capability flags
or native proof was changed. Subscriptions/power reporting, mutual auth/theme
metadata, RTSP/media, real credentials/phone and normal-app integration remain
unfinished. The test is an ARM state-flow proof, not a native session proof.

Primary reference:
https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/livi-helper-stack/src/bringup.rs
