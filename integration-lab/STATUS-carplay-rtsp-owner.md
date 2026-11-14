# Native RTSP over shared USB — November 14

The composite USB endpoint now runs actual RTSP request/response exchanges
instead of the earlier 513-byte echo. New production `rtsp-ip6.c/.h` own one
accepted TCP connection's bounded stream, request mailbox and response buffer.
The listener and USB device remain owned by their existing higher layers.

One network thread drives at most four passes per step. A complete request is
taken once with an epoch/token and retains its immutable frame until its
response is fully copied into TCP's owned queue. Pipelined input is retained,
not parsed ahead while a response/backend is pending. Partial TCP writes and
full send buffers preserve the exact output offset. Completion checks the
matching epoch/token and backend deadline; sequence exhaustion never wraps.
Network/connection generation loss cannot abort a replacement slot. The caller
must change the lease before slot/backend reuse and stop this owner before
another layer closes/reuses its connection.

Partial input uses the wire stream's eight-second timeout. Backend/output and
closing waits use ten-second deadlines. Orderly peer EOF is processed after all
queued request bytes/responses; EOF in a partial request is terminal. Stop,
failure and orderly close erase owned wire buffers and borrowed references.
This transport provides no pairing grant and no automatic session success.

`tests/validate_rtsp_ip6.py` passes 16 production ARM groups with explicit TCP,
clock and generation fixtures: one-byte input, pipeline retention, one-byte
output, send backpressure, exact tokens/epochs, take-once jobs, orderly half-close,
stop/rebind sequence, stale generation, backend/output/close timeouts, truncated
header/body, network errors and token exhaustion. These tests are not native
network interoperability; that is proved separately below.

Native run:
`analysis/prototypes/usb-startup/rtsp-owner-1794673650629735600`.
Native proof SHA256:
`1b2886f69be75a72bae4db210d7ec140f8fe10788db317102031e146685b21ea`.
It retains the three-channel production USB owner, simultaneous iAP2/NCM pipes,
fixture-auth provider and independently decoded start requests from the previous
composite test. Linux connects to each advertised endpoint and:

1. Sends an OPTIONS request in small fragments and verifies its 200 reply.
2. Pipelines a SETUP request with an eight-byte binary body and another OPTIONS,
   then shuts down its write side while continuing to read.
3. Checks the ordered 470 authorization-required / 200 replies, matching CSeq,
   Content-Length and complete bytes, then verifies orderly close.

Expected responses are generated before boot by the **unchanged pinned Rust
RTSP module**, not the C implementation. Input and expected-response files are
pinned in the native report. Linux saves each captured response sequence for the
strict verifier's byte-for-byte comparison.

The private handler recognizes OPTIONS and otherwise returns 470. It explicitly
has no pairing-verification backend; the fixture's successful iAP2 auth event
does not authorize SETUP. This demonstrates request ownership and refusal before
pairing, not a complete production dispatcher. `/info`, pairing/auth endpoints
and encrypted control still need their actual implementations.

All three native epochs pass: nine requests, six OPTIONS replies and three
denied SETUP requests; 564 request and 516 response bytes. Each connection closes
and re-arms its listener before the long pending iAP2 read/unplug. Full stream
and output arrays are checked zero on retirement. There are 101/126 NCM frames
(timing-dependent), six completed/closed provider jobs and nine other-session
echoes. All three USB contexts, final module/mutex, peer processes and Linux
endpoint thread close; namespace teardown leaves only `lo`. There are no
post-dispatch CE exceptions. Original ROM and six previous hosts are unchanged.

Reproduce after the existing composite host/backend/reference builds:

```
python carplay-ce/tests/validate_rtsp.py
python carplay-ce/tests/validate_rtsp_ip6.py
python carplay-ce/tests/run_rtsp_owner_native.py --isolated-host
python carplay-ce/verify-rtsp-owner.py
```

The strict checkpoint validates current source hashes, raw CE records, Rust
input/expected files, Linux captured replies, network counters, buffer erasure,
USB cleanup and current ARM/network/listener proofs. No guest Ethernet file
transport is present; RTSP and provider Ethernet both cross modeled USB NCM.

Still required: receiver-info binary plist and actual pairing/verification,
encrypted control, SETUP stream allocation, video/audio/touch, promotion of
initializer/error paths into production app lifecycle, real credentials and
physical phone/car acceptance. No normal headunit application binary was changed
and no CarPlay projection session was established.
