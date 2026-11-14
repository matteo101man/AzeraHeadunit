# Standard CarPlay enrollment exchange and durable trust

Later integration: [the enrollment channel checkpoint](STATUS-carplay-enrollment-channel.md)
now enables this core explicitly on RTSP/TCP and tests its send-queue boundaries
on ARM. The native original-ROM file proof below remains scoped as recorded;
native USB enrollment and normal-app policy are still pending.

`carplay-ce/pair-setup.c/.h` now implements the standard persistent M1–M6
pair-setup exchange, combining the SRP backend, TLV8, Ed25519 signatures,
ChaCha20-Poly1305 and durable controller storage. Independent ARM and original
CE ROM tests complete enrollment of a previously unknown fixture phone, reload
the stored trust record and then complete pair verification with that phone.

**This closes the standard enrollment-core gap, not the complete wired
CarPlay feature.** Enrollment still needs RTSP/USB/normal-app integration,
user enrollment policy, target credentials/entropy and actual phone acceptance.
The current RTSP `/pair-setup` endpoint remains disabled until that integration
is tested. The earlier encrypted USB control proof remains separately valid.

## Implemented behavior

- A 39,096-byte serialized owner contains bounded SRP/TLV/workspace and copies
  its accessory identity and setup code at begin. It owns no heap, threads,
  sockets or USB handles. Entropy/save callbacks are synchronous and retain no
  borrowed buffers. The caller runs it on a worker, authorizes an enrollment
  window and rate-limits attempts; creating the owner is not a user policy.
- M1 obtains a fresh 48-byte entropy sample for salt/private exponent and
  produces the 3,072-bit SRP challenge. The copied code and entropy temporary
  are erased after use. Method 0 (or absent) is accepted; nonzero flags,
  transient enrollment and other methods are explicitly refused.
- M3 verifies the phone's SRP proof, obtains the session key/server proof and
  emits M4. The large SRP workspace is erased after its one-time key transfer.
- M5 is decrypted/authenticated, decoded with strict bounds and checked for a
  1–96-byte non-NUL controller ID, 32-byte public key and 64-byte signature.
  The controller signature binds the derived signing material, ID and key.
- The owner builds the signed, encrypted M6 accessory identity reply **before**
  invoking persistence. The save callback must durably enroll the verified
  phone before M6 can be exposed by `output()`. A refused or uncertain write
  erases that success reply and emits an authentication error instead, with a
  distinct internal I/O result. Existing IDs cannot silently change keys when
  using the provided store. No callback receives an unverified controller.
- After successful persistence, identity/seed, signing and encryption scratch,
  controller copies and callback pointers are erased. The SRP session key alone
  remains until a complete M6 response commit permits a one-time transfer to a
  later session owner; it does not automatically activate a control cipher.
- If M6 is lost after a successful save, the controller remains enrolled. The
  owner never rolls storage back because a network reply was lost. An
  uncertain save requires store reload before reuse, as established by the
  storage backend's separate failure contract.
- Output borrows remain stable until the matching response token is committed.
  Input returns backpressure while a reply is pending. Stale epochs/tokens
  cannot advance replacement state. The containing transport must track its
  partial writes and commit only after the whole reply, including any RTSP
  header, has been sent. This core does not yet implement that byte writer.
- Handshake/output waits are bounded to 30 seconds; a completed but unclaimed
  SRP key expires after 10 seconds. Stop/error/timeout erase owned secrets and
  wire buffers, preserving only a monotonic response-token counter. Token
  exhaustion never wraps. Out-of-order phases/restarting a live exchange fail;
  a fresh exchange requires explicit retirement and fresh entropy.

The wire/math behavior is ported from the preserved LIVI reference with its
GPL attribution. Strict input limits, callback failure propagation, unsupported
mode refusal and ownership/deadline policy are deliberate additions. MFi4
envelopes and transient-mode control-key activation are not implemented here.

## Verified evidence

`tests/validate_pair_setup.py` compiles the actual production setup, store,
pair-verifier and TLV code for ARMv4T, linking the existing pinned SRP/crypto
archives. **Twelve groups** execute the production instructions with memory
disk and entropy fixtures. An independent Python phone calculates SRP proofs,
signatures, encrypted M5/M6 and later pair verification; it does not call the C
crypto implementation. Exact M2/M4/M6 bytes match. The phone independently
decrypts M6 and verifies the accessory's long-term signature, then uses its
newly persisted key for pair verification after a store reload.

Coverage includes maximum controller ID length, wrong/tampered signatures,
malformed TLV/IDs/keys, invalid SRP proof, failed entropy, phase ordering,
unsupported transient mode/method, failed saves before/during/after persistence,
conflicting existing controller keys, lost M6, backpressure, stale epochs/tokens,
deadlines/clock wrap, one-time claim and complete retirement. Test-only snapshots
avoid repeating expensive arithmetic for every fault; they never represent
production permission to reuse entropy/nonces or restart a live handshake.

`tests/run_pair_setup_native.py --isolated-host` then passed with the **original
unmodified CE ROM** and actual CE file APIs. It provisions a fixture accessory,
proves the phone is unknown before M5, performs standard M1–M6 and saves the
phone only after M5 authentication. Early key claim is refused; full M6 commit
permits the one-time key transfer. It closes/reloads the store and completes
pair verification with the newly enrolled phone, then retires handles/secrets.
Nine captured files exactly match independent pre-boot expectations: M2, M4,
M6, the SRP session key, pair-verify M2/M4, directional control keys and two
database slots. The latter preserve generations 1 (no phone) and 2 (trusted
phone), independently checked against the fixture identity/public key.

Native run:
`analysis/prototypes/usb-startup/pair-setup-1794684310226721200`

Native proof SHA-256:
`ecf643b9b88f7733f3d295484176aa8ef602dc053d1f841d720923489d0b13e4`

The private native executable is 350,720 bytes, including all crypto and test
scaffolding. That is not the final app's incremental code/memory cost. Native
tests use deterministic fixture credentials and file-based protocol exchange;
they are not a connected iPhone, network enrollment or physical power-loss test.

`verify-pair-setup.py` checks current source/ARM hashes, all raw CE result words,
the nine expected/captured files, independent M5/M6 decryption/signatures,
database fields/checksums, original-ROM identity, native completion and prior
SRP/store checkpoints. Reports copied beside this document preserve the result.
Generated binaries, private fixture directories and raw credential files remain
excluded from Git.

Reproduction with the existing local ARM tools, archives and original ROM:

```powershell
python carplay-ce/tests/validate_pair_setup.py
python carplay-ce/tests/run_pair_setup_native.py --isolated-host
python carplay-ce/verify-pair-setup.py
```

## Remaining work

Integrate the enrollment owner into RTSP/TCP and shared USB with complete
response-header/partial-write ownership, shutdown/reconnect tests and native
interruption during persistence. Add the normal app's explicit enrollment
window/rate-limit policy and private persistent storage selection, evaluate
target entropy and physical power-loss behavior, and implement MFi4/mutual
authentication, media SETUP/video/audio/touch and actual phone/car acceptance.
The stored seed remains plaintext with corruption detection rather than secure
storage/rollback resistance; this checkpoint does not change that limitation.

Android, ESP32 Wi-Fi, SSD/Bluetooth, microphone, touch UI and PC file/desktop
access remain part of the unchanged overall goal.
