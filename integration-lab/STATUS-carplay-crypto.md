# Pairing cryptographic backend — November 14

`carplay-ce/crypto.c/.h` now wrap SHA-512, HMAC-SHA-512, 32-byte HKDF-SHA-512,
X25519 public/shared keys, standard Ed25519 public keys/sign/verify, and IETF
ChaCha20-Poly1305 with a 12-byte nonce and ciphertext-followed-by-tag wire format.
These are the primitives required by the pinned LIVI pairing/verification and
control-channel code. They do not implement that protocol state or grant access.

The implementation uses unchanged Monocypher 4.0.3 sources, including its
optional SHA-512/Ed25519 module, pinned to commit
`ab2b16dd619ad5f6979a4fbe69cfa324a6fcc35f`. The file manifest records every public
source URL, byte count and SHA256. `fetch-crypto.py` verifies existing content
instead of replacing it; `build-crypto.py` creates the freestanding ARMv4T archive.
The BSD-2-Clause licence option and retained notices are documented in NOTICE.

All variable spans are bounded to 65,536 bytes. Shared-key derivation refuses
all-zero X25519 results. Signing copies the caller's seed and erases temporary
secret-key material, without consuming or altering the original seed. AEAD
operations initialize a fresh context for each 12-byte nonce, avoiding the
backend stream API's per-record rekeying. Destination capacity is erased before
use; authentication failure reports zero bytes and erases plaintext. Callers must
provide separate output/input storage and ensure nonce uniqueness. No random
fallback or synthetic credential is used as a production identity source.

ARM tests compare with independent Python cryptography/OpenSSL, hashlib and hmac:
98 positive comparisons (hash/HMAC/HKDF boundaries and pairing/control labels,
X25519, Ed25519 and AEAD through 64 KiB), 49 tamper rejections and 20 invalid/low-
order input checks. Empty optional spans, insufficient output capacities,
oversize spans, null inputs, seed preservation and output wiping are included.
This is functional compatibility testing, not a constant-time or physical
side-channel audit.

Native run: `analysis/prototypes/usb-startup/crypto-1794676045342431900`.
Native proof SHA256:
`bd27f9f516c71319ab1d814f3ae09267030ac43edaf5f95c94f140de9ab6e0c1`.
The original, unpatched CE ROM loads and executes all ten primitive operations.
Its 412 captured output bytes match independently generated expected results.
Negative signature, modified-tag and low-order-key checks pass, including output
erasure. No post-dispatch CE exception occurs, and all imported APIs are present
in the original ROM. The private test executable is 321,024 bytes, with a PE
image size of 339,968 bytes (318,072-byte code/constant section and 7,104-byte
data/BSS section). These are probe costs, not final integrated application costs.

Two native `CeGenRandom` calls succeed and produce nonzero, different samples,
which are erased without being written to files. This proves API reachability
in emulation, not entropy quality on the physical headunit. All protocol-test
keys in this proof are explicitly deterministic fixtures. No real pairing
material or physical phone is involved.

Reproduce:

```
python carplay-ce/fetch-crypto.py
python carplay-ce/build-crypto.py
python carplay-ce/tests/validate_crypto.py
python carplay-ce/tests/run_crypto_native.py --isolated-host
python carplay-ce/verify-crypto.py
```

The strict checkpoint checks current source/archive/ARM hashes, original-ROM
identity, captured native status and output bytes, and explicit unfinished scope.
The earlier RTSP/info USB proof remains unchanged; this CPU probe has no phone
or USB transport. No normal headunit application binary was modified.

Next: persistent identity/controller records and their failure handling; a
target entropy interface with explicit failure; pair-verify state with key
erasure and replay/restart handling; pair-setup SRP and authentication; encrypted
control framing/upgrade only after successful verification; then media and touch.
Target compiler timing/stack analysis and physical phone/car acceptance remain.

Primary backend references checked November 14:

- [Current release](https://monocypher.org/download/)
- [Standard Ed25519 interface](https://monocypher.org/manual/ed25519)
- [AEAD and IETF nonce interface](https://monocypher.org/manual/aead)
- [Known compiler-dependent timing limitations](https://monocypher.org/bugs)

The 4.0.3 release fixes the earlier signing timing issue, but its documented
comparison-function timing limitation still applies. No stronger timing
guarantee is claimed for this target build.
