# Bounded iAP2 control messages on CE

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)

`carplay-ce/csm.c/.h` and `csm-control.c/.h` now implement the next receiver
layer above the reliable iAP2 link. Current ARM/reference and original-ROM
native checks pass; the source-pinned checkpoint is
`carplay-ce/build/csm-tests/checkpoint.json`.

## Wire framing and identification

The C codec writes the reference CSM 0x4040 header, big-endian message and
parameter lengths/IDs, scalar bytes, NUL-terminated UTF-8 strings, flags and
nested parameter groups. Views borrow immutable caller storage and expose
checked offsets. The top-level parser requires an exact frame length and a
fully formed TLV span, with no trailing partial parameters. It returns at most
64 parameter views. Unknown parameters remain opaque; this is not a complete
recursive schema validator for every message in the upstream crate.

The stream assembler retains one complete message until copy-out, applies
backpressure with an explicit consumed count, accepts arbitrary fragmentation
and separates coalesced messages. It refuses frames above 8,192 bytes.
Malformed framing is terminal until owner reset, and an incomplete message
expires after eight seconds, including across uint32 tick wrap. Stop clears
retained bytes. Builder overflow is sticky and cannot silently truncate output.

The identification encoder includes the caller-supplied name, model,
manufacturer, serial, firmware/hardware versions, language, implemented message
lists and USB-host component. Strings are bounded and UTF-8 checked. The
profile explicitly reports no power-providing capability and zero current draw;
it does not infer physical USB power characteristics. The lab identity says
`LAB-ONLY-0001` and `EMULATED`, with CarPlay capability false. Production callers
must supply actual identity and verified transport/component values.

The USB component layout reproduces the upstream codec, including its common
and transport-specific fields. The native 174-byte identification frame
round-trips exactly through the unchanged Rust typed decoder/encoder.

## Control state and asynchronous provider

The control layer handles StartIdentification (1D00), IdentificationInformation
output (1D01), acceptance/rejection (1D02/1D03), certificate request/output
(AA00/AA01), challenge/response (AA02/AA03), failure and success (AA04/AA05).
Other message IDs are counted and ignored; there is no automatic response loop.

Identification and authentication track separate state. Acceptance before
identification was submitted is rejected. Authentication success before a
challenge response was submitted is rejected. Challenge parameter 0 must appear
exactly once and contain 1..128 bytes. Malformed known control messages cannot
advance state. Identification rejection preserves its rejected-field mask.

Provider requests carry an epoch, job token and copied challenge bytes. An owner
claims the job and calls its authorized authentication backend asynchronously;
no provider, network or crypto call blocks this layer. Results must match the
current job token/epoch. A token sequence survives retired-context reinitializing,
so a late reply cannot complete the next request even after reuse of the same
epoch. New device connections still require a fresh epoch. Outstanding jobs
expire after ten seconds; completion checks that deadline itself.

Output remains owned and is copied without consuming it. The caller commits its
token only after the reliable link accepts every byte into its owned queue.
Backpressure retains the same output/token. A failed provider or peer failure
clears output/jobs and prevents success. Stop clears borrowed work and buffers.
The AUTH_OK state records a peer success notification after a response was
submitted; it is not independent cryptographic validation of provider data.

The fixed control and stream contexts total 17,212 bytes on ARM, excluding
caller-owned copy-out buffers and bounded stack scratch. There are no dynamic
allocations or OS imports in these modules. Calls are serialized by one owner.

## Evidence and reproduction

The unchanged reference is LIVI's iap2-csm crate at commit
`dc1a302909f754c86be7c3e56bf36871f6aa382b`. Every Rust source used to build the
oracle is checked against the previously fetched upstream manifest.

- ARM: 512 exact wire vectors against Rust, eight typed round-trips, 64 fragmented
  messages, 600 malformed frames, UTF-8 checks, exact maximum/overflow behavior,
  16 control fault groups and eight stream fault groups.
- Original CE: the production framing/control code passes those control/stream
  fault groups in native runtime. Its identity, certificate-fixture and
  signature-fixture outputs round-trip exactly through unchanged Rust. There
  are no post-dispatch exceptions and the original ROM is used unchanged.
- The existing nine-mode USB checkpoint remains current and passes its verifier.

Commands, from the workspace root:

```
python carplay-ce/tests/build_csm_oracle.py
python carplay-ce/tests/validate_csm.py
python carplay-ce/tests/run_csm_native.py
python carplay-ce/verify-csm.py
```

## Remaining receiver work

Native provider tests use conspicuously labelled noncredential fixture bytes.
No real certificate, signature, MFi chip or phone authentication was used.
The asynchronous interface still needs a valid authentication-provider backend.

The control and stream components are not yet connected to the USB/iAP2 owner.
That integration must retain unsent control bytes and segment messages larger
than the link's 4,086-byte payload, route other session IDs to their owners,
and retire jobs/output on link loss. The earlier USB proof validates opaque
session payloads and does not establish this control integration.

CarPlay availability/start-session messages, actual phone discovery, production
unexpected-unplug ownership, media/video/touch and full application integration
remain open. No new code was installed on a physical headunit.
