# CE / ESP32 IP network prototype

This isolated prototype is not included in the headunit release or installed on
the car. It activates a new `AZN1:` stream device in a disposable boot of the
recovered factory CE ROM. It does not open, replace, or reconfigure OEM COM ports.
The production phone bridge, Wi-Fi controls, and headunit UI remain separate.

## Run

From the workspace root, with no other CE native runner active:

```powershell
python phone-bridge/network/build-stream.py
python phone-bridge/network/build-usb-client.py
python phone-bridge/network/build-service.py
python phone-bridge/network/build-setup.py
python phone-bridge/network/test-ce-service.py
python phone-bridge/network/test-napt-packets.py
python integration-lab/probe-ce-stream.py
python integration-lab/probe-ce-stream.py --dial
python integration-lab/probe-ce-stream.py --linux-peer
python integration-lab/probe-ce-stream.py --usb-peer
python integration-lab/probe-ce-service.py
python integration-lab/probe-ce-network-ui.py
python integration-lab/probe-ce-route.py
python integration-lab/probe-ce-setup.py
python integration-lab/probe-ce-setup-ui.py
python integration-lab/verify-network-checkpoint.py
```

The runner holds the existing native-host lease, uses a unique fixture directory,
and waits for an atomic guest completion marker. Every fixture retains its staged
sources, binary, native output, and validation report. Latest reports are
`integration-lab/ce-stream-probe.json`, `integration-lab/ce-ppp-dial-probe.json`,
`integration-lab/ce-ppp-linux-probe.json`, and `integration-lab/ce-ppp-usb-probe.json`.
Basic exit zero checks serial
interoperability and private RAS profile lifecycle. Dial tests additionally
require a connected session and an exact UDP socket round trip. The Linux mode
also requires graceful peer cleanup with no remaining test interface.

`probe-ce-route.py` separately runs the real lifecycle DLL and original-ROM
resolver/socket APIs with `linux-route-peer.py`. The DNS server offered in IPCP
resolves `headunit.azera.test` to `198.18.0.1`, and an exact 18-byte UDP echo
reaches that address outside the `10.77.0.1/.2` PPP link. The profile readback
confirms remote default gateway option `0x10`. Linux records the actual A query
and echo independently, then removes its test address and PPP interface. The
private namespace has no outside interface; this checks CE routing and DNS,
not ESP32 NAT or public internet access. The report is
`integration-lab/network-route-native-validation.json`.

Linux mode uses the existing `VPhoneLab` WSL distro with Ubuntu's `ppp` and
`iproute2` packages installed. `unshare -n` creates a separate network namespace;
the peer has no external network interface, default route, NAT, or forwarding.
It does not start the iPhone VM. Raw serial data crosses bounded, sequenced files
in the run's private emulator share. These files emulate a serial transport;
they are not the future USB implementation.

## What is actually verified

The real CE device manager loads the ARM DLL. Actual `CreateFile`, byte IO,
configuration, timeouts, modem status, event masks, event delivery, queue queries,
purge, break, and flow-control APIs work against it. CE RAS enumerates a new
direct device named **Azera ESP32 PPP** alongside the two original devices.

A private `AzeraNetLabPPP` profile is created only after name validation. Its
3472-byte CE RASENTRY reads back exactly and is deleted before device cleanup.
No factory phone-book entry is edited. Native calls confirmed IPv4's CE
protocol bit is `4`; the desktop value `0x8000` is normalized away by this ROM.
The DLL resets event-mask and paused-transmit state when a data session reopens.

The real Unimodem provider requires a zero-access query handle while its data
handle is open. Rejecting this produced RAS error 633. Supporting that query
handle separately lets the original RAS stack complete the `CLIENT` /
`CLIENTSERVER` preamble and exchange actual LCP and IPCP frames with the test
peer. The peer validates frame FCS, negotiates address/protocol compression,
offers `10.77.0.2` to CE and `10.77.0.1` to the peer, and rejects unsupported
IPCP options. Both directions of LCP/IPCP configuration are acknowledged.

The original IP stack emits DHCPINFORM packets after IPCP. Initial runs ended
with RAS error **619**, including against independent Linux pppd. Ghidra analysis
identified the cause: Unimodem uses the query handle to monitor carrier events,
while AsyncMac uses the data handle to monitor receive events. A shared event
mask and rejection of query-handle waits caused a spurious hangup. Each handle
now has an independent mask, modem snapshot, and lifetime. Closing one query
handle does not close or cancel the data handle. Query contexts are bounded to
16 and carry generation identifiers to reject closed/reused handles.

With that fix, native `RasDial` returns zero, `RasGetConnectStatus` reports
`RASCS_Connected` (8192) with error zero, and Linux confirms both endpoint
addresses. The native probe dynamically loads this ROM's `ws2.dll`, sends
`Azera PPP UDP proof` to `10.77.0.1:45123`, and receives all 19 bytes from that
same endpoint. Linux independently records and echoes that exact payload.
`SO_RCVTIMEO` returned WSAENOPROTOOPT (10042) on this CE image; the probe uses
`select` with a bounded timeout instead. No host-side socket substitutes for
the CE socket. RAS is hung up and the probe worker is joined before teardown.

Serial read behavior now includes total-timeout multipliers, interval timeouts,
immediate polling, and cancellation. Transmit-empty events are latched after a
write drains rather than reported continuously while idle. Reported COMMPROP
fields describe the bounded virtual port rather than placeholder byte offsets.

