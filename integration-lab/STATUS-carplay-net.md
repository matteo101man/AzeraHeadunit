# Native CE Ethernet/IP attachment

`carplay-ce/ce-net.c/.h` implement a software Ethernet miniport for the original
Azera ROM's NDIS4 ABI. It registers through normal NDS0 IOCTLs; no original NDIS
or TCP/IP image is patched. Native runtime testing proves TCP/IP binds to it,
generates ARP and UDP Ethernet packets, and accepts replies through its receive
path. Link-down and link-up indications reach the real stack; another UDP
exchange succeeds after recovery. Deregistration joins the receive worker,
releases packet/buffer pools and removes the private lab registry keys.

This records the OS-facing network adapter portion. The later
`STATUS-carplay-ncm-ip.md` now proves it connected to the USB NCM worker.
The earlier standalone native test here uses a synthetic Ethernet peer
with private static lab addresses 198.18.7.2/24 and 198.18.7.1. It does not prove
a phone-assigned address, iAP2, accessory authentication or CarPlay media.

## Implementation and ownership

The enclosing device owner creates a named 48,728-byte mapping, mutex and event
before registering the adapter. The mapping contains two bounded 16-frame
queues with owned copies, negotiated MAC, epoch, online flag and heartbeat.
Maximum Ethernet frame length is 1,514 bytes (1,500-byte IP MTU). No NDIS or USB
pointer crosses the process boundary. Full/busy sends return an explicit error;
they are never reported as successful or retained as pending NDIS packets.

Receive indications use original NDIS packet/buffer allocations and
NDIS_STATUS_RESOURCES so protocols copy synchronously. One worker drains queued
frames after a coalesced event, yields after a full batch, and joins before any
buffer is freed. The worker serializes receives and implements directed,
broadcast, multicast and promiscuous destination filters. OID lengths, versions,
packet sizes and byte counts are explicit. The conservative nominal link speed
is not a throughput measurement.

A missing owner heartbeat for more than three seconds or an epoch mismatch
makes the link unavailable. This heartbeat measures the local USB worker's
liveness; it does not replace CDC notification semantics. In particular, a
silent CDC notification pipe remains normal. A new USB device epoch requires
deregistering and rebuilding the adapter; it cannot inherit old queued frames.
The enclosing USB driver's whole-device stop/detach lifetime is still required.

No normal app integration or autorun installation is present. The probe requires
its private emulator marker and refuses to overwrite pre-existing lab keys.
It creates only Comm\\AzeraNcmLab and Comm\\AzeraNcmLab1. It leaves global TCP/IP
configuration alone and proves cleanup on successful deregistration.

## ABI evidence

The read-only original ndis.dll corpus is under
`analysis/carplay-research/ce-ndis/corpus/ndis.dll/functions/`. The exporter records
695 functions, including the following relevant implementations:

- C04BDE90: NDIS4 characteristics are 72 bytes; NDIS5/5.1 differ.
- C04C1694: CE wrapper initialization takes three arguments and a CE Unicode string.
- C04BBA08: miniport context/attributes, including deserialized flag 0x20.
- C04BCA20: the CE receive packet callback is at miniport offset 0x108.
- C04B3FA8: CE buffer descriptors are next/data/length, not desktop MDLs.
- C04B7600: packet status uses the original API rather than an invented OOB offset.
- C04B5F34: native registration/deregistration IOCTLs are 0x170026/0x17002a.

This is a ROM-specific port, not a generic driver for arbitrary Windows builds.
Public interface references: Microsoft's
[CE adapter registration](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms904133(v=msdn.10)),
[CE DriverEntry](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/aa447730(v=msdn.10))
and [CE miniport query](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/aa447849(v=msdn.10)).

## Reproduce and scope

Run, in order:

```
python carplay-ce/tests/validate_ce_net.py
python carplay-ce/tests/run_ce_net_native.py
python carplay-ce/verify-net.py
```

The ARM suite checks 500 independent queue operations, wrap, capacity, malformed
lengths/chains, scatter/gather copying, full/busy/abandoned locks, heartbeat and
epoch failure, OID buffer sentinels, destination filtering and batch receive
drain/stop behavior. Mutex/time/indication APIs are explicit fixtures there.

The native suite executes the production DLL in the original ROM's loader,
NDIS and TCP/IP stack. ARP/UDP peer replies are synthetic. It rejects every
exception after the probe's autorun dispatch, including kernel-process faults.
The ROM's earlier unrelated udevice boot exceptions are recorded separately.
`carplay-ce/build/net-tests/checkpoint.json` records current pinned evidence.

The later USB integration proof connects these queues to negotiated NCM framing
and owned USB IO and exercises CE sockets over the private controller. Phone IP
configuration/discovery, iAP2/authentication/media and physical tests remain open.
