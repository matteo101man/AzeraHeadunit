# Direct navigation event routing

Original UComH MCU dispatcher `0x215E0` explicitly forwards E0:DE and 60:7E
to process 60 (navigation). It also forwards function 59 from devices 71, 81
and 82 there. The destination helper `0x1CD14` resolves the registered window
and passes the unchanged packet to `0x1B844` for COPYDATA delivery. These are
packet-routing contracts. Their complete button and audio meanings are not
established by destination selection alone.

`runtime/nav-route.c` copies those five packet classes to the existing bounded
legacy output queue. It validates declared length, requires a trusted MCU origin
and an existing navigation registration, and preserves queue contents on refusal
or saturation. It does not route adjacent functions, decode opaque payloads,
send back to hardware, or infer foreground/audio authority. Disconnect clears
both the registry and queued events.

`gm_nav_mcu` is a private controller-worker entry. Application COPYDATA admission
still refuses ordinary packets, including bytes that resemble these MCU events.
The existing sender checks the borrowed retained-process handle and live window
PID again before delivery, waits at most one second, and records unknown outcomes
without retry. A submitted send is not confirmation of navigation behavior.

`validate-nav-route.py` compares the production ARM route output to the original
ARM dispatcher and serializer, using OS lock/log, destination lookup and send
fixtures. It covers all five routes at lengths 3, 4, 7 and 257, all 256 device
IDs for function 59, malformed lengths, untrusted origin, absent destination,
queue saturation, payload copying and disconnect. The routing module does not
claim every original dispatcher branch or physical-input acceptance.

The original-ROM probe retains the original navigation registration/introduction
test and separately sends the five routes to a synthetic exact-byte recipient
window. Factory navigation receives only its established introduction packets.
This tests the CE sender and copied payloads, without claiming factory button
behavior from invented input. The main app does not yet launch retained
navigation or wire this module to its live MCU worker; that integration and
full navigation prompts, foreground/display control, and audio arbitration are
still required before takeover can be enabled. Exact-byte receiver counts are
written, flushed and closed in the completion file before the host's stop marker;
the debug UART may still contain buffered output at that point. The first run's
missing final debug marker remains archived as a failed host-verification run.
