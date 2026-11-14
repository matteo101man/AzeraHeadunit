# Combined receiver under production USB ownership

The production USB device owner now runs the combined USB/iAP2/CSM/provider
worker in an actual CE client DLL across three connections. Every connection
completes the reference fixture exchange, enters a pending USB read, and is
unplugged. The worker releases its protocol/network state before the removal
callback joins it, retires USB handles and releases the module pin. Reconnect
starts a fresh epoch; the final disconnect unloads the module and disposes its
persistent mutex.

The integration uses the production `ce-owner`, `ce-io`, `ce-usbd-detach`,
`iap-link`, `ce-iap`, `csm`, `csm-control`, `csm-iap`, `mfi-client`, `mfi-ip6`,
`mfi-control`, `receiver-control` and IPv6 backend. The private assembly and
observations are in `tests/ce-receiver-owner-client.c`; the normal headunit app
does not yet load this driver. This exercises actual shared ownership around the
receiver, rather than combining results from separate USB and provider runs.

## Native evidence

Authoritative run:
`analysis/prototypes/usb-startup/receiver-owner-1794668337727989600`.
`build/receiver-owner-tests/checkpoint.json` is checked by
`carplay-ce/verify-receiver-owner.py`.

Each of the three epochs independently passes:

- Reliable USB link establishment, identification and the test peer's fixture
  authentication-success event; one ACK and one data frame deliberately lost
  and recovered.
- Six control messages received, three control replies totaling 6,322 bytes in
  four link fragments, a 6 KB certificate fixture and 128-byte signing challenge.
- Three preserved non-control echoes: 66-byte EA data, an empty file-transfer
  message and a 1,024-byte file-transfer message, totaling 1,090 bytes.
- Two actual provider exchanges over CE IPv6/TCP and an isolated Linux peer,
  against the unchanged Rust mfid handler with a noncredential coprocessor.
- Unplug during a pending read. The IO adapter hands its transfer to the removal
  callback with RETAINED; the worker stops receiver/provider/CSM/link state,
  erases the provider reply cache, closes the network backend and returns before
  USB cleanup. No worker-side native close occurs after handoff.

The independent provider and Linux peers confirm six requests, three certificates
and three signatures, 396 request bytes, 18,402 response bytes, and all six TCP
connections closed. The isolated Linux interface is removed, leaving only lo.
All reference processes stop, private configuration preference/registration is
restored, and no post-dispatch CE exception occurs. The final module/mutex
disposal snapshot passes. Original ROM and the five other emulator executables
remain unchanged.

Provider-client byte counters describe its latest operation, so the final client
snapshot is 131 request/131 response bytes for signing. Cumulative two-job wire
totals are checked by the independent peers (132/6,134 per epoch), not inferred
from that snapshot. The initial native assertion used the wrong counter scope;
it was corrected without changing the required exchanges or three-cycle count.

## Peer and transport boundaries

`build_receiver_owner_peer.py` uses the unchanged hash-pinned Rust link and CSM
engines. Only file-transport cursor initialization changes in the test wrapper;
each USB epoch gets fresh protocol-engine state while host packet filenames
retain continuous counters. The peer router starts the next engine only after
the guest requests its next connection. Both cutovers in this proof have no
leftover packet files to discard. Truncated-message/in-flight-job reconnect is
therefore not established by these clean completed-exchange cutovers.

Provider Ethernet remains a separate emulated channel, not the phone's USB NCM
function. The provider coprocessor and successful authentication event are
explicit test fixtures. No real credential, iPhone, Android, native CarPlay
media session or car hardware was used. Once the full exchange is complete the
private test increases its USB read timeout to hold a pending read for unplug;
this is a lifetime test setting, not a production networking latency policy.

The private ROM is the version-guarded composite HCD RX, USBD early-notification
and HCD active-abort DMA fix, SHA256
`d3a0a144cca692f2a99e11cbbb50da1e77956416b429017c678a1d66a6438b29`.
The DMA leak and its independent raw-read tests remain in
`STATUS-carplay-hcd-abort.md` and the owner checkpoint.

```
python carplay-ce/tests/build_receiver_owner_peer.py
python carplay-ce/tests/run_receiver_owner_native.py --isolated-host
python carplay-ce/verify-receiver-owner.py
```

Run native probes serially. They use an exclusive host lease, owned process
handles and private guest storage. Do not modify pinned source/peer inputs while
the run is live.

Next work includes unplug during a provider operation or partial control message,
shared USB NCM/provider ownership, valid credential/provider acceptance, actual
phone discovery and CarPlay start-session/media/video/audio/touch, plus the normal
headunit application's driver/service lifecycle and physical acceptance.
