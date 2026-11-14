# Shared USB iAP2/NCM model — November 14

The previous native session/start proof carried iAP2 over USB but Ethernet over
a separate guest file channel. Inspection found that configuration 6 already
advertised both interfaces, while the private host's behavior flags and IN FIFO
queue selected only one transport at a time.

`analysis/emulator-tools/carplay-composite-usb` is a separate model copy with an
explicit composite mode. iAP2 OUT 04 / IN 85 and NCM OUT 05 / IN 86 now route by
remote endpoint registers, with independent IN queues. Notification IN 87 keeps
its own queue. iAP2 works before NCM negotiation and during NCM link-down. Device
disconnect/reset clears both channels. Full queues apply per-channel
backpressure and do not stop independent OUT traffic. New host control verb 11
enables both peer file transports; older modes remain available.

The current register/packet test passes 5,448 checks: all 4,410 previous model
checks and 1,038 new composite checks. These cover interleaved input/output,
maximum Ethernet NTBs across multiple USB packets, independent saturation,
notifications, iAP2 zero-length packets, network-only link loss and complete
disconnect queue clearing. The original `carplay-usb` source and prior emulator
executable are unchanged, preserving the earlier proof inputs.

The separate builder `analysis/emulator-tools/build-carplay-composite-host.py`
uses distinct source/object/output directories and verifies all six existing
emulator executable hashes. Its result is recorded in
`analysis/emulator-tools/carplay-composite-host/build-validation.json`.

The host build and strict `carplay-composite-usb/verify.py` checkpoint now pass.
Executable SHA256:
`a69cc60224ec1bfe210bafef2ca69ed80f95bf90cbfe49bdc69ae0105afbeec0`.
All six previous emulator executables match their pre-build hashes. The Windows
warnings-as-errors build required explicit unsigned endpoint constants; the
complete C++ model suite was rerun after that correction. No native composite
guest has been run yet.

This removes a model limitation; it does not yet prove native CE concurrently
operating the iAP2 and NCM functions. The next guest probe must use the production
multi-channel USB owner, NCM descriptor discovery/configuration/notifications,
Ethernet mailbox, IPv6 backend and session listener, then have the independent
Rust peer decode each start and Linux reach its advertised endpoint through USB.
Ethernet file writes directly from the guest must be absent in that proof.
Real credentials, real phone, media and normal-app integration remain open.

The subsequent native composite probe now passes three epochs; see
`STATUS-carplay-composite-owner.md` and `carplay-ce/verify-composite-owner.py`.
The builder's flags above describe its model/build-only scope; this separate
native proof supplies the later CE iAP2/NCM integration evidence.