The combined `AzeraBridgeNet.dll` now connects that serial mapping to the
sequenced USB protocol. The original-ROM `--usb-peer` test loads this actual
ARM DLL, starts its BLE/Wi-Fi and network workers, and passes the real CE socket
round trip through its vendor transfers. The test does not pump raw bytes
directly between CE's mapping and the peer. It verifies both workers are active
and become quiescent after detach. USB controller/device functions and the
remote PPP peer are fixtures; physical controller enumeration and the ESP32
runtime are not part of that proof.

`test-usb-client.py` runs 11 client reliability cases on host and compiled ARM.
`test-ce-usb-client.py` runs 12 cases against the combined ARM DLL, including
lost PUT/ACK completion, an abort that completes, stuck abort, failed close with
retained DMA memory, corrupt data, legacy bridge fallback with BLE continuing,
mapping/thread failure, and fencing a port that predates reattach.

## Work remaining

Integrate the now-proven CE IP path with an ESP32 transport and Wi-Fi routing
before exposing it as a working internet connection in the headunit app.
`ppp-fixture.h` remains a deliberately limited synthetic peer, not a production
IP stack; the independent Linux test avoids relying on that peer alone.

A separate ESP32-S3 firmware variant now implements sequenced USB framing,
PPP server mode, and Wi-Fi NAT. It compiles and its service/ownership logic
passes controlled scheduler fixtures. See [USB stream](USB-STREAM.md) for its
protocol and exact test limits. It is not included in the shipping firmware.
The [SDK packet tests](SDK-NAPT-PACKETS.md) additionally execute the unmodified
firmware NAT implementation on the host with real protocol headers and
independent checksum checks. This is a separate proof from complete firmware
forwarding or physical Wi-Fi, and records the SDK's UDP endpoint reuse limit.

The CE USB worker is implemented and its framed path works under the original
ROM with an emulated controller/device. The headunit Wi-Fi screen now loads an
optional `AzeraNetwork.dll` beside `GMarket.exe`. That service loads the sibling
`AzeraNetStream.dll`, creates only its private AZN1 provider and RAS profile,
and performs synchronous RAS dialing on a separate worker. The UI thread never
waits on RAS or USB. Off inhibits reconnection until an explicit Join; bridge
generations fence an older connection. Shutdown waits for dial completion,
hangup, provider deactivation and removal of the private profile/key.

`integration-lab/probe-ce-service.py` verifies connect, exact socket echo, Off,
same-generation reconnect and terminal cleanup on the original ROM. It also
injects an `AU_ERR_WIFI` fault at the emulated USB device, verifies that the real
USB client and CE service close the connection and report `0x21000004`, and
requires an Off/On retry plus a fresh exact socket echo to recover.
`test-ce-service.py` executes the actual ARM DLL in a cooperative scheduler
with CE/RAS boundary fixtures, covering startup failures, ownership, blocked
dial cancellation, bridge heartbeat/lock expiry, retry and cleanup errors.
`integration-lab/probe-ce-network-ui.py` verifies the actual app, lifecycle DLL,
original CE PPP stack and combined USB DLL together. The emulated controller
implements radio vendor requests; only the real USB worker writes Wi-Fi status.
It checks the displayed headunit IP via the app's read-only discovery interface,
socket echo, blocked Scan while connected, touch Off, retained Off inhibition
after radio status changes and page navigation, and joined process shutdown.

The screen distinguishes Wi-Fi association from a working CE network interface.
It reports missing service, stale status and RAS failures, and does not claim
external internet access. The negotiated address comes from CE
[RasGetProjectionInfo/RASPPPIP](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms897110(v=msdn.10)),
using the original ROM's `RasGetProjectionInfoW` export.

The scoped installer and a hash-checked local lab bundle are now implemented.
See [bundle contents and setup behavior](PACKAGE-README.md). The actual installer
helper and touchscreen tool pass install/remove and refusal cases on the
original ROM. Production deployment and rollback acceptance remain unfinished.
No physical
USB, Wi-Fi RF, real NAT packet forwarding, or car network test has been performed.
Those gaps remain explicit in release readiness checks.

The private mapping is bounded (17200 bytes) and serialized by
`AzeraBridgeLab.NetLock.v1`. Handles and the driver module remain pinned until
the disposable CE boot ends, avoiding unload of code while native callers may
still be completing. Lifecycle failure-path hardening, performance, USB transport
recovery, and real-board testing still need work before deployment.

## ABI references

- [Microsoft CE RASENTRY](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/aa450836(v=msdn.10))
- [Microsoft CE RasGetEntryProperties](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms897105(v=msdn.10))
- [Microsoft CE RasDial](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/aa450834(v=msdn.10))
- Original ROM `coredll.dll` and `ppp.dll` wrappers provide independent local
  evidence for the 1464-byte dial parameters and 3472-byte entry layout.
- Numeric serial IOCTLs are checked by actual CE API calls rather than assumed
  from desktop Windows definitions.
- [Microsoft CE COMMTIMEOUTS](https://learn.microsoft.com/en-us/previous-versions/ms938944(v=msdn.10))
- [Linux pppd manual](https://ppp.samba.org/pppd.html)
- Read-only Ghidra corpus: `re/corpus/unimodem.dll/functions/c05a5604.c`
  (carrier monitor), `re/corpus/asyncmac.dll/functions/c03c321c.c`
  (serial receive worker), and `re/corpus/ppp.dll/functions/c03b3a48.c`
  (network notification/error dispatch). Decompiled output is approximate;
  native regression and socket results are the behavioral evidence.
- Reproduce the isolated corpus with `python phone-bridge/network/analyze-network.py`.
  Tool paths are checked against the already installed workspace Ghidra/JDK;
  original ROM files are not modified. `re/run-validation.json` retains commands
  and per-module results, and `re/inputs` retains source hashes.
