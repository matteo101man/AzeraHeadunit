# ESP32-S3 PPP USB stream (lab v1)

The separate `firmware` project compiles the existing BLE and Wi-Fi services
unchanged, and adds a PPP server plus IPv4 NAT. It targets the already selected
ESP32-S3 with 8 MiB flash and a 2 MiB app partition. `build-firmware.py` only
builds and stages lab images; it never runs upload or erase commands.

The baseline firmware and the headunit release do not contain this variant.
The combined CE USB worker now connects this protocol to `AzeraNetStream.dll`.
An original-ROM test passes real socket data through its actual ARM DLL and an
emulated USB controller/device. Synthetic and Linux PPP peers remain separate
tests; none executes this ESP32 binary. Wi-Fi RF, physical USB, Xtensa execution, actual
NAT packet forwarding, and dynamic heap/performance are not yet verified.

## Build and test

```powershell
python phone-bridge/network/test-usb-stream.py
python phone-bridge/network/test-network-service.py
python phone-bridge/network/test-usb-client.py
python phone-bridge/network/build-usb-client.py
python phone-bridge/network/test-ce-usb-client.py
python phone-bridge/network/build-firmware.py
python integration-lab/verify-esp32-network-checkpoint.py
```

Build concurrency is bounded to two compiler jobs. The build report pins the
sources before and after compilation, checks the actual PPP/server/NAT/thread
safety configuration, confirms the expected lwIP symbols in the Xtensa ELF,
and records hashes of the staged images. Static RAM size excludes runtime
Wi-Fi, Bluetooth, TCP/IP, and NAT heap allocations.

The service test executes the production C worker in Windows fibers, preserving
its local state across scheduler yields. Core callbacks are separately queued;
stub APIs assert their required thread context. Tests cover session retries,
fragmented CLIENT/CLIENTSERVER preambles, packet forwarding into PPP, NAT
activation, stop/reuse, Wi-Fi loss, unplug, and output backpressure. lwIP APIs
and Wi-Fi status are fixtures in this test; this does not prove real NAT.
The down-interface case follows the installed SDK's behavior: its pointer-based
NAT API refuses a DOWN interface, so cleanup uses the interface-index API before
freeing PPP. The fixture verifies that path and the build pins those SDK sources.

## USB requests

Endpoint-zero vendor/device requests use `wValue = wIndex = 0`. Existing BLE
requests 0x40..0x43 and Wi-Fi controls 0x44..0x46 retain their formats.

| Request | Direction | Bytes | Purpose |
|---|---|---:|---|
| 0x47 | IN | 32 | Stream status |
| 0x48 | OUT | 20 | Start, stop, or acknowledge output |
| 0x49 | OUT | 256 | Enqueue host-to-ESP serial bytes |
| 0x4a | IN | 256 | Peek ESP-to-host serial bytes |

All integer fields are little endian. CRC32 uses the existing bridge's IEEE
CRC implementation. CRC covers all bytes preceding the CRC field. Unused
payload bytes and reserved fields must be zero.

| Command offset | Field |
|---:|---|
| 0 | `AZNC` (4 bytes) |
| 4 | Version 1 |
| 5 | Operation: START=1, STOP=2, ACK=3 |
| 6 | Reserved (2 bytes) |
| 8 | Nonzero session ID (uint32) |
| 12 | Output sequence for ACK; zero for START/STOP (uint32) |
| 16 | CRC32 |

| Data offset | Field |
|---:|---|
| 0 | `AZND` (4 bytes) |
| 4 | Version 1 |
| 5 | Reserved |
| 6 | Payload length, 0..236 (uint16) |
| 8 | Session ID (uint32) |
| 12 | Sequence (uint32), initially zero |
| 16 | Payload, padded to 236 bytes |
| 252 | CRC32 |

PUT requires at least one payload byte. An empty PEEK is valid and requires
no ACK. Input has 16 bounded slots; output holds 8192 raw bytes. The exact
previous PUT is idempotent, even after it has been consumed by PPP. A different
payload at the same sequence, a skipped sequence, or a stale session fails.
A full input queue does not advance the accepted sequence.

A nonempty PEEK remains pinned until its ACK. Appending new output after a
short PEEK cannot change the pending frame or cause the ACK to discard those
new bytes. A duplicate ACK cannot consume another frame. Sequence exhaustion
requires a fresh session, rather than wrapping and accepting old traffic.
Output overflow faults the session instead of silently dropping serial bytes.

| Status offset | Field |
|---:|---|
| 0 | `AZNS` (4 bytes) |
| 4 | Version 1 |
| 5 | STOPPED=0, STARTING=1, LISTENING=2, LINKED=3, FAULT=4 |
| 6 | Flags: Wi-Fi address available=1, NAT configured=2 |
| 7 | Reserved |
| 8 | Current session ID; zero when stopped (uint32) |
| 12 | Next expected PUT sequence (uint32) |
| 16 | Next PEEK sequence (uint32) |
| 20 | Queued output bytes (uint16) |
| 22 | Free input slots (uint16) |
| 24 | Error (uint32) |
| 28 | CRC32 |

NAT status requires a linked PPP interface and Wi-Fi. It does not mean that
internet reachability has been tested. The host should start PPP after the
existing Wi-Fi service reports an address, so IPCP receives that station's
current DNS configuration. Wi-Fi availability changing while linked faults
the session, forcing renegotiation instead of preserving old DNS settings.
Private PPP addresses are currently fixed at 10.77.0.1/10.77.0.2; conflict
handling for overlapping upstream networks remains work to do.

## Session and ownership rules

Start retries with the same active ID do not reset queues. A different session
cannot replace an existing one. STOP finishes PPP close/free before clearing
the context; a new session cannot use the old PCB. Fault cleanup retains its
status until an explicit STOP clears it. Unplug requests cleanup without doing
lwIP work inside the TinyUSB callback. PPP/NAT configuration runs in the TCP/IP
core; incoming bytes use lwIP's thread-safe PPP input API.

The CE worker retains an uncertain PUT until STATUS confirms its
sequence, and ACK repeated PEEKs without redelivering them into CE. Unexpected
session loss or board reset must drop carrier and establish a new CE PPP
session. It must not resume the middle of an old byte stream after reset.

The existing CE USB client (`phone-bridge/ce/driver.c`) owns this device's one
vendor interface. `ce/driver.c` builds a combined variant by delegating attach
to that unchanged source, then starting a network worker with separate persistent
request/DMA buffers and the private NetLock mapping. Reattach waits for both
workers to finish. An unclosed transfer prevents buffer reuse until reboot.
The serial driver publishes data-session close so the worker stops the device
PPP session; closing a metadata handle does not stop the data session. A port
that already existed before USB attach is fenced and must redial.

`AzeraNetworkState` is a lab diagnostic export used to verify worker quiescence.
The private original-ROM test invokes attach using a fixture USBD function table;
it does not prove hardware plug-and-play registration. The combined DLL remains
outside the headunit release until its UI/service and install lifecycle are
integrated and checked.
