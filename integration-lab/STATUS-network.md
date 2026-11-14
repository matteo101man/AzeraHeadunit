# CE network service and touchscreen integration

The standalone replacement app now controls a real CE PPP interface through
`AzeraNetwork.dll`. The service runs dialing away from the UI thread, owns a
private provider/profile, supports Off and reconnect, and joins cleanup on exit.
The optional DLLs are loaded beside the app in a disposable native test share;
they have not been installed on the physical car. A hash-checked local lab bundle
now includes those DLLs, the headunit/phone apps, ESP32 variant and explicit setup
tool. It remains experimental rather than a finished headunit release.

The original-ROM service test connected twice, exchanged an exact 19-byte UDP
echo, obtained `10.77.0.2` through CE's RAS projection API, and removed its
private profile and provider on shutdown. The original-ROM app test connected
through the actual lifecycle DLL and combined USB driver, reported that address
through its read-only status interface, and exchanged the same socket payload.
Touch Off closed the data session. Scan was blocked while connected. Off stayed
inhibited after the radio reported online again and after page navigation.
The app exited normally and both USB workers stopped.

The service proof now injects a Wi-Fi-loss fault at the emulated device's USB
status endpoint. The real combined USB client publishes that fault; the CE
service hangs up, reports `0x21000004`, and closes its serial data session.
Explicit Off/On then negotiates a new connection and passes another exact socket
echo. Private profile/key cleanup still succeeds. This checks recovery through
the original ROM and real driver/service code, without claiming physical RF loss.

The separate `probe-ce-route.py` proof runs the actual lifecycle service against
Linux pppd in a private network namespace. CE's real `gethostbyname` resolves
`headunit.azera.test` to `198.18.0.1` using DNS supplied during PPP negotiation.
A real CE UDP socket exchanges an exact 18-byte payload with that off-subnet
address, confirming that the profile's remote default gateway option is used.
The peer records the A query and echo independently. The socket worker joins,
the service hangs up cleanly, and the peer removes its test address and PPP
interface, leaving only loopback and no routes. No outside interface is present.
This proof uses the serial mapping transport, not the USB controller or ESP32
NAT; those composition and forwarding limits remain explicit.

`phone-bridge/network/test-napt-packets.py` now compiles the exact unmodified
ESP-IDF `ip4_napt.c` used by the firmware, with its real lwIP protocol headers
and checksum code. Ten packet-test groups verify UDP request/reply translation,
remote endpoint filtering, colliding source ports, expiry, disabled UDP
checksums, TCP handshake/data and rejection of unknown flows, ICMP echo/reply,
and disabling NAT on a DOWN interface. Independent Python checksums validate
every translated packet. Allocation, interfaces and timers use host fixtures;
this does not execute the whole firmware, Xtensa runtime or Wi-Fi hardware.

One existing SDK constraint is recorded by an explicit test: a new destination
using the same internal UDP address/port replaces that endpoint's previous
remote mapping. Applications using simultaneous destinations on one UDP socket
can lose older replies. The SDK source remains unchanged. This behavior needs
to be considered before claiming unrestricted network compatibility.

The lifecycle service also has 13 groups of actual ARM DLL failure tests with a
cooperative CE/RAS scheduler. They cover seven preparation/dial failures,
canceling and closing a blocked dial, preserving another service owner or an
existing provider/profile, generation changes, absent/stale/faulted bridge data,
short and permanent mutex contention, explicit retry, partial mapping cleanup,
and registry/profile/deactivation failures. A busy mutex is briefly treated as
unknown; a connection cannot remain reported online after the last observed
bridge heartbeat expires. Failed cleanup is reported instead of discarded.
These scheduler fixtures do not establish physical RAS timing or USB behavior.

## Explicit installation and removal

The original ROM's `usbd.dll` refuses ordinary app loading with error 193.
A small `AZS` stream helper hosted by Device Manager successfully calls the real
registration APIs instead. Discovery confirmed the exact decimal registry match
path `51966_16547_256/255_65_1/Default`. The helper's only operation input is an
install/remove number; it derives the sibling client DLL path internally.

`AzeraNetworkSetup.exe` opens passively and presents centered 330×72-pixel
Install/Remove controls and a centered Close control. A worker creates a newly
owned temporary helper key, activates the helper, calls its fixed IOCTL, closes
the handle, deactivates it and removes the temporary key. Closing during work
waits for that worker. It does not flash hardware or set automatic startup.

The scoped registration has its own ID and persistent path/phase record.
Installation refuses competing settings and checks the client export before
claiming registry state. Removal refuses another path's or malformed ownership
record. Setup also refuses a live service owner or recently active bridge.
An unfinished owned transaction has a removal path; additional injected rollback
failure/crash coverage remains outstanding.

Original-ROM backend proof covers install/repeated install/remove/repeated
remove, wrong owner, competing registration, missing DLL, active bridge mailbox,
malformed record and terminal helper cleanup. Factory HID/storage entries remain
present. Original-ROM GUI proof covers passive launch, rejected orphan release,
gap and drag contacts, actual install/remove touches and clean process exit.
The three setup screens were visually inspected at 800×480.

Run `python phone-bridge/network/package-network.py` to verify the current full
checkpoint and create a new local ZIP. It hashes every payload and reads the
archive back to verify its contents. It contains no pairing keys, Xcode archive,
factory OS dump or automatic flash script. The latest artifact record is
`phone-bridge/network/dist/network-package-validation.json`.

The app test uses an emulated USB controller/device and radio vendor service.
The real CE USB worker exclusively writes its Wi-Fi mailbox. It does not use
two competing writers or feed PPP bytes directly into the CE network mapping.
The separate Linux PPP peer test supplies an independent protocol implementation.

Evidence producers:

- `probe-ce-service.py`: service connect/Off/reconnect/close.
- `../phone-bridge/network/test-ce-service.py`: actual ARM DLL failure scheduling.
- `probe-ce-network-ui.py`: app, service, CE PPP and combined USB path together.
- `probe-ce-route.py`: original CE DNS resolver and off-subnet route via Linux PPP.
- `../phone-bridge/network/test-napt-packets.py`: actual SDK NAT packet translation,
  compiled for the host with real protocol headers and independent checksum checks.
- `refresh-network-native.py`: serial stream, PPP fixture, Linux peer, USB peer
  and service runs, preserving each actual runner through terminal completion.
- `verify-network-checkpoint.py`: current input/artifact checks across those
  reports and the app proof.
- `probe-ce-setup.py` and `probe-ce-setup-ui.py`: real setup helper and touch tool.
- `verify-network-setup.py`: source/binary/proof and screenshot checks.

The screen distinguishes radio association from a connected headunit interface.
It shows missing service, stale status and connection failures separately, with
centered status/IP text and 48-pixel controls. A connected interface does not
establish that external internet access works.

Still unverified: original-ROM physical USB attachment, ESP32 runtime/RF and
NAT packet forwarding, DNS/off-subnet traffic through ESP32 Wi-Fi, Bluetooth/Wi-Fi coexistence,
additional lifecycle failure-path coverage, long-running resource use, and
performance on the actual headunit. The firmware compiles but has not been
flashed. The scoped installer and local bundle are implemented; production
installation/rollback acceptance and the finished release remain unfinished.
The full factory software replacement goal remains active.
