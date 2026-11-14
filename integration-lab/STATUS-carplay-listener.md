# Native CE incoming TCP support — November 14

The existing IPv6 backend supported outbound TCP but could not expose the
receiver endpoint named by a CarPlay start request. `carplay-ce/ip6.c/.h` now
add two bounded listeners, each reserving one of the existing four connection
slots. No extra receive buffers or OS socket shim were added. Listeners bind
only the current interface's preferred link-local address; before duplicate
address detection completes they return WAIT.

New APIs: `cp_ip6_tcp_listen`, `cp_ip6_tcp_unlisten`, `cp_ip6_tcp_peer`.
`CP_TCP_LISTENING` identifies an idle reserved slot. An accepted connection uses
the existing bounded read/write queues. Busy accepts are reset without replacing
the active connection. Close/abort re-arms the reserved slot. Unlisten stops new
accepts while preserving an already accepted connection. Backend stop removes
listeners before aborting connection slots. All APIs use the same serialized
network owner as the existing backend.

Two existing behavior gaps were corrected for reusable incoming connections:

- A peer's receive EOF is a TCP half-close; the receiver can still write its
  remaining response while the PCB is in CLOSE_WAIT.
- Successful close/abort now clears the queued receive counters, so an unread
  suffix cannot be retrieved from the slot after its prior connection retires.
  A close that returns backpressure retains the owned queue.

`tests/run_listener_native.py --isolated-host` builds the production ARM backend
into a private CE helper, verifies its imports against the original ROM, and
boots that ROM. Ethernet frames cross to Linux TCP clients through an isolated
network-namespace TAP. This is a real lwIP/Linux-kernel TCP exchange, not a
mocked socket implementation. Current run:
`analysis/prototypes/usb-startup/carplay-listener-1794670756156126000`.

The test passes six successful connections across two network lifecycles,
56,220 bytes in each direction, two simultaneous listeners, two refused busy
connections, peer-address checks, remote half-close response delivery, listener
re-arm, and unlisten while a connection remains active. All six connections and
Linux worker threads close; deleting the TAP leaves only `lo`. CE reports no
post-dispatch exceptions, and the original ROM remains unchanged.

The unchanged outbound native probe was rerun on the same backend archive:
six UDP echoes and two outbound TCP connections carrying 27,777 bytes pass.
`tests/validate_listener.py` runs the existing ARM Ethernet/UDP/outbound checks,
then checks 128 two-listener pool/reservation lifecycles, including 64 complete
network restarts. It also checks pre-DAD/invalid/busy binds and explicit unread
receive-queue retirement fixtures. Native tests establish interoperability;
ARM fixtures establish boundary and cleanup behavior.

Reproduction, serial native runs:

```
python carplay-ce/build-ip6.py
python carplay-ce/tests/run_listener_native.py --isolated-host
python carplay-ce/tests/run_ip6_native.py --isolated-host
python carplay-ce/tests/validate_listener.py
python carplay-ce/verify-listener.py
```

The strict checkpoint verifies current production source/build hashes, original
ROM, native listener and outbound evidence, ARM producers and recorded counts.
Backend archive SHA256:
`18a64ecddaeef9d9d6dc982005e65f175cbae7c05dbc9d10e632d34e484749a9`.
The private listener helper is 300,544 bytes; its data section spans 289,664
bytes. lwIP remains unmodified at `77dcd25a72509eb83f72b033d219b1d40cd8eb95`
(2.2.1, BSD license).

Still required: connect this listener to the routed session controller and
actual emulated USB-network ownership; have the independent Rust peer decode
the transmitted start request and connect to that advertised endpoint. This
step does not establish a CarPlay session, implement RTSP/media, use real
credentials, run a physical phone, or update the normal application. Older
combined-receiver native proofs cover the prior backend/archive; they do not
prove the newly added listener path.
