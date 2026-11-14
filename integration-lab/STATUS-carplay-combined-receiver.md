# Combined native USB/control/provider receiver

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)

`carplay-ce/receiver-control.c/.h` now coordinate the production CE USB adapter,
reliable iAP2/CSM layer and asynchronous network provider in one serialized
receiver loop. Native positive, provider-rejection and network-failure runs pass
through the isolated USB controller and real Linux TCP peer.

## Coordinator

Start requires negotiated/bound children sharing the same link, control context
and nonzero epoch. Cross-wiring cannot publish a partially started receiver.
Each step checks epochs, child lifetime, peer failure, closed/pending USB IO and
terminal child state before any network or USB traffic.

The bounded order is network pump, CE USB step, CSM step, provider step, network
pump. Normal waiting preserves the receiver. Terminal errors retire provider
work first, then control/link work, then CE adapter references. Stop clears its
children and network callback references; it does not retire replacement epochs.
The owner still controls network generation and actual USB handle retirement.

The coordinator allocates nothing dynamically. The network callback is
nonblocking; the owner supplies monotonic time and bounded USB timeouts. Step
duration includes CE API waits. Run this on the receiver worker and keep UI
input/painting independent. Normal-app integration remains unfinished.

## Native combined exchange

`--receiver` uses original USBD and the candidate receive-fixed HCD. Its USB
phone-protocol peer links unchanged pinned LIVI Rust link/CSM engines. The
provider client uses the CE IPv6/TCP backend against an isolated Linux TCP proxy
carrying provider bytes to the unchanged Rust mfid handler with a fixture
coprocessor.

The USB worker no longer completes provider jobs directly. Two actual TCP
connections exchange 132 request bytes and 6,134 response bytes: a 6,000-byte
certificate fixture and a 128-byte signature fixture. Both connections close.
The USB peer checks canonical identity, certificate and response, then sends a
labelled synthetic success event and three non-control payloads. Those retain
their session IDs, including an empty file-transfer event.

The control layer emits 6,322 CSM bytes across four link frames. Deliberate loss
of the final handshake ACK and first control-data packet recovers without
repeated application delivery. Fragmented USB input, combined CSM messages and
the split certificate remain covered.

Provider networking is an independent emulated Ethernet channel, not the
phone's USB NCM function. This verifies concurrent USB plus provider networking;
it does not verify a shared USB/NCM owner or physical ESP32/Wi-Fi route. Linux
has only its private TAP and loopback; the namespace/TAP retire at completion.

## Terminal failures

`--receiver-provider-fail` makes the fixture coprocessor return NoChip during the
certificate request. The unchanged handler emits its three-byte error. Exactly
one provider request reaches the server; no signing request, certificate reply,
retry or success state follows. TCP and CE USB handles close after retirement.

`--receiver-network-fail` injects a network-pump failure after a provider job
starts, before queued TCP traffic is delivered. No TCP connection or provider
request reaches Linux/the handler. Provider, control and USB work retire without
retaining success. Backend retirement advances its generation and discards old
queued network output.

Both require the expected terminal result, no unexpected fixture error or
post-connect exception, cleared jobs/references, EOF link retirement, successful
USB close with zero pending transfers, and namespace cleanup. These are explicit
fault tests, not physical network or unexpected USB-unplug acceptance.

## Evidence

The production coordinator passes 17 ARM fault groups with explicit child and
network boundaries: ordered calls, normal waits, pre/post network errors,
USB/CSM/provider errors, known peer/USB closure before IO, epoch isolation,
cross-wiring/startup refusal and ordered retirement.

Current proof files:

- `carplay-ce/build/receiver-control-arm/validation.json`
- `analysis/emulator-tools/carplay-usb/build/native-receiver-validation.json`
- `analysis/emulator-tools/carplay-usb/build/native-receiver-provider-fail-validation.json`
- `analysis/emulator-tools/carplay-usb/build/native-receiver-network-fail-validation.json`
- `analysis/emulator-tools/carplay-usb/build/checkpoint.json` (aggregate gate)

The Rust engines/handler remain pinned at LIVI commit
`dc1a302909f754c86be7c3e56bf36871f6aa382b`; test wrappers and fixtures are separate
and hash-pinned. Native gates check sources, binaries, original-ROM backup and
all five other emulator executables. The standalone provider proof was refreshed
after adding the test-only rejection option; its verifier passes.

```
python carplay-ce/tests/build_mfi_reference.py
python carplay-ce/tests/validate_mfi.py
python carplay-ce/tests/validate_receiver_control.py
python analysis/emulator-tools/carplay-usb/run_native.py --receiver
python analysis/emulator-tools/carplay-usb/run_native.py --receiver-provider-fail
python analysis/emulator-tools/carplay-usb/run_native.py --receiver-network-fail
python analysis/emulator-tools/carplay-usb/run_regressions.py
```

The serialized regression includes thirteen modes and preserves the expected
original-HCD short-read failure.

## Remaining work

Credentials and peer success events are explicitly noncredential fixtures.
Valid-provider acceptance and actual accessory authentication remain unverified.
The lab advertises CarPlay capability false and establishes no CarPlay media
session.

Production USB ownership, unexpected detach with pending handles, shared USB
NCM/provider integration, actual phone discovery, CarPlay start-session and
media/video/audio/touch, normal-app integration and physical acceptance remain
required. The coordinator does not solve USBD device-destruction ordering:
controlled tests close handles before simulated disconnect. No physical headunit
installation occurred.

The complete thirteen-mode serialized native regression and aggregate source/
binary hash verifier now pass. Current authoritative aggregate evidence is
`analysis/emulator-tools/carplay-usb/build/checkpoint.json`. Its three combined
receiver proof entries identify the final positive and expected-failure runs.
The original short-read diagnostic remains an expected failure; the candidate
driver's corresponding recovery mode passes.

The CE IO layer now has a separate early-removal handoff and version-guarded
callback cleanup adapter. It passes an actual pending-read unplug test in CE;
see `STATUS-carplay-usbd-detach.md`. The combined receiver's enclosing module
owner has not yet adopted that path, so the combined modes above continue to
prove controlled retirement rather than whole-device unexpected unplug.
