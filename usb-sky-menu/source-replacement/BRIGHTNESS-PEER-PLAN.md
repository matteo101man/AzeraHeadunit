# Brightness display peer: original-ROM contract and implementation plan

Status: read-only assessment. No brightness peer, production brightness UI, or native brightness test has been implemented by this assessment. Physical dimming and persistence remain unverified.

## Original binary evidence

The inspected reconstructed files are `analysis/firmware/os-extracted/fs/Windows/ddi.dll` and `nk.exe`. Their SHA256 hashes are:

- `ddi.dll`: `b200e847bb93afa147e78748de043b2e6e56243ac269d6143126c0384bf0f241`; image base `C08E0000`.
- `nk.exe`: `d42f52c9acf48e96f1957f1a632cc05447a6ad03e1189071c508e1c78299d616`; image base `84001000`.

Local Capstone ARM disassembly and PE import/export inspection establish the following contract. These are original reconstructed binary addresses, not addresses of a new implementation.

- ExtEscape setter `0x18A94`, handler `C08E49E0`: requires a non-null four-byte input, masks its value to eight bits, submits `0x30000000 | value` through `C08E3DBC`, then returns 1. The handler does not check a response payload or acknowledgement class.
- ExtEscape getter `0x18A95`, handler `C08E4994`: requires a non-null four-byte output, submits `0x10000000`, then waits 1,000 ms on the response event at object offset `+164`. Success copies `GetEventData` to the output. Timeout follows `C08E4F40` and sets error 1460.
- SPI transaction `C08E3B20`: writes McSPI TX `+74`, waits INFINITE on object event `+148`, clears channel-3 IRQSTATUS bits, reads RX `+78`, and calls `InterruptDone` on object SYSINTR `+178`. It does not poll RX_FULL as a substitute for the interrupt event.
- Initialization `C08E7404–C08E744C`: requests hardware interrupt 65 and binds its SYSINTR to the SPI completion event.
- Background worker `C08E3BBC`: waits on an external interrupt event at object `+140`, submits `0x80000000`, then inspects the response top byte. At `C08E3C10–C08E3C28`, class `0x20000000` supplies its low byte to the getter event using `SetEventData` and `EventModify`.
- Initialization `C08E735C–C08E73B8`: requests external hardware interrupt 246 and binds it to the background worker event.
- NK interrupt mapping `840119F4–84011A34` handles IRQ224–255 through GPIO4, subtracts 224 for the GPIO bit, and writes SETIRQENABLE1 `+64`. Earlier GPIO range 128–159 at `84011940` establishes GPIO IRQ base 128. Therefore IRQ 246 maps to **GPIO 118, GPIO4 bit22**. An earlier speculative GPIO 109 suggestion was incorrect.

The driver also has a serial transport branch selected by object `+15C`; the above plan concerns its direct McSPI branch. A private run must verify that branch is selected rather than assuming it.

## Required queued wire protocol

| TX word | Peer action | Immediate RX word |
|---|---|---|
| `0x30000000 | byte` | Update the fixture brightness byte | Payload is ignored by setter; zero suffices |
| `0x10000000` | Queue `0x20000000 | brightness`; signal external GPIO 118 | Payload is ignored by this sender |
| `0x80000000` | Pop a pending response and clear the external signal when empty | Queued response, or zero when empty |

Returning `0x20000000 | brightness` directly for the getter command alone is insufficient: its immediate RX payload is discarded. The background worker must receive the queued response through `0x80000000` and deliver the getter event.

GPIO 118 assertion polarity is **unproven**. Inspect or log the guest's GPIO4 LEVELDETECT0/1, RISINGDETECT, FALLINGDETECT, input direction, and interrupt enables before selecting asserted/deasserted levels. Do not invent the polarity.

## Current emulator and minimal private implementation

`analysis/emulator-tools/cerf-source/cerf/socs/omap3530/omap3530_mcspi1.cpp` currently has no channel-3 slave. `Tsc2046Touch` registers only on channel 0. Channel 3 registers are CHCONF `+68`, CHSTAT `+6C`, CHCTRL `+70`, TX `+74`, RX `+78` relative to `0x48098000`. The existing transfer path masks TX/RX by configured word length; brightness commands require 32 bits.

The current controller completes transfers synchronously by setting RX_FULL/EOT and optionally raising SDMA events. It does not assert the SPI interrupt needed by this driver. Every private brightness transfer needs channel-3 RX_FULL IRQSTATUS bit 14 and INTC 65 asserted when enabled. W1C handling must recompute/deassert the line. Run interrupt and GPIO updates outside the controller mutex to avoid lock-order problems; reassert computed lines in `PostRestore`.

Prefer an owned `McspiSlave` brightness member inside `Omap3530Mcspi1`, enabled only by a separate private-build define such as `CERF_AZERA_BRIGHTNESS_PEER`. Attach it to channel 3 in `OnReady`. Use a clearly documented initial fixture byte, for example 128, and serialize its byte, pending response queue, and fault flags with the controller under its existing mutex. Plain Service objects are not automatically included in peripheral save states. Preserve external brightness through a McSPI controller soft reset; cold construction establishes the fixture default. Restore pending GPIO assertion and computed SPI IRQ after restoring state. Keep channel 0 touch behavior unchanged.

## Negative fixtures

- **Getter reply timeout:** complete each SPI transaction correctly, but suppress the queued external brightness reply. The getter should fail after its original 1,000 ms wait. Verify error 1460 and no false successful readback.
- **Malformed reply:** complete SPI and signal the external worker, but provide a wrong response class on `0x80000000`. The worker should not deliver a brightness reply; the getter should time out. Returning zero still constitutes SPI completion in the current controller and is not a transport timeout.
- **Missing SPI completion:** suppress RX completion/IRQ65 only in an explicit private channel 3 fault mode. The original transaction waits INFINITE. Use an external test watchdog and report the hang honestly; this does not demonstrate a bounded original-driver timeout.

## Isolated host and actual API probe

1. Create a private host build using the separate `OutDir`/`IntDir` pattern in `analysis/emulator-tools/build-speech-trace-cerf.ps1`. Add the private peer define while retaining the original Azera build configuration. Hash the normal host before and after and require it to remain unchanged.
2. Serialize native execution through `source-replacement/native_host.py`'s existing host lease; never overlap another native run. Point the boot fixture to the private executable and an isolated device directory. Do not modify the original ROM or normal host.
3. Build a marker-guarded guest probe using the actual original-ROM `GetDC`, `ExtEscape`, and `ReleaseDC` APIs. First read and save the fixture brightness with getter 0x18A95 and a four-byte output.
4. Set and read back several values, including 0 and 255, through setter 0x18A94 with four-byte input and getter 0x18A95. Require successful getter delivery and exact byte values; setter success alone proves no acknowledgement or readback.
5. Restore the initial byte, verify it through the getter, and release the DC. Log channel 3 TX/RX words, SPI IRQ65 transitions, GPIO 118 transitions, and selected driver branch to prove the original driver reaches the peer.
6. Run the negative fixtures separately with explicit scope and watchdog behavior. Exercise private save/restore with a pending response and confirm queue, brightness, and computed signal restoration without duplicate successful replies.
7. Pin hashes for the probe, original ROM, reconstructed ddi/nk evidence, private executable, build producer, and emulator source. Preserve full boot logs and private exception evidence. Successful emulation supports only the original driver/API path against a synthetic peer; it does not establish physical panel dimming, persistent settings, illumination behavior, or full HGA brightness parity.

