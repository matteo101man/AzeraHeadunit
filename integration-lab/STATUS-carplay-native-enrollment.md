# Native USB enrollment and trusted-phone reconnects

The native CE receiver lab now enrolls an initially unknown simulated phone over
the shared iAP2/NCM USB path, saves its trusted key through the real CE file
backend, and authenticates two later USB reconnects by reloading those files.
All three connections then exchange independently verified encrypted control.
This closes the native USB enrollment gap identified in the prior TCP-only
checkpoint. The production protocol modules are unchanged in this checkpoint;
new native fixtures exercise their combined behavior.

This remains a private emulator receiver, using deterministic test entropy and
fixture accessory authentication. It is not a physical iPhone or a complete
CarPlay projection session. Normal-app controls/ownership, real MFi credentials,
video/audio/touch and physical acceptance remain unfinished.

## What ran

`tests/ce-enrollment-owner-client.c` uses the same production USB owner, three
IO contexts, iAP2 session control, NCM, IPv6/TCP and RTSP channel as the prior
native proof. Its trust lookup now calls `cp_store_lookup`, backed by actual CE
files, instead of reading an authorized-controller fixture key from a file.

- First attachment: both database slots are absent. Explicit lab provisioning
  writes the accessory identity once. Controller `phone` is unknown, and only
  this connection enables enrollment. M1–M6 runs through actual RTSP/TCP carried
  by USB NCM; authenticated M5 invokes the durable CE save once.
- The Linux phone computes its SRP proof from the **received** salt/challenge,
  validates the received server proof, signs/encrypts M5, and authenticates the
  accessory's signed M6. It pipelines pair-verify M1 behind M5. The normal
  channel's full M6 queue boundary separates enrollment from pair verification.
- After pair verification, three encrypted requests exercise receiver info,
  unavailable media SETUP (500) and OPTIONS. The two final requests share one
  encrypted input record. TCP half-close drains replies before listener rearm.
- USB disconnect happens with an iAP2 read pending. Protocol/raw buffers and
  the CE trust-store/adapter are retired and erased before final owner disposal.
- Second and third attachments: the store starts erased in memory, opens both
  CE files, and loads the existing generation-2 trusted controller. Provisioning,
  setup entropy and save callbacks are **not** called again. No enrollment is
  enabled; pair verification and encrypted control succeed from persisted trust.

The final database slots exactly match independently generated generations 1
(identity, no phone) and 2 (same identity plus the phone public key). Per-epoch
native records prove initial missing/known state, generation/count, one save,
one enrollment, two reloads, no repeated provisioning, closed file handles and
erased contexts. Three captured trusted-key views match the independent phone
public key. There is no guest controller-key preseed file.

The Linux peer and native guest use real sockets/NCM/USB emulation for protocol
traffic. Guest source never sends Ethernet via the host's frame-fixture files;
those files exist only at the emulator-to-Linux TAP boundary. The unchanged Rust
iAP2/provider engines still exercise their dropped ACK/data recovery and other
session traffic alongside the CarPlay control connection.

## Verified results

Run:
`analysis/prototypes/usb-startup/enrollment-owner-1794686100966103200`

Native proof SHA-256:
`bd785b3beada0f401ed7b1af5dd3c91cfbf9724fe166eb724fdec84ab415e644`

- Three complete USB epochs: one enrollment and two persisted-trust reconnects.
- 24 RTSP requests, three pair-verifications, nine encrypted requests.
- 2,369 request bytes and 3,928 response bytes over the accepted TCP sockets.
- First connection: ten requests, 1,301 incoming / 1,912 outgoing bytes.
  Later connections: seven requests each, 534 incoming / 1,008 outgoing bytes.
- Exact independent wire/plaintext and unchanged Rust RTSP/plist expectations.
- Six fixture provider jobs/connections and nine other-session echoes complete.
- Final socket/listener, protocol/store, three-IO-context, worker, mutex and
  module retirement pass; Linux peer processes/namespace close cleanly.
- No post-dispatch guest exception; original ROM and six normal emulator hosts
  are unchanged. The private receiver DLL is 543,744 disk bytes, with a
  1,888,256-byte PE image; these are lab measurements, not final product costs.

`verify-enrollment-owner.py` independently checks current source hashes and
prerequisite ARM proofs, every raw CE result word, captured/reference bytes,
SRP and accessory signature expectations, each encrypted record, both trust
files/checksums, per-epoch retirement records, namespace/process cleanup, ROM
and normal-host preservation. It passed. Copied JSON reports preserve the
native run and strict checkpoint alongside this document.

Reproduction with the existing local tools, archives and emulator fixtures:

```powershell
python carplay-ce/tests/prepare_channel_peer.py
python carplay-ce/tests/run_enrollment_owner_native.py --isolated-host
python carplay-ce/verify-enrollment-owner.py
```

The test uses the existing private emulator-only HCD/USBD fixes and synthetic
USB identity; no physical firmware is flashed. The credential files live in a
fresh host-backed lab share and are not a proposed production private-storage
location. Reloads occur across USB owner reconnects within the running guest,
not a CE reboot, physical power loss or secure-storage/rollback test. Native
unplug during SRP output/provider work or a store write still needs fault tests.

Next work is normal-app pairing controls and receiver ownership/failure-path
integration, target entropy/private storage, MFi4/mutual authentication and
media SETUP/video/audio/touch, then actual phone/car acceptance. Android, ESP32
Wi-Fi, SSD/Bluetooth, microphone, touch UI and PC file/desktop support remain in
the unchanged overall goal.
