# Paired encrypted RTSP over native USB — November 14

Later integration: [opt-in enrollment on RTSP/TCP](STATUS-carplay-enrollment-channel.md)
extends the channel owner and revalidates the native USB control proof. Sizes,
run and hashes below describe the earlier checkpoint; the copied channel JSON
reports now reflect the updated regression. New native USB enrollment is pending.

`carplay-ce/control-channel.c/.h` now join the actual RTSP parser/response
builder, receiver profile, pair verification and record cipher. The channel
owns copied identity/configuration, retained request/response buffers and
pair/cipher lifetimes. `control-channel-ip6.c/.h` bind it to one accepted TCP
slot with its existing network-generation lease. The listener and USB device
remain owned by their existing higher layers.

The important upgrade boundary is now implemented: feed consumes only the
plaintext M3 request prefix. Any prefetched raw ciphertext remains in the TCP
adapter's owned buffer. The complete plaintext M4 **RTSP response**, including
headers and TLV body, must be queued before the pairing sent token is committed
and control keys are claimed once. Only then is the unread suffix decrypted.
Partial writes cannot trigger an early upgrade or duplicate a cipher record.

Authenticated plaintext may contain several RTSP requests. Its unread suffix is
retained while each preceding response drains, then parsed in order. Empty
cipher records are valid, with four records/passes per step. Partial network
writes retain the exact wire offset and response token. Stale generations cannot
abort a replacement TCP slot. Half-close drains queued responses before listener
re-arm; malformed/truncated/authentication failures retire the connection.
Stop/failure clears identity seeds, callback/user pointers, transcript, keys and
wire/plaintext buffers. Monotonic public completion counters remain.

The current dispatcher serves OPTIONS, empty-body GET/POST `/info` and POST
`/pair-verify`. Unpaired SETUP remains 470. After verified encryption, SETUP
returns 500 because media allocation is not implemented. Pair-setup/auth-setup
also report unavailable. The receiver profile advertises no unimplemented
display/HID/audio/media capabilities. Unsupported info query bodies return 400.
This is an intermediate control receiver, not a working projection session.

## ARM and native evidence

Fourteen ARM channel groups pass, with 38 exact comparisons to the unchanged
Rust RTSP encoder and an unchanged Rust binary-plist-generated info body.
Independent Python cryptography verifies actual pairing/signatures and record
keys. Four complete handshakes specifically hold the final M4 byte while raw
ciphertext is already pending. Other groups cover encrypted pipelines, one-byte
input, synthetic maximum-size backend responses, empty records, authentication
errors, EOF, stale epochs/tokens, timeouts and full erasure. The synthetic large
reply is a test-only encoder fixture, not a fake production endpoint.

Eleven TCP adapter groups additionally cover one-byte reads/writes, raw read-ahead
at the M4 boundary, encrypted reply order, half-close/listener re-arm, truncated
EOF, generation replacement, read/write failures, bounded close/output waits and
idempotent shutdown. OS TCP calls are explicit fixtures in these ARM tests.

The native proof then uses the actual CE TCP backend and shared emulated USB:

`analysis/prototypes/usb-startup/channel-owner-1794681008855038300`

Native proof SHA256:
`4bb5ffa7b399c8af71e656d13ccf6d73f667b26a72bb0175d20c3e9dd31249d1`.

For each of three USB reconnect epochs, the unchanged Rust iAP2 engine decodes
the 98-byte start message, then a Linux TCP peer connects to its advertised CE
endpoint. Seven requests are exchanged:

1. Fragmented OPTIONS: 200.
2. Unpaired SETUP: 470.
3. Pair-verify M1: signed/encrypted M2, exact expected RTSP bytes.
4. Pair-verify M3 sent alongside the first encrypted request: plaintext M4.
5. Encrypted GET `/info`: 200, independently decrypted and plist-decoded.
6. Encrypted SETUP: 500, explicit missing media backend.
7. Encrypted OPTIONS: 200, followed by orderly half-close.

Requests 6/7 share one encrypted record, exercising retained plaintext. The Linux
peer independently verifies the accessory signature, derives keys, constructs
M3, authenticates/decrypts responses and compares every plaintext and complete
wire byte with unchanged Rust-generated fixtures. The three epochs use distinct
fixture ephemeral keys. No real identity, credential or pairing record is used.

Totals: 21 RTSP requests, three pair-verification handshakes, nine encrypted RTSP
requests, six OPTIONS, three independently decoded info responses and three
refused media setups. TCP application wire totals are 1,602 request and 2,952
response bytes. This run has 112 transmitted/141 received NCM frames, six closed
fixture-provider TCP jobs (396/18,402 bytes) and nine other-session echoes.

After each connection closes, a long iAP2 read remains pending at USB unplug.
All three USB IO contexts join/close and the complete channel/adapter secret
state is checked retired before network/module disposal. The final module and
mutex close. Peer processes/endpoint thread finish, and namespace teardown
leaves only `lo`. No post-dispatch CE exception occurs. Original ROM and six
other host binaries remain unchanged. This test uses the previously documented
private USB-driver-fix ROM and private device identifiers, never a physical car.

The protocol context is 445,304 bytes; the accepted-TCP owner is 446,400 bytes.
The private combined receiver DLL is 518,144 bytes on disk with a 1,814,528-byte
PE image, including 1,288,256 bytes of data/BSS for all linked receiver/network
state. These are lab image costs, not measured final-app peak memory or physical
headunit performance. Contexts are static/owned, not small-thread-stack locals.

## Reproduction and remaining work

After the existing lwIP/composite-host/reference builds:

```
python carplay-ce/tests/prepare_channel_peer.py
python carplay-ce/tests/validate_control_channel.py
python carplay-ce/tests/validate_control_channel_ip6.py
python carplay-ce/tests/run_channel_owner_native.py --isolated-host
python carplay-ce/verify-channel-owner.py
```

The Linux peer uses cryptography 46.0.3 in an isolated VPhoneLab venv under
`/tmp/azera-channel-venv`; preparation recreates it if needed. The normal Linux
and Windows Python environments are not replaced. The strict verifier checks
current source hashes, raw CE records, expected and captured encrypted/plaintext
bytes, independent plist decode, ownership/secret retirement and prior listener
proofs. Copied JSON reports preserve this checkpoint in Git; generated binaries,
private ROMs and local runtime dependencies remain excluded.

Still required: persistent accessory identity and authorized-controller storage;
pair-setup/SRP enrollment for a new phone; target entropy integration; actual
MFi/mutual authentication; media SETUP/video/audio/touch; native interruption
tests during handshake/output/provider operations; robust attach/failure-path
promotion and normal application integration; physical phone/car acceptance.
The private initializer remains lab scaffolding. Fixture pair verification is
proved, while real accessory authentication and a CarPlay projection session
remain explicitly false. Android, ESP32, PC access, SSD/Bluetooth and UI work
remain part of the unchanged overall goal.
