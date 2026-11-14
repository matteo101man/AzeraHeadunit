# CarPlay accessory identity and trusted-controller storage

The CE port now has `carplay-ce/pair-store.c/.h` and
`ce-pair-store.c/.h`: bounded identity/controller persistence, original-ROM file
callbacks, and a `CP_PAIR_RANDOM` adapter to `CeGenRandom`. This replaces another
missing backend needed by enrollment; it does **not** implement SRP pair-setup
or make a new physical phone pair yet. The previous encrypted USB control proof
is preserved separately in [the channel checkpoint](STATUS-carplay-control-channel.md).
The new store has not yet been wired into that USB fixture or the normal app.

## Implemented behavior

- Explicit first-use provisioning generates a v4 UUID and Ed25519 seed from a
  required entropy callback. Loading never invents a replacement identity. Both
  files must be absent for provisioning; I/O errors never mean absent.
- Up to eight controller IDs (1–96 non-NUL bytes) and 32-byte public keys.
  Re-enrolling the same ID/key is idempotent; silently replacing its key fails.
  Enrollment is an internal API requiring prior authenticated enrollment or
  local user authorization, not an unauthenticated network endpoint.
- Two fixed, versioned 1,280-byte little-endian files, `carplay-a.db` and
  `carplay-b.db`, hold alternating generations. A mutation writes only the
  inactive slot and publishes the new state after successful write/flush/close.
  A failed write retires the in-memory store; reload resolves whether a complete
  new generation exists. Generation counters never wrap.
- Load checks SHA-512, reserved zero padding, bounds, duplicate IDs, identical
  accessory identity, and adjacent generations. An existing malformed slot
  fails closed even when the other slot is valid. This deliberately avoids
  automatically restoring an older authorization after a damaged revocation.
  Damaged storage needs an explicit recovery policy; it is not silently erased.
- `cp_store_lookup` directly implements the pairing verifier callback and clears
  failed output. Revocation persists before success. Its caller must terminate
  existing sessions for that controller; uncertain I/O requires retiring
  dependent sessions until reload. The store itself owns no network sessions.
- Original-ROM file adapter uses exclusive access, bounded short-I/O loops,
  extra-byte detection, and checks flush/close failures. A failed close retains
  the handle and blocks new operations until cleanup succeeds. The directory
  must already exist; no destructive directory cleanup is performed.
- `CeGenRandom` adapter has no deterministic/time-based fallback, and clears the
  destination after API failure. The target's actual entropy quality remains
  unproved. Native tests discard their separate OS-generated random samples.
- Stop wipes the entire 3,776-byte store, including seed, callbacks, controller
  records and encoding scratch. The CE adapter is also wiped after handle close.

The file backend checks [`FlushFileBuffers`](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms890238%28v%3Dmsdn.10%29)
before accepting a commit. This is an OS API boundary; physical flash behavior
through unexpected vehicle power loss is not established by an emulator.

## Verified evidence

`tests/validate_pair_store.py` compiles the production C for ARMv4T and runs
**17 groups**. Independent Python code checks the binary format, SHA-512 and
UUID. Three actual pair-verify handshakes after durable store reload match
independent X25519, Ed25519, HKDF and ChaCha20-Poly1305 calculations. A revoked
controller with its still-valid signing key cannot finish another handshake.
Faults include failed writes before/during/after persistence, damaged newer
slots with a valid older slot, invalid lengths/version/counts, checksum-correct
structural corruption, conflicting identities, generation exhaustion, partial
CE reads/writes, flush failure, retained failed-close handles, and RNG failure.
CE API calls in this ARM test are explicitly mocked.

`tests/run_pair_store_native.py --isolated-host` then passed on the **unmodified
original CE ROM**, with all imports checked against that ROM's coredll:

`analysis/prototypes/usb-startup/pair-store-1794682410484738400`

The guest provisions a fixture identity, persists a controller, retires/reloads
the store, completes actual pair verification through its lookup callback,
revokes the controller and confirms its absence after another reload. It then
re-enrolls the fixture controller, deliberately corrupts one slot and proves
load/provision refusal without new entropy generation. The fixture explicitly
restores captured valid bytes for a final lookup; this is test scaffolding,
not an automatic repair path. Six captured files exactly match independent
pre-boot expectations: M2, M4, directional control keys and both final database
slots (generations 3 and 4). The probe also retires secret buffers/handles and
checks two successful, nonzero, distinct `CeGenRandom` samples. API reachability
and distinct samples do not demonstrate cryptographic entropy quality.

`verify-pair-store.py` checks current source and ARM binary hashes, raw CE
results, all six captured files, independent database fields/checksums, ROM
identity, native completion and the prior crypto checkpoint. It passed.
The native proof SHA-256 is
`28066827f1f2d7a40ecd58f1b2fff4021998fbfd344e1d7da23cf44a8477ec7d`.
The native test executable is 335,872 bytes; that includes the pairing/crypto
fixture and is not the incremental store cost in the final application.

Reproduction from the repository root with the existing local tools/ROM:

```powershell
python carplay-ce/tests/validate_pair_store.py
python carplay-ce/tests/run_pair_store_native.py --isolated-host
python carplay-ce/verify-pair-store.py
```

Reports copied alongside this document preserve ARM, native and strict
checkpoint evidence. Generated executables, emulator fixture directories, ROMs
and actual `carplay-a.db`/`carplay-b.db` files are excluded from Git.

## Remaining integration and limits

The checksum detects accidental corruption; it is neither a MAC nor encryption
and cannot prevent malicious replacement/deletion or replay of older files.
The identity seed is plaintext. Production needs a private persistent location,
a secure-storage/backup policy, protection from untrusted file transfers,
target entropy evaluation, and power-interruption testing. The fixture directory
is a host-backed emulator share and must not become the real credential path.
Tests reopen files within the running guest; they do not prove physical flash
durability or complete power-cycle recovery. No real credentials were used.

Next CarPlay requirements remain SRP pair-setup/new-phone enrollment, actual
MFi/mutual authentication, normal-app ownership and persistent-store integration,
video/audio/touch SETUP and physical phone/car acceptance. Android, ESP32 Wi-Fi,
SSD/Bluetooth, microphone, touch UI and PC file/desktop access remain part of
the unchanged overall goal.
