# CarPlay timing over native CE UDP — November 14, 2026

The newer [initial-session checkpoint](STATUS-carplay-initial-session.md)
binds this timing owner to encrypted SETUP alongside events and screen. This
page retains the earlier standalone UDP proof; its pending-integration statements
describe that proof's scope.

The integer timing clock now has a serialized UDP owner in `timing-ip6.c/.h`.
It reserves a bounded lwIP UDP slot and accepts an explicit phone address from
the future authenticated session owner. It copies configuration and retains a
network generation lease so stale cleanup cannot touch a replacement socket.
The owner is 1,736 bytes on ARM, including a full-size bounded receive buffer.

Preparation reserves the socket but neither reads nor sends timing data. A
one-time commit enables traffic; preparation expires after ten seconds. This is
the gate the initial encrypted SETUP handler will call only after its whole
reply has entered the transport send queue. That RTSP binding is still pending.

Configured phone address and source-port checks run before clock processing.
If the offer has no phone timing port, the owner only answers requests from the
configured address and does not drive synchronization. A blocked send retains
one 32-byte packet, pauses reads and retries for at most one second. Expired
timestamps are discarded. Fatal IO or stale generation stops the clock and
erases payload, peer and lease state. The owner never changes the OS clock.

The lwIP wrapper also gains idempotent `cp_ip6_udp_close`. It removes the PCB and
erases queued payload/peer state. An ARM test queues an unread datagram, closes
and reopens the same slot/port, then verifies that only a fresh packet can be
read. Closing after network stop also succeeds.

Validation:

- Ten ARM groups run the real timing clock/owner with fault-injected UDP calls.
  They cover commit/timeout, peer checks, answer-only mode, blocked send retry
  and expiry, synchronization, malformed input, fatal IO, idempotent stop,
  allocation failures and replacement-generation safety.
- A native test runs the owner and real lwIP UDP on the original CE ROM against
  an independent Linux kernel UDP peer. Two successive socket lifetimes share
  one active CE network interface. Six receiver queries get matching replies;
  four phone queries get answers; six wrong-port/address/malformed packets are
  rejected. Each socket's port can be rebound immediately after cleanup.
- A phone request sent before commit is held until the owner commits. The second
  lifetime fills the real 16-frame transmit queue, retains one unsent timing
  request and shuts down. Its clock, pending packet, peer and lease erase before
  the UDP slot is reopened. The synthetic future tick used for this final queue
  exercise is explicit fixture time; this is not a clock-accuracy measurement.
- Independent verification checks the live packet transcript, all request/reply
  origins, native counters/cleanup, source/artifact hashes and unchanged ROM.
  It also rechecks the earlier independent clock oracle and refreshed native
  IPv6/TCP/UDP regression. The affected control/media/listener ARM proofs are
  rebuilt against the current network header.
- A fresh combined service/UI/USB screen regression also passes against this
  network backend: one enrollment, two trusted reconnects, 29 RTSP requests,
  18 authenticated H.264 frames with matching decoded pixels, and unplug with
  a borrowed seventh frame and live control. Updated reports remain under
  `carplay-usb-screen/`. This is a separate regression, not USB timing coverage.

Reports are under `carplay-timing-udp/`. Reproduce:

```powershell
python carplay-ce/build-ip6.py
python carplay-ce/tests/validate_timing_ip6.py
python carplay-ce/tests/run_timing_ip6_native.py --isolated-host
python carplay-ce/verify-timing-ip6.py
```

The independent UDP phone is configured explicitly and supplies synthetic clock
offsets. It has not paired in this proof. The Ethernet bridge is used for this
test; timing has not yet been combined with USB or the initial session SETUP.
The event listener, initial session dispatcher, native CE video/audio/input,
actual accessory authentication and physical iPhone/car acceptance remain
unfinished. No timing capability is advertised in the production UI.
