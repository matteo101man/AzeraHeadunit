# Composite USB transport lab

Private extension of the existing `../carplay-usb` model. Configuration 6 already
contains the synthetic iAP2 interface (bulk OUT 04 / IN 85), NCM control/data
interfaces (bulk OUT 05 / IN 86) and interrupt IN 87. The old model selected
either iAP2 or NCM behavior. This copy permits both simultaneously.

Host control verb 11 enables both independent file transports:

- `iap-tx/rx-*`: raw iAP2 USB packets to the pinned Rust protocol peer;
- `v6-tx/rx-*`: Ethernet frames unpacked/packed through actual modeled NCM NTBs
  to/from an isolated Linux TAP.

These files are host-side peer I/O. The intended CE path uses distinct USB pipes
for both interfaces; CE must not write Ethernet files directly in that proof.
Queues route by remote endpoint registers, not by packet contents. Each IN
channel has its own capacity/backpressure; NCM link-down clears only NCM data,
while device disconnect/reset clears both. iAP2 is available before NCM setup
and remains available while NCM is down. NCM control/notification behavior and
normal non-composite modes retain the previous implementation.

`python analysis/emulator-tools/carplay-composite-usb/test_model.py` passes
5,448 checks: 4,410 copied baseline checks plus 1,038 composite checks. They
exercise reverse injection/read order, both OUT callbacks, notifications,
interleaving a full 1,514-byte Ethernet frame's four NTB packets with iAP2,
zero-length iAP2 packets, independently saturated IN queues, NCM-only link loss,
and device-level queue clearing. These are C++ register/packet tests, not CE
driver execution.

`../build-carplay-composite-host.py` creates a separate source/object/output
tree. It does not overwrite the previous CarPlay or five other emulator hosts.
The builder verifies current model-test hashes, pins its input files and checks
all six previous emulator executable hashes before/after build. The resulting
host is intended only for explicitly marked, isolated emulator probes.

The separate host build passes, and `python
analysis/emulator-tools/carplay-composite-usb/verify.py` checks model/build input
hashes and the six unchanged emulator executables. This checkpoint explicitly
records native composite receiver testing as incomplete.

Next integration: one production USB device owner with iAP2, NCM bulk and NCM
interrupt IO contexts; validate cached descriptors and negotiate NCM before
opening its pipes, pump the NCM mailbox and IPv6 backend on the same owner thread,
bind the existing session listener, and repeat the independent Rust start/Linux
endpoint checks with all Ethernet crossing USB. Join the worker before closing
all three contexts on unplug. A composite host build alone does not prove this
native integration, real-phone compatibility, authentication or projection.
