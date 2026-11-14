# Pairing TLV8 codec — November 14

`carplay-ce/tlv8.c/.h` implement the message format used by the pinned LIVI
pair-setup and pair-verify code. This is a required codec, not a pairing grant
or completed pairing backend.

The heap-free owner has an 8,192-byte wire/output limit and a fixed 256-kind
index. Encoding preserves item order, splits values into 255-byte fragments and
inserts a separator between adjacent logical items of the same kind. Decoding
joins consecutive fragments only after a 255-byte fragment and retains the last
logical value for each kind, including empty fields and separators. Decoded
values are copied; input storage can be overwritten after the call. Clear and
failure erase the context, including replaced data and the field index. The
11,272-byte context must be allocated once by its eventual pairing owner, not
on a small CE thread stack. Inputs must not overlap context storage.

Production ARM tests pass 333 exact encodes and 336 decoded-map comparisons
against the unchanged pinned Rust `tlv8.rs`. Coverage includes all byte kinds,
adjacent duplicates, repeated empty values, fragment-boundary lengths and exact
8,192-byte output. Tests destroy the borrowed input after decoding to check
ownership, and verify buffer/index erasure on failure and clear. Another 305
truncated inputs are rejected, along with invalid kinds/pointers/counts and
oversize values. Deliberately stricter than the reference's permissive decoder:
trailing headers and incomplete values fail instead of retaining a partial field.
Valid-wire behavior is compared exactly; malformed behavior is not claimed equal.

Run `python carplay-ce/tests/validate_tlv8.py`.
Current evidence is `carplay-ce/build/tlv8-tests/validation.json`, with source,
unchanged reference, compiler-output and oracle hashes. No existing native test
input or normal headunit executable was modified by this codec work.

Next pairing dependencies remain X25519, Ed25519, SHA-512/HMAC/HKDF,
ChaCha20-Poly1305, target entropy and persistent identity/controller storage,
followed by pair-setup/pair-verify state and encrypted control framing. These
must be tested with independent protocol/crypto vectors before integration.
Real accessory authentication, media and physical phone acceptance remain open.
