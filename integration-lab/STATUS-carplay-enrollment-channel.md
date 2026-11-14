# Standard enrollment on the RTSP/TCP control connection

Later proof: [native USB enrollment](STATUS-carplay-native-enrollment.md) now
closes the native enrollment gap described below, including two reconnects from
the actual CE trust files. The ARM and older USB regression evidence here stays
scoped as recorded; normal-app integration remains pending.

The CarPlay control owner now supports caller-authorized standard enrollment
over RTSP/TCP, then pair verification and encrypted control on the same
connection. This integrates the previously separate M1–M6 enrollment core into
`control-channel.c/.h` and its accepted TCP adapter. Independent ARM tests pass
with partial writes and prefetched input. The updated receiver also passes the
existing three-epoch native shared-USB control regression.

**New enrollment over native USB remains untested.** The native regression uses
its existing pre-authorized fixture controller, while the new ARM test uses an
initially unknown phone and memory-backed storage/TCP queues. The previous
original-ROM file-based enrollment proof remains valid separately. Normal-app
enrollment policy, real credentials/MFi, media and physical phone acceptance
remain unfinished.

## Connection ownership

- Normal channel/TCP begin keeps enrollment disabled. Existing caller config
  ABI is unchanged. `cp_channel_enroll` / `cp_channel_ip6_enroll` explicitly
  enables it once per connection, before pending input/output or pairing.
  Identity must match the connection; save must persist to the trust store used
  by lookup. The caller authorizes/rate-limits enrollment and runs on a worker.
  The TCP API checks the connection lease before touching protocol state.
- The connection embeds its own bounded setup owner. The core is now
  **484,416 bytes**, and the TCP adapter **485,512 bytes**. Allocate outside
  small CE stacks. No general-purpose heap or borrowed protocol context is added.
- `/pair-setup` routes to M1–M6 only after enable; otherwise it returns 500.
  Encrypted/non-POST requests and interleaving with pair verification are refused.
- Authenticated M5 persists the phone before exposing M6. The RTSP encoder
  copies the entire TLV into an owned reply. Partial TCP writes retain the same
  token and unqueued suffix; prefetched input remains owned by the TCP adapter.
- M6 is committed only after **all plaintext RTSP header and body bytes** enter
  the network's owned send queue. This is an ordered-queue boundary, not proof
  of a TCP ACK or physical delivery. Setup state and the unused SRP key are then
  erased, allowing normal pair verification without enabling a cipher yet.
- The later pair-verify M4 keeps its existing complete plaintext response
  boundary before encryption activates. Its X25519-derived control keys, not
  the SRP enrollment key, protect subsequent control traffic.
- Save/authentication failure queues its complete TLV error in RTSP 200, then
  closes. Uncertain writes never report success; reload resolves whether a
  complete record persisted. Lost M6 does not roll back a successful save.
- Stop, EOF, timeout, backend error or lease change retires all setup/pair/cipher,
  copied identity/callbacks and raw TCP bytes. Only four monotonic public token
  counters survive. The adapter counts enrollment only after a full successful
  M6 reply is queued; partial/error replies do not count.

## Evidence

`tests/validate_enrollment_channel.py` executes production ARMv4T code with
explicit TCP/disk/entropy fixtures and an independent Python phone. Eleven
groups and 13 unchanged Rust RTSP encoder comparisons cover an initially unknown
phone's M1–M6 enrollment, durable trust, pair verification and encrypted `/info`
on one connection. The test withholds the final M6 byte while pair-verify M1 is
prefetched: storage has committed but pairing cannot advance until that last
byte is queued. The later M4 boundary likewise holds encrypted input back.

Six replies exactly match a **1,637-byte** independently constructed wire
fixture. The strict verifier separately decrypts/checks the M6 and pair-verify
signatures and encrypted receiver-info data. No media/HID support is advertised.
Faults include failed saves before/during/after persistence, lost M6, timeout,
stale lease, TCP write failure, tampered enrollment, one-byte error output,
identity mismatch, double enable and interleaved pairing. The previous core
14-group and TCP 11-group regressions also pass on the updated code.

`tests/run_channel_owner_native.py --isolated-host` revalidated the updated
receiver in the shared iAP2/NCM USB lab:

`analysis/prototypes/usb-startup/channel-owner-1794685033709392000`

It passes **three reconnects, 21 RTSP requests, three pair-verifications and nine
encrypted requests**, with independent Linux socket crypto and unchanged Rust
RTSP/plist expectations. Provider/other-session traffic, final module/owner and
all three IO-context retirement checks pass. This uses the existing private
emulator USB driver fixes; the original ROM and six normal hosts stay unchanged.
It does not invoke enrollment or persist a new phone. The lab receiver DLL is
534,528 bytes on disk and has a 1,871,872-byte PE image; these are lab measurements,
not final product memory or physical performance figures.

Native proof SHA-256:
`e7714063593b39adfcf69f58f9c4847e1c5a9517c4f5b59e6409deb5297d957a`

`verify-enrollment-channel.py` checks current source/ARM hashes, captured versus
expected bytes, independent signatures/decryption, the enrollment-core proof and
updated native USB checkpoint. Copied JSON reports preserve all evidence layers.
Generated binaries, fixture keys, ROMs and raw credential stores remain excluded.

Reproduction with the existing local tools, archives and fixtures:

```powershell
python carplay-ce/tests/validate_control_channel_ip6.py
python carplay-ce/tests/validate_enrollment_channel.py
python carplay-ce/tests/run_channel_owner_native.py --isolated-host
python carplay-ce/verify-enrollment-channel.py
```

Next: initially unknown-phone enrollment through native shared USB, retaining
and reloading its CE store across reconnects; interruption during enrollment,
output and persistence. Then normal-app enrollment controls, target entropy and
private storage, MFi4/mutual authentication, video/audio/touch and actual phone/
car acceptance. Android, ESP32 Wi-Fi, SSD/Bluetooth, microphone, touch UI and PC
file/desktop access remain part of the unchanged overall goal.
