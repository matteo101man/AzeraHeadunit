# IPv6/TCP/UDP through native CE USB NCM

All eight native regression modes and the combined source-pinned verifier pass.
The expected unchanged-HCD short-read failure is retained at
`analysis/prototypes/usb-startup/carplay-hcd-1794653131686426900`.
That last comparison leaves the private host on original ROM bytes.

The receiver IPv6 backend is now connected to the production NCM mailbox and
USB IO. Native CE exchanges IPv6 traffic with a real Linux kernel peer through
the isolated MUSB controller, original USBD and the emulator-only receive-fixed
HCD. Ethernet frames are forwarded by the host controller model, rather than
directly by the CE probe or by a synthetic TCP responder.

Current native integration run:
`analysis/prototypes/usb-startup/carplay-hcd-1794652925031048000`.
Private USB host SHA256:
`517af8fc1a2ce076c621285761a926943afa4e488108dd5c2a3cf1f5cbce4eef`.
Current proof: `analysis/emulator-tools/carplay-usb/build/native-ncm-ip6-validation.json`.
The combined gate is `build/checkpoint.json` in that same lab.

## Implemented path

`carplay-ce/ce-ip6-net.c/.h` are the exclusive IPv6 client of the bounded
NCM Ethernet mailbox. The owner supplies the mapping, mutex, USB epoch and OS
randomness. The client validates MAC/epoch/header/heartbeat, starts the IPv6
backend, drains received frames and copies outgoing frames into the transport
queue. It preserves frames when allocation or queue capacity causes
backpressure. The NCM worker owns the link/heartbeat fields; the client does not
pretend that a stopped USB worker is online.

CDC link-down retires the IPv6 interface and pending frames. Link-up creates a
fresh backend generation, performs DAD again and requires new UDP/TCP endpoints.
A stale epoch or changed MAC refuses further processing. Terminal stop clears
borrowed mapping/mutex references so no later step can restart against storage
the owner has released. Do not attach the earlier NDIS IPv4 adapter as a second
consumer of this same mailbox.

The native test verifies descriptor discovery, class negotiation and reported
MAC retrieval before starting the IPv6 client. It passes EUI-64 address checks,
duplicate-address detection, IPv6 neighbour discovery, three UDP sizes (1, 17,
1452 bytes) and a 20,000-byte TCP echo spanning multiple windows. It then sends
actual CDC down/up notifications, waits for automatic backend retirement and
restart, repeats the UDP tests and completes a 7,777-byte TCP echo.

Linux confirms six UDP echoes, two TCP connections, 27,777 exact TCP payload
bytes and two orderly closes. Cleanup stops IPv6, closes NCM bulk/interrupt IO
with no pending transfers, disconnects the emulated USB device and restores the
private registry state. The isolated Linux TAP disappears, leaving only the
namespace's original loopback interface. No post-connect CE exception occurs.

The initial integration probe queried the IPv6 address immediately after
binding, before taking its first transport step. That run correctly failed
before transmitting. The probe now performs its initial step before checking
DAD readiness. The failed run remains under
`carplay-hcd-1794652322676324600`.

## Verification

The 19-invariant ARM adapter suite checks retained RX retries, queue saturation
without output loss, link/heartbeat retirement, restart generations, stale
epoch/MAC refusal, busy/abandoned mutexes, unchanged transport link ownership and
terminal-stop references. Core/mutex APIs are explicit fixtures in that suite;
actual IPv6/TCP execution belongs to the native Linux test above.

The controller model passes 4269 checks, including optional Ethernet forwarding,
injected-frame NTB packing, full-queue backpressure and link-down refusal. A full
IN queue still permits independent OUT traffic. Lifecycle messages remain in
the log after the packet-trace limit, so the final gate can verify link events
instead of silently losing them during larger TCP tests. The
eight native regression modes also cover IPv4 NCM, NCM framing/notifications,
enumeration, exposure/reset, known-length bulk, the candidate receive fix and
the expected original-HCD short-read failure.

```
python carplay-ce/tests/validate_ce_ip6_net.py
python analysis/emulator-tools/carplay-usb/test_model.py
python analysis/emulator-tools/build-carplay-usb-host.py
python analysis/emulator-tools/carplay-usb/run_regressions.py
```

To run only this integration mode after building the existing IPv6 archive:

```
python analysis/emulator-tools/carplay-usb/run_native.py --ncm-ip6
```

The IPv6 archive is built with `carplay-ce/build-ip6.py`; its original standalone
Linux and ARM evidence remains in `STATUS-carplay-ipv6.md`. The current mode
uses the same unmodified lwIP archive and native CeGenRandom provider.

## Remaining receiver work

The USB device and descriptors are synthetic; Linux supplies the real IPv6/TCP
peer. This verifies the requested transport port's IPv6 path, not an actual
iPhone or CarPlay session. The original ROM still lacks IPv6 Winsock support;
the receiver uses its own backend. The receive fix is only in disposable
emulator ROM copies, and the five other emulator hosts remain unchanged.

Actual iPhone service discovery/addressing, iAP2 control sessions, a valid
accessory authentication provider, video decoding, audio/touch routing, the
enclosing production USB owner and unexpected unplug with pending transfers
remain incomplete. Nothing was flashed or installed on a physical vehicle.

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI).
Retain `carplay-ce/LICENSE`, `NOTICE` and lwIP's `COPYING` for distributions.
