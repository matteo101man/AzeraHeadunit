# CarPlay SRP-3072 enrollment arithmetic

`carplay-ce/srp.c/.h` now implements the SRP-6a server arithmetic needed by
new-phone pair-setup, with the reference's 3,072-bit group, generator 5 and
SHA-512. It is built for the original CE ARMv4T ABI and passes independent ARM
and original-ROM native interoperability tests. **It is an arithmetic backend,
not the complete enrollment endpoint.** The current RTSP `/pair-setup` still
returns an explicit unsupported error. No physical phone enrollment is claimed.

## Production implementation

The fixed 17,788-byte owner includes all modular arithmetic workspace. There is
no heap allocator, general-purpose bigint implementation, socket, file handle
or RNG in this module. The caller supplies a fresh 16-byte salt and a nonzero
32-byte cryptographic secret for every exchange. Identity/password lengths are
bounded to 1–64 bytes. Caller secret buffers must be erased separately.

The backend uses unchanged [BearSSL integer routines](https://bearssl.org/bigint.html),
specifically the i15 subset, pinned to official Git commit
`7bea48e5e850ab4cafbe68d3765cdaba13a86d6f`. The submodule and MIT license are
retained. Only the required integer functions and conditional-copy helper are
linked; no TLS stack is included. Namespaced memory helpers and a freestanding
declaration header avoid dependency on a CE C runtime allocator or string DLL.
`BR_CT_MUL15=1` is enabled for the upstream multiplication mitigation.

The server computes the verifier/challenge, accepts the client's public value
and proof, checks the proof, and produces the session key and server proof.
Wire values use 384-byte big-endian padding for public-value hashing, while the
shared-secret hash uses the minimal big-endian encoding used by LIVI's SRP code.
Short input public values are accepted and normalized. Values zero, N or above
are refused. This range restriction is stricter than the reference's permissive
nonzero-mod-N check; ordinary canonical SRP public values match the reference.

Begin refuses an active owner. Invalid input or failed client authentication
erases the whole exchange; retrying requires a fresh challenge. Success erases
the salt, private exponent, verifier and scratch, retaining only the 64-byte
session key and 64-byte server proof. A one-time claim copies those outputs and
erases the owner too. Premature/repeated claims fail and clear their outputs.
Inputs and output buffers must obey the documented disjoint-storage contract.

No constant-time target audit is claimed. In particular, compiler output and
hardware multiplication/timing behavior remain to be assessed; the minimal
shared-secret encoding also has a data-dependent leading-zero scan. Enabling
the upstream multiplication option is not proof of end-to-end timing safety.
Enrollment must run on its owning worker, with scheduling/deadlines supplied by
the protocol owner, rather than blocking the touchscreen's UI thread.

## Evidence

`tests/validate_srp.py` compiles the actual production code and pinned integer
subset, then executes ARM instructions under Unicorn. Independent Python
integers and hashlib calculate all expected challenges, proofs and keys; they
do not call the production C math. The group is checked against the preserved
unchanged LIVI reference's `srp.rs` and pinned manifest. Eight groups include:

- Four successful independent exchanges, including randomized secrets, maximum
  identity/password lengths and an unpadded one-byte public value.
- Proof/key agreement, early-claim refusal, one-time transfer, complete secret
  retirement and refusing an active begin without modifying the challenge.
- Wrong proof and a wrong password against the actual server challenge.
- Empty/oversized public encodings, zero/N/out-of-range public values, invalid
  identity/password lengths and a zero ephemeral secret.

`tests/run_srp_native.py --isolated-host` passes on the unmodified original CE
ROM, with all executable imports verified against its coredll exports. The
guest writes a 512-byte result (challenge + session key + server proof), exactly
matching an independently generated pre-boot Python phone fixture. Raw CE
results additionally prove premature/repeated claim refusal and secret erasure.
The test uses deterministic fixture secrets, not real credentials.

Native run:

`analysis/prototypes/usb-startup/srp-1794683394432221200`

The native checkpoint measured roughly 969 guest milliseconds for begin
and 970 for verification, with about 23 seconds wall time for the entire emulator
run including boot. These measurements establish emulator feasibility only;
they are not physical headunit latency or a constant-time benchmark. The native
probe executable is 327,168 bytes including crypto and test scaffolding. The
SRP archive is about 101 KiB before final-link unused code removal.

`verify-srp.py` validates current build/source/ARM hashes, the pinned clean
submodule, raw CE results, the exact captured output, original-ROM identity and
the prior crypto checkpoint. Reports copied alongside this document preserve
the resulting evidence. Private ROMs, executables and local fixture keys stay
excluded from Git.

Reproduction with the existing local ARM tools and original ROM:

```powershell
git submodule update --init -- carplay-ce/third_party/bearssl
python carplay-ce/build-srp.py
python carplay-ce/tests/validate_srp.py
python carplay-ce/tests/run_srp_native.py --isolated-host
python carplay-ce/verify-srp.py
```

The previously built `build/crypto/libazera-crypto.a` and its current build
report are required; `build-crypto.py` recreates them from the pinned sources.
The build pins all used third-party C/headers, local support code and archives.

## Next integration

Implement pair-setup M1–M6 TLV ownership, deadlines/backpressure, encrypted
controller signature validation, signed accessory reply and durable controller
enrollment before reporting success. Wire it to the existing trusted-phone
store and RTSP/USB owner, including partial-response and interrupted-write
testing. Explicit user enrollment policy/rate limiting, target entropy/private
storage, MFi/mutual authentication, media SETUP/video/audio/touch, normal-app
integration and physical phone/car acceptance remain unfinished.

The persistent-store and encrypted-USB control checkpoints remain separately
valid; this test does not combine them with enrollment yet. Android, ESP32
Wi-Fi, SSD/Bluetooth, microphone, touch UI and PC file/desktop access remain
part of the unchanged overall goal.
