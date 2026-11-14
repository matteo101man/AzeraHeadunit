# NCM reported MAC and interrupt link status

Current six-mode native regression and final USB verifier passed. Current NCM
MAC/notification run:
`analysis/prototypes/usb-startup/carplay-hcd-1794647574347934000`.
The unchanged-ROM comparison still reproduces the old short-read failure at
`carplay-hcd-1794647687927832100`. Current USB checkpoint:
`analysis/emulator-tools/carplay-usb/build/checkpoint.json`.
Isolated host SHA256:
`51e6cf44972a396c33ed8afcb912a62160a5ee4efec223421e4e471122fe12cd`.

The separate shared-IO runtime regression also passed on the original ROM:
`analysis/prototypes/usb-startup/carplay-io-1794647769607592400`.
`carplay-ce/verify-io.py` passes its refreshed16 ARM case groups,40 write vectors
and15 native runtime checks, retaining the69,884-byte context. Its USB API calls
are fixtures; actual original-HCD interrupt evidence is the NCM run above. The
original ROM and current normal UI executable hashes remain unchanged, and the
private USB host is left on original ROM bytes after the comparison tests.

`carplay-ce/ncm-link.c/.h` add reported-MAC validation and bounded CDC link
notification state. MAC parsing accepts12 ASCII hexadecimal UTF16LE digits and
one optional trailing NUL, rejects zero/multicast addresses, and chooses an
advertised language (0409 if present, otherwise the first advertised language).
`ce-ncm-mac.c/.h` read the actual language list and MAC string through owned CE
control transfers. If the descriptor has no string and explicitly advertises
GET_NET_ADDRESS, they can read the six-byte class response instead. They do not
invent an address, write NET_ADDRESS or publish a partial address after errors.
The direct class fallback is ARM-fixture tested; native coverage uses the string.

The notification state accepts interface/epoch-matched NETWORK_CONNECTION and
CONNECTION_SPEED_CHANGE reports. It assembles up to16 bytes across interrupt
packets, handles multiple messages, ignores bounded unknown notifications and
rejects stale epochs. Each feed commits atomically. Malformed messages clear
known status; incomplete messages expire after1000ms, with tick-count wrap
handled. A read timeout on an idle notification channel leaves established
status intact because CDC notifications report changes rather than heartbeats.
Link-down clears speeds. State remains distinct from USB setup readiness and
from whether an Ethernet/IP/CarPlay session has been established.

`ce-io.c/.h` now support a dedicated interrupt IN mode through original CE
USB_FUNCS index30 (original usbd.dll VA C0632A28). It reuses the owned buffer,
cancel/abort/close/retention machinery; failed reads publish no bytes. Bulk reads
and writes refuse interrupt mode and vice versa. The context ABI remains69,884
bytes. A device owner must coordinate these separate contexts before handles
can disappear on unplug; pending-detach ownership remains unfinished.

ARM evidence:

- `tests/validate_ncm_link.py`:400 reported-MAC vectors, language/error/fallback
  controls, every speed-fragment boundary, epoch/reset/tick-wrap cases, atomic
  refusal, notification silence, unknown reports and600 notification mutations.
- `tests/validate_ce_interrupt.py`: dedicated function30 routing and endpoint
  validation, mode crossover, bounded reads, timeout/status/USB/count failures,
  unresolved abort/closure and explicit reaping. It also reruns the original
  owned-IO suite (16 case groups,40 write vectors).
- Original table address is checked from the owner's actual usbd.dll, not a
  desktop USB API assumption. These ARM suites use explicit USB API fixtures.

First terminal native pass:
`analysis/prototypes/usb-startup/carplay-hcd-1794647461204706100/validation.json`.
The native lab now uses discovered descriptors to read MAC02:A0:B0:C0:D0:E0,
selecting language0409 via two real USB control transfers. A separate context
opens notification endpoint87 through original IssueInterruptTransfer. It reads
link-up and a speed notification deliberately split into header/payload packets,
then times out on an empty notification queue without publishing data or marking
the link down. The data and interrupt pipes stay open together while the normal
12 NTB16 data frame tests, empty data timeout and recovery run. The host stack
assigns bulk IN to local endpoint2 while the notification uses local endpoint1;
the peer still addresses data86/05 and notification87.

After frame tests, the private peer-control channel emits an actual synthetic
link-down notification. Native CE receives/parses it, clears the known speeds,
and closes both contexts with no pending handles. The peer's480,000,000 and
12,000,000bps reports are synthetic protocol values, not measured throughput.
No physical phone/link is claimed. The peer control is an emulator-only file
command, not a USB vendor request added to the production receiver.

Native results: MAC success, notification bind/open success, three parsed events,
one partial message, five interrupt reads including the empty timeout, zero
parser errors, preserved up-state after timeout, confirmed later down-state and
clean closure. There are no private/post-connect exceptions or fatal errors.
The separate receive-fixed ROM is used for the test; original firmware and the
normal app/hosts are preserved. The native lab does not test simultaneous pending
bulk/interrupt requests, real throughput, hostile native notifications or unplug
with pending transfers. Those boundaries are not implied by the positive result.

Reproduce from the root:

```
python carplay-ce/tests/validate_ncm_link.py
python carplay-ce/tests/validate_ce_interrupt.py
python analysis/emulator-tools/carplay-usb/run_native.py --ncm
python analysis/emulator-tools/carplay-usb/run_regressions.py
```

Reports: `carplay-ce/build/ncm-link-tests/validation.json`,
`carplay-ce/build/interrupt-tests/validation.json` and the current native USB
checkpoint under `analysis/emulator-tools/carplay-usb/build/`.
The isolated controller now passes1,228 standalone register/packet checks.

Still required: complete device/module/worker ownership and pending unplug,
Ethernet/IP attachment and addressing, iAP2/authentication, AirPlay/media/input
backends, phone coupling, measured performance and physical acceptance. The
normal headunit app is not yet connected to this NCM state component.

Primary API/field references:
https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms923262(v=msdn.10)
https://github.com/torvalds/linux/blob/v6.12/include/uapi/linux/usb/cdc.h
Pinned receiver setup/MAC context:
`analysis/carplay-research/livi/native/crates/iap2-usbmux/src/ncm/mod.rs`.

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI).
Retain `carplay-ce/LICENSE`, `NOTICE` and legal/About attribution at integration.
