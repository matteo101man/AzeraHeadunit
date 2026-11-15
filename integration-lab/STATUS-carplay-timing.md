# CarPlay session timing clock — November 14, 2026

The newer [native UDP owner checkpoint](STATUS-carplay-timing-udp.md) connects
this core to real CE/Linux UDP and tests commit gating, peer filtering and
socket retirement. This page records the earlier clock-only evidence.

The CE port now has an integer CarPlay timing clock, `timing.c/.h`, adapted from
LIVI's timing implementation. This is the clock needed by initial session setup,
which negotiates a timing UDP port and an event TCP port before screen setup.
The source reference is pinned at commit
`64a05b68358db52ed887169143afd5944fd6f1f7`; unchanged reference files and their hashes
are included under `carplay-ce/tests/reference/`. Attribution and the existing
GPL notices continue to apply.

The clock answers the 32-byte timing request, echoes its origin timestamp, and
can issue requests and accept matching replies. It selects the lowest round-trip
delay from two samples, filters updates against an eight-sample delay window,
steps initial/large corrections and slews small corrections by one eighth. All
arithmetic uses bounded integer NTP 32.32 values. There is no floating point,
allocation, hosted socket call or system-clock modification. The context occupies
144 bytes on CE ARM.

The port handles NTP's 2036 era rollover and the monotonic millisecond counter's
rollover using modular differences. Fractional rounding remainders survive
successive ticks, so 1,000 separate one-millisecond ticks advance exactly one NTP
second. It rejects malformed headers, wrong packet sizes, mismatched/expired
origins, negative RTT, excessive skew and ambiguous clock jumps. It retains an
unexpired outbound request rather than silently overwriting it. An excessive
monotonic gap retires the clock so the owner must seed a fresh one.

Validation compares the compiled ARM implementation against 2,083 records from an
independent Python Fraction/integer oracle. Nine groups cover in-place replies,
step/slew, delay rejection, expiry and malformed input, both clock rollovers,
exact tick accumulation, and 500 varied delay/skew samples. The native test runs
the same conversations on the original CE ROM and saves every result for exact
comparison. `verify-timing.py` regenerates the conversations independently and
checks the ARM/native bytes, final erasure, artifact/source hashes, original-ROM
imports and unchanged ROM. Reports are under `carplay-timing/`.

Reproduce:

```powershell
python carplay-ce/tests/validate_timing.py
python carplay-ce/tests/run_timing_native.py --isolated-host
python carplay-ce/verify-timing.py
```

The native test uses explicit timestamps and CE file IO. The timing core is not
yet connected to a UDP owner or the encrypted initial SETUP reply; it does not
advertise a timing port. The next integration requires peer-bound UDP ownership,
per-session socket retirement, an event listener, and full initial-reply commit
gating. Native CE decoding/display, audio/input routing, real accessory
authentication and physical phone/car acceptance remain unfinished. The tested
[USB screen path](STATUS-carplay-usb-screen.md) remains unchanged.
