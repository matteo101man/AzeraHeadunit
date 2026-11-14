# Native start request and advertised endpoint — November 14

`carplay-ce/session-listener.c/.h` now join the actual IPv6 listening API to the
session readiness controller and the reliable CSM route. The same serialized
receiver/network owner opens the listener before CSM traffic, derives the
advertised address from the preferred interface address, copies the configured
identity/version fields, and binds the route. The IP is not a fixture string
inside this production module. Startup failure rolls back only newly acquired
resources. A changed network-generation lease cannot close replacement-network
listeners/connection slots.

The normal owner pump checks route/session/address/slot lifetime and prepares a
start only after accepted identification, completed authentication and a wired
phone availability offer. Stop retires the owned bridge/session and listener
plus accepted slot. This module does not service RTSP or media and does not
enable identification capabilities by itself.

New native proof:
`analysis/prototypes/usb-startup/session-owner-1794671188710287700`.
It uses the production USB owner, combined receiver, provider transport,
session route/readiness/listener and current IPv6 backend in a private CE DLL.
The private ROM includes the previously tested short-read, early-notification
and active-abort cleanup patches. The normal application is not loaded.

For each of three USB connect/auth/start/endpoint/unplug epochs:

1. Unchanged pinned Rust iAP2 and typed CSM engines exchange identification,
   fixture certificate and challenge/response. One data packet and ACK are
   deliberately lost and recovered.
2. The peer sends authenticated-success followed by a wired availability offer.
   CE sends a 98-byte start request containing its derived link-local address,
   port 7000, explicit lab identifier, empty public-key field and lab source
   version. The reference decoder independently validates these fields and
   exact re-encoding; it publishes the decoded endpoint to the Linux client.
3. A Linux kernel TCP client connects to **that decoded endpoint**, sends 513
   epoch-specific bytes and verifies their complete echo/close. CE waits for
   the peer's success marker before entering its long pending USB read.
4. Physical-model unplug quiesces that read. The worker clears the session,
   listener, protocol and TCP references before the production owner joins and
   closes USB resources. Final DLL/module and persistent mutex disposal pass.

Observed totals: three independently decoded starts; three advertised-endpoint
connections, 1,539 bytes each direction; six provider TCP jobs/connections
(396 request/18,402 response bytes); nine other-session echoes, 3,270 bytes.
Per epoch: seven incoming CSM messages, four replies, 6,420 reply bytes and five
outgoing CSM fragments. The idle listener is re-armed after the echo and then
closed during worker retirement. Network generations advance 1/2/3. The file
transport's protocol cursors advance 28/52, 56/104, 84/156 without discarded
old-epoch suffixes in this positive test. Linux teardown leaves only `lo`;
all reference processes and its endpoint thread close. No post-dispatch CE
exceptions were observed; original ROM and five other emulator hosts match.

`tests/validate_session_listener.py` additionally passes 14 ARM groups for
address derivation, deferred pre-DAD open, identity/port validation, bind failure
rollback, actual route output, repeated stop, changed network lease, failed slot,
lost preferred address and changed address. Network/link calls and auth
readiness are explicit fixtures in these fault tests; native interoperability
is established by the run above.

Reproduce:

```
python carplay-ce/tests/build_session_owner_peer.py
python carplay-ce/tests/validate_session_listener.py
python carplay-ce/tests/run_session_owner_native.py --isolated-host
python carplay-ce/verify-session-owner.py
```

The strict verifier checks current source/build hashes, raw CE records,
independent Rust records, advertised endpoint and Linux completion records,
owner cleanup, current ARM routing/readiness/receiver reports and native
listener/outbound checkpoints. The native report SHA256 is
`5f04f504ec4b4fa097e796f6ae261c57e962bdac25e17aa3d8b340700a0d1250`.

This is a start-message/endpoint proof, **not an established CarPlay projection
session**. The identity still advertises no CarPlay support; this explicit lab
peer exercises the experimental path despite that. Authentication uses test
bytes, not real credentials. Provider and projection Ethernet use a separate
isolated TAP channel, not shared USB NCM. Real phone discovery/authentication,
USB-network integration, RTSP/security/media/touch, native cancellation during
in-flight jobs/partial starts and normal-app integration remain unfinished.
The small echo is a private endpoint reachability test, not a media backend.
