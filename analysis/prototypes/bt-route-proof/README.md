# Bluetooth route verification boundary

Reviewed against current source on 2026-10-07. This folder contains read-only
trace analysis; it does not modify the firmware, emulator source, USB release,
car source caches, or serial-port ownership.

## Original outbound request proof

`execute_request_route.py` now executes the following unchanged original ARM
functions, passing the actual builder's emitted packet into each downstream
process rather than recreating the expected packet:

* btNeoP 0x77EB8 and queue wrapper 0x90D3C create C9 01 01.
* HGaPcomH 0x126EC and 0x120F4 send that packet unchanged in WM_COPYDATA
  identifier 0 to the existing UComH window.
* UComH 0x21C0C and 0x1A214 write C9 01 01 unchanged to its MICOM handle.
* Missing MICOM handle and active firmware-upgrade cases make no WriteFile
  submission. A missing btNeo controller makes no async queue submission.

Original hashes, executed addresses and intercepted OS/library boundaries are
in `original-request-route.json` and `original-bt-mode-start.json`. Fixtures
supply allocation, existing handles and the terminal WriteFile endpoint; they
do not inject audio authority, a paired phone, streaming state or a MICOM
response. This proves the decoded request's original software path. It does
not yet prove its factory user-selection origin or the real controller's
audio behavior.

## Original incoming notification proof

`execute_mode_notification.py` executes original LibSystem 0x10328C with
incoming E0 02 14 C9. Its factory handler calls the unchanged original
LibSound setter 0x101004/0x1014AC, which stores sound authority 32; the original
getter then returns 32. No test writes authority 32 directly. The old radio
authority is initialized through the original setter. Logging, time ACK and
the old radio ModeEnd import are external boundaries. A radio notification
E0 02 14 71 makes no Bluetooth setter call and leaves authority 1.

Original btNeo 0x7B344, 0x7970C, 0x78B04 and cached-state getter 0x66734 also
execute. The Bluetooth notification sets its active flag and queues E0 02 04 C9.
Original status builder 0x6CD80 queues its separate status event. The later
radio notification executes 0x797AC, clears the active flag, and emits no
Bluetooth ACK. OS locks, UI callbacks, terminal async queue submission and
secondary callback side effects are intercepted; the response branch,
active-flag writes and ACK packet creation execute unchanged ARM instructions.

`original-mode-notification.json` records hashes and these four cases. The
incoming notifications are explicit fixtures, not returned car logs. This
establishes the factory software contract for recognizing a MICOM-selected
Bluetooth source; it cannot establish that the physical MICOM will issue that
notification after the request or that speaker audio changes.

## What current native emulation can prove

The original CE ROM and original controller can execute a selector and emit
real guest request bytes. With `micom_preview=True`, UART1 records each complete
checksum-valid outbound frame in the boot log. Run:

```
python analysis/prototypes/bt-route-proof/analyze_native_trace.py PATH_TO_BOOT_LOG --after SECONDS --request "DEVICE LENGTH FUNCTION PAYLOAD" --out REPORT.json
```

The analyzer validates framing, length and XOR checksum, records the exact log
SHA256, selects requests after the action, and preserves their timestamps and
source line numbers. An exact request match proves that request left the
original guest controller. It does not prove the controller's real response or
that the amplifier switched its input. `physicalAudioRoutingVerified` remains
false regardless of requests or ACKs.

The audited existing native menu trace contains 123 checksum-valid MICOM
outbound frames and three failed Bluetooth-window sends. It has no native
Bluetooth pairing evidence. Its first original readiness request, E0 01 03,
was captured at t+20.944059 seconds. This is an analyzer positive control,
not a Bluetooth route assertion.

## Current emulator differs from the older Bluetooth note

`analysis/capabilities/emulator-bluetooth-testing.md` says there is no external
COM4 UART. Current `omap3530_uart.cpp:497–563` now implements the external
16550 register/FIFO hardware: COM4 base 0x18000000, GPIO28, stride two; COM5
and COM6 have companion banks. This improves the hardware boundary but does
not attach a Parrot peer. The class starts `Uart16550(..., Config{})`, whose
Serial16550 endpoint is null. Its DeliverTx override calls only
DeliverTxToEndpoint, with no fallback logging. Consequently an unattached
COM4 can silently consume transmitted bytes; UART1 traces do not expose the
Parrot conversation. Generic HostSerialForward exists for other serial
cradles/cards but is not attached by this AzeraExternalUart class.

The current UART1 Micom preview ACKs every validated non-control frame and
answers only boot/readiness with radio source state. These are explicitly
simulated replies, not captured vehicle behavior. Teaching the fixture to ACK
a guessed Bluetooth command or report source 0x20 would not establish that
the actual command selects Bluetooth audio.

## Required full-route evidence

1. Execute the decoded original selector from radio or USB while connected to
   a genuine streaming phone; record the request and original controller reply.
2. Confirm the source changed independently of any local cache setter.
3. Confirm phone music is audible through the car speakers, and that radio/USB
   no longer owns the route. Check a repeat switch in both directions.
4. Verify disconnected, lost-module and rejected-selector responses leave an
   honest state and do not report successful routing.

Original-ARM packet tests can establish selector argument/serialization and
dispatch behavior. Native guest execution can establish that the original
controller writes the request. Neither covers the actual MICOM, Parrot module,
DSP/amplifier, or audible car output. Those gates remain separate.
