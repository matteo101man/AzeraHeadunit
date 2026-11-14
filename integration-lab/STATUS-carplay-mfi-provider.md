# Asynchronous authentication-provider backend on CE

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)

`carplay-ce/mfi-client.c/.h`, `mfi-ip6.c/.h` and `mfi-control.c/.h` now implement
a bounded provider backend and connect it to the CSM authentication jobs. The
native original-ROM test passes over the production IPv6/TCP backend and a real
Linux TCP peer. The current source-pinned verifier is `carplay-ce/verify-mfi.py`;
aggregate evidence is `carplay-ce/build/mfi-tests/checkpoint.json`.

## Provider protocol and lifetime

The client ports LIVI's NcmCoprocessor/mfid exchange protocol: operation1 gets the
certificate, operation2 sends a big-endian length and 1..128 challenge bytes,
and operation3 queries the protocol major. Responses carry status and a
big-endian body length. The receiver accepts protocol major2/3, a nonempty
certificate/signature, and at most8,182 body bytes, fitting the CSM8,192-byte
message bound. It never silently truncates a provider result.

An explicitly configured transport supplies nonblocking open/state/read/write/
close operations. Each exchange owns its request, fragmented header and response
bytes. Partial accepted writes and reads advance bounded offsets; at most four
transport-processing passes run per step. Connect plus exchange has a five-second
monotonic deadline, including tick wrap. Failure or EOF retires that connection,
erases retained bytes and leaves a terminal result. There is no automatic retry,
credential fallback, or reuse of an ambiguous signing request. A successful
result remains owned until token/epoch-matched copy-out; a small destination
cannot consume it. The fixed ARM client context is8,408 bytes.

The IPv6 transport uses an exclusive TCP slot and the existing lwIP backend.
The owner explicitly selects peer address/port and maintains a stable generation
lease. A stale adapter cannot close a replacement generation's TCP connection.
The network owner retires the provider before resetting its backend, advances
the generation before replacement and binds fresh transport state afterward.
Read drains owned TCP bytes before reporting terminal EOF; a truncated response
cannot become a certificate or signature. Each provider request uses a fresh
connection and closes it when its response completes.

The CSM coordinator claims and copies authentication jobs, starts the appropriate
provider operation, and submits the resulting bytes with the same job token and
epoch. Open backpressure retains the claimed job. A completed reply is retained
when CSM output is busy, without starting another network request or signing the
challenge again. Provider, control, epoch, token and deadline failures clear work
and retire only matching contexts. Stop clears response/job buffers and borrowed
references. The owner serializes these calls with CSM/link and network pumping;
no network operation or crypto operation blocks the touchscreen worker here.

The owner configures the authorized provider endpoint. This binary protocol does
not discover or cryptographically authenticate that server. A real provider must
supply actual authorized coprocessor credentials; the client does not manufacture
or independently validate an MFi credential.

## Independent and native evidence

The Rust reference compiles the unchanged iap2-mfi lib/ncm/server source from
LIVI commit `dc1a302909f754c86be7c3e56bf36871f6aa382b`. Every compiled source is
checked against the previously fetched manifest. Test-only livi-net routing
helpers satisfy that crate's unused networking dependencies; the tested
`server::serve` handler receives explicit Read/Write IO and remains unmodified.
Its fixture coprocessor returns labelled pattern bytes and an explicit failure.
The reference IO deliberately splits reads/writes, exercising read_exact and
write_all in the original handler.

ARM client/IPv6 tests pass16 fault groups and258 wire exchanges against that
handler. They cover partial writes and headers/body, destination retention,
remote failure, invalid/oversized/empty replies, EOF, timeout/wrap, stale epochs,
network-generation isolation, occupied-slot refusal, clear teardown and no
request replay. The CSM/provider coordinator passes another16 fault groups,
including output backpressure, pending-job identity and provider cancellation.

Native CE executes four direct operations: protocol version, a6,000-byte
certificate fixture, a128-byte signature fixture and a deliberate remote error.
Attempting another request after that failure returns the same terminal error
without opening another connection. It then binds fresh control/provider state
and completes two actual CSM certificate/challenge jobs through the network
backend. CSM certificate and response frames contain the exact expected bytes;
a labelled synthetic success notification checks the resulting control state.

The Linux namespace contains only a TAP and loopback. The CE IPv6/TCP stack
exchanges real packets with Linux; the Linux TCP proxy forwards provider request
and response bytes to the unchanged Rust handler through owned host files. The
proxy does not generate certificate/signature responses. This is a real native
TCP transport test with an explicit handler bridge, not a claim that the Rust
handler directly owns the Linux socket.

All six TCP connections close cleanly. The peers agree on269 request bytes and
12,275 response bytes, with two certificate operations, two successful signatures,
one remote failure and one protocol query. Native context guards, request/reply
wiping, slot retirement, provider/control teardown and original-ROM import checks
pass. There are no post-dispatch exceptions. TAP cleanup leaves only loopback.

Reproduce from the workspace root:

```
python carplay-ce/tests/build_mfi_reference.py
python carplay-ce/tests/validate_mfi.py
python carplay-ce/tests/validate_mfi_control.py
python carplay-ce/tests/run_mfi_native.py
python carplay-ce/verify-mfi.py
```

Current native run: `analysis/prototypes/usb-startup/carplay-mfi-1794659464817849800`.
The existing ten-mode USB and standalone CSM checkpoints also remain current and
pass their verifiers; their production inputs were not changed by this backend.

## Remaining receiver work

No real certificate, signature, MFi chip or actual phone authentication was used.
The fixture success state is not cryptographic proof of accessory authentication.
The client and job integration are implemented, but deployment against a valid
credential-bearing provider still requires acceptance.

This native test integrates CSM/provider jobs over TCP. It does not yet combine
the provider network with the native USB/CSM owner in one receiver run. Production
USB ownership/unexpected unplug, actual phone discovery, CarPlay start-session
messages, media/video/audio/touch, normal-app integration and physical car/phone
acceptance remain open. The new modules do not establish a native CarPlay session
or enable factory takeover.
