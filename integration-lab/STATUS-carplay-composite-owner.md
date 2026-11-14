# Native simultaneous iAP2 and USB NCM — November 14

Shared USB transport now has a positive native CE proof. Unlike the preceding
session-owner test, the guest does not write/read Ethernet frame files. Those
files are exclusively the composite USB host model's peer transport to Linux.
CE uses original USBD/HCD calls, distinct iAP2/NCM/interrupt pipes, production
NCM framing/mailbox, the IPv6 backend and the routed session listener.

Current run:
`analysis/prototypes/usb-startup/composite-owner-1794672355978597900`.
Strict checkpoint: `carplay-ce/build/composite-owner-tests/checkpoint.json`.
Native proof SHA256:
`3e430e5aed4cb4c9246751efba9e1ef24f6e12b736d636a70011161152b405a5`.

The private client discovers NCM from configuration 6 and cross-checks the
native descriptor cache (seven descriptor requests), reads its advertised MAC,
negotiates the NCM alternate setting/format/CRC/input size/filter, then opens
NCM bulk IN 86/OUT 05, interrupt IN 87, and iAP2 bulk IN 85/OUT 04. Negotiation
is performed before any pipes are opened. The production USB owner holds all
three IO contexts and one worker. This ordering was accepted by the original
CE runtime, including negotiation inside the device attach callback.

The worker creates the owned frame mailbox before opening the production NCM
bridge. Notification bytes update the link state and heartbeat. The same worker
pumps NCM frames into/out of the IPv6 mailbox, then drives the existing combined
receiver, authentication provider, session readiness and bound TCP listener.
The first experiment stopped because `preferred()` was called before the first
mailbox pump started IPv6; the corrected initialization pumps once, confirms an
active backend, then waits for duplicate-address detection. The failed run is
preserved at `composite-owner-1794672268699727300` and is not a passing proof.

All three complete reconnect epochs now pass:

- Identification and fixture certificate/challenge response over iAP2, with
  deliberate dropped ACK/data recovered by the unchanged Rust link engine.
- Provider TCP traffic carried over the same USB device's NCM function: six
  provider jobs/connections, 396 request and 18,402 response bytes, all closed.
- Three 98-byte start requests independently decoded by the unchanged Rust CSM
  schema; Linux connects to each decoded address/port over USB NCM, verifies
  513 bytes each way and closes. Total endpoint payload: 1,539 bytes each way.
- Nine other-session echoes, 3,270 bytes, remain ordered alongside control.
- Pending iAP2 read at each unplug; worker clears protocol/listener state,
  stops IPv6 and closes mailbox handles, then the production owner joins and
  retires all three USB IO contexts. Final module and persistent mutex close.

CE NCM/mailbox counters match Linux's 94 transmitted and 108 received Ethernet
frames (individual per-epoch counts are timing-dependent). Notifications report
two link events per epoch and no parser/backend errors. Protocol cursors advance
29/53, 58/106, 87/159 with no discarded positive-test suffixes. All peer processes
and the Linux endpoint worker close; the namespace retains only `lo`. There are
no post-dispatch CE exceptions. Original ROM and all six other emulator
executables are unchanged. The disposable ROM still includes the prior
short-read, notification-order and active-abort DMA fixes.

Reproduction:

```
python carplay-ce/tests/run_composite_owner_native.py --isolated-host
python carplay-ce/tests/validate_ce_ip6_net.py
python carplay-ce/tests/validate_ce_net_ncm.py
python carplay-ce/verify-composite-owner.py
```

Prerequisites are the current composite host/model build, IPv6 archive,
session-owner Rust peer and fixture provider. The verifier checks current source
hashes, exact raw guest records, independent peer results, NCM/IPv6 counters,
absence of Ethernet file paths in compiled guest source, host Ethernet traces,
three-channel cleanup, earlier current ARM listener/routing/receiver reports,
and the freshly rerun 19 IPv6-mailbox / 18 NCM-mailbox fault groups.

This remains a private integration probe, not normal-app integration or a full
CarPlay projection session. Authentication/identity use explicit test values;
the profile still advertises no CarPlay capability. The endpoint echo is a
reachability check, not RTSP, video or audio. Real phone/credential acceptance,
native partial-start/in-flight-provider unplug, attach/negotiation failure
cleanup, network-loss generation coordination and application lifecycle wiring
remain required before promoting this initializer into production. The NCM
bridge's retired storage still contains its IO-context pointer (its opened gate
is cleared); native USB handles themselves are closed and zeroed by the owner.
