# iAP2 link over native CE USB

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)

The production `carplay-ce/ce-iap.c/.h` adapter now drives the bounded iAP2
engine through `cp_ceio_read/write`, using original CE USBD and the candidate
receive-fixed HCD. Native USB mode `--iap` passes ten exact echoes totaling
7,414 payload bytes. These include zero-length control data, 511/512-byte
payload boundaries, the maximum 4,086-byte payload, external-accessory stream
IDs and file-transfer session data. The reference drops the first final
handshake ACK and first control data packet. The CE link recovers with retry
and duplicate handling; all ten events arrive with exact bytes.

## Transport and ownership

The adapter owns its 32,768-byte receive span and 4,096-byte output span.
Unconsumed bytes remain available after link backpressure; a complete frame
held inside the engine is committed before another USB read. Each step drains
at most four output frames, advances link timers, and treats empty receive
and idle timeout as normal waits. Any ambiguous USB error stops the protocol;
there is no automatic transport replay of a possibly submitted write.

Start requires an initialized idle link, a matching nonzero epoch, an opened
bulk IO context and no pending transfer. One owner serializes calls and consumes
session events. Stop clears borrowed IO/link references without closing USB
handles. The owner then closes/reaps IO while the device handles and client
module are valid. Reinitialization must wait for retirement.

This proof uses a private, synthetic Apple-descriptor USB function. The MUSB
controller forwards actual USB packets to the unchanged pinned LIVI Rust link
engine and injects its fragmented replies (1/2/7/19/64/257-byte chunks). The CE
process does not exchange byte files: the file boundary is on the host side of
the emulated controller. A 4,096-byte outgoing wire frame uses eight bulk
packets and a zero-length USB terminator. This is protocol interoperability
through the driver stack, rather than a controller packet-echo fixture.

The unchanged Rust source is pinned at LIVI commit
`dc1a302909f754c86be7c3e56bf36871f6aa382b`; source/executable hashes are checked
before and after the run. The production C port retains its documented bounded
queue and malformed-ACK hardening.

## Evidence

- `analysis/emulator-tools/carplay-usb/build/native-iap-validation.json`: native
  negotiation, ten payloads across sessions 10/11/12, one retransmission and
  duplicate SYN in the observed run, zero bad frames, intact guards, zero
  pending transfers, explicit EOF and successful pipe closure. Original ROM
  backup and all five other emulator executables remain unchanged.
- `carplay-ce/build/iap-usb-arm/validation.json`: 16 production adapter fault and
  lifetime invariants with explicit USB/link boundary fixtures: four-frame
  output bound, partial receive retention, backpressure, empty/timeout reads,
  no retry after ambiguous IO, stale epochs, pointer retirement, invalid starts
  and terminal link errors.
- `analysis/emulator-tools/carplay-usb/build/validation.json`: 4,410 model checks,
  including raw packet forwarding, zero-length packets, bounded IN saturation,
  independent OUT while IN is full, invalid sizes and disconnect refusal.

Reproduce with `python carplay-ce/tests/validate_ce_iap.py`,
`python analysis/emulator-tools/carplay-usb/test_model.py`,
`python analysis/emulator-tools/build-carplay-usb-host.py`, then
`python analysis/emulator-tools/carplay-usb/run_native.py --iap`.
The full serialized USB regression command is
`python analysis/emulator-tools/carplay-usb/run_regressions.py`.

## Remaining work

This establishes the reliable iAP2 link through emulated USB. It does not
implement iAP2 control-message semantics, accessory identification and valid
authentication, actual iPhone discovery, CarPlay video/audio/touch, or a complete
receiver session. Session echoes validate opaque payload bytes, not higher
message validity. Production device ownership and unexpected detach while IO
is pending remain unfinished. The controlled shutdown test closes handles
before simulated disconnect and cannot prove that unexpected unplug is safe.
No actual phone, car, physical USB controller or firmware installation was used.

The complete nine-mode serialized native regression and current hash verifier
now pass. The final iAP2 USB run is `analysis/prototypes/usb-startup/carplay-hcd-1794656249015759800`. Current aggregate evidence is
`analysis/emulator-tools/carplay-usb/build/checkpoint.json`. The original
short-read diagnostic remains an expected failure, while the candidate HCD
passes its corresponding recovery mode.
