# iAP2 control messages through native CE USB

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)

`carplay-ce/csm-iap.c/.h` now connect the bounded CSM/control layer to the
reliable iAP2 engine. The native `--csm` USB test passes actual message exchange
through the production CE adapters, original USBD, candidate receive-fixed HCD
and isolated register-level MUSB controller. The host peer links the unchanged,
hash-pinned LIVI Rust CSM and iAP2 engines.

Current native proof:
`analysis/emulator-tools/carplay-usb/build/native-csm-validation.json`.
ARM adapter proof:
`carplay-ce/build/csm-iap-arm/validation.json`.

## Coordinator behavior

The coordinator accepts a negotiated NORMAL link and active control state with
matching nonzero epochs. One owner serializes it with the CE USB adapter, which
continues driving link timers and IO. There are no OS imports or allocations in
the coordinator.

Control-session events feed the CSM stream assembler. Partially consumed input,
complete messages waiting for control output space, and combined messages remain
owned across steps. Output is copied once with its commit token, segmented to
the actual negotiated iAP2 payload size, and retained at its current offset when
the send window is full. At most four sends and four receive-processing passes
occur per step. The control output token commits only after every segment is
accepted by the reliable link's owned queue. Submitted prefixes are not queued
again after backpressure.

Other session IDs remain copied and ordered for their respective consumers,
including an empty file-transfer event. A full non-control slot backpressures
subsequent events, while control output can still drain. Copy-out refuses a
small destination without consuming the event. Link loss or epoch mismatch
prevents stale data delivery.

Terminal link/control/provider/stream errors retire pending jobs, input, output,
stream and borrowed references. Stop affects only matching epochs, so it cannot
stop a replacement control or link context. The owner then retires CE IO while
USB handles remain valid. The coordinator does not own or close USB handles.
Its fixed ARM context is 28,772 bytes, including its CSM stream and copy buffers;
the separate control context is 8,996 bytes. This excludes the existing reliable
link and USB IO contexts.

## Native interoperability

The Rust peer sends StartIdentification and RequestAuthenticationCertificate in
one control event. The CE-generated wired identity is decoded and re-encoded
exactly by Rust; the peer checks its explicit lab serial and false CarPlay
capability. It replies with IdentificationAccepted, then verifies a 6,000-byte
certificate fixture and sends a 128-byte challenge. CE verifies the challenge
and responds with a signature fixture. Rust verifies that reply and emits a
synthetic success notification plus an unknown message in one event.

The certificate's 6,010-byte CSM frame crosses two reliable-link frames; its
4,096-byte first wire frame crosses eight 512-byte USB packets plus the explicit
USB zero-length terminator. Identity, certificate and response total 6,322 CSM
bytes in four link frames. Replies are fragmented into 1/2/7/19/64/257-byte USB
input pieces. The peer deliberately drops the final handshake ACK and first
CE control-data packet. Retry/duplicate handling recovers without repeated
application delivery.

The peer also sends an external-accessory event with its two-byte stream ID,
an empty file-transfer event and a 1,024-byte file-transfer event. The CE owner
consumes and echoes all three with exact session IDs and 1,090 total wire
payload bytes. These opaque session echoes do not implement a complete external
accessory or file-transfer application protocol.

The native report records six processed control messages, three output messages,
two provider jobs, accepted identity and the fixture success state, intact
context guards, no bad link frames or post-connect exceptions, empty outstanding
link sends, cleared coordinator/CE adapter references and successful USB close
with no pending transfer. All five other emulator executables and the original
ROM backup remain unchanged.

## ARM fault coverage and reproduction

The 16 ARM adapter fault groups execute production CSM/control/coordinator code
with explicit reliable-link boundaries. They cover fragmented/coalesced input,
negotiated segmentation, retained partial sends, the four-send budget, ordered
non-control/empty events, undersized copy-out, malformed input, provider timeout,
peer failure, link loss, epoch isolation, shutdown, failed send and invalid start.
The existing CSM and CE IO suites cover their lower-level boundaries separately.

```
python carplay-ce/tests/build_csm_oracle.py
python carplay-ce/tests/build_csm_usb_peer.py
python carplay-ce/tests/validate_csm_iap.py
python analysis/emulator-tools/carplay-usb/run_native.py --csm
python analysis/emulator-tools/carplay-usb/run_regressions.py
```

The last command serializes all ten modes and verifies current source/binary
hashes, prior IPv4/IPv6/NCM behavior, exposure/reset and bulk transfer behavior,
and the expected original-HCD short-read failure. It uses the existing private
USB host; no physical USB passthrough is enabled.

## Remaining receiver work

All certificate/signature bytes in this test are explicitly noncredential
fixtures. No real key, certificate, MFi chip or actual phone authentication was
used. The fixture success event proves control state handling, not valid
accessory authentication. A real authorized authentication-provider backend
remains required.

Production USB device ownership and unexpected detach with pending transfers
remain unfinished. The native test closes IO before controlled simulated
unplug; it does not prove asynchronous unplug safety. Actual phone discovery,
CarPlay availability/start-session messages, media/video/audio/touch, normal-app
integration and physical phone/car acceptance remain open. The current receiver
still does not establish a native CarPlay session.

The complete ten-mode regression and current aggregate hash verifier pass.
The final CSM USB run is `analysis/prototypes/usb-startup/carplay-hcd-1794658080746905000`.
Current aggregate proof: `analysis/emulator-tools/carplay-usb/build/checkpoint.json`.
The original-driver short-read defect is still reproduced as an expected
diagnostic failure; the corresponding candidate-driver mode passes.
