# Receiver information over native USB — November 14

Production `receiver-info.c/.h` now build the receiver identity and capability
property list. `rtsp-unpaired.c/.h` dispatch OPTIONS and empty-body GET/POST
`/info` requests through the owned RTSP connection. Unavailable pairing/auth
backends return 500; other session requests remain 470 until pairing exists.
Nonempty `/info` query bodies currently return 400; query decoding is pending.

The current control-only profile includes identity, night mode and steering
side, with zero feature bits and empty display, HID and Bluetooth lists.
Audio and HEVC capabilities are not advertised. This is an intermediate profile:
media capabilities must be added with the working backends before projection.
Invalid or unterminated identity strings, invalid UTF-8 and nonboolean settings
fail without retaining prior output. No successful iAP2 fixture event grants
pairing or authorizes media requests.

ARM validation passes 128 exact receiver-profile comparisons against the
unchanged pinned Rust binary-plist encoder, independently decoded using Python
plistlib, plus the existing 389 encoder cases. Fourteen dispatcher groups cover
methods, body policy, missing/invalid profiles, unavailable backends, unauthorized
SETUP, OPTIONS, suffix routing and stale/taken jobs, alongside sixteen transport
groups.

Native run: `analysis/prototypes/usb-startup/info-owner-1794675082795698800`.
Native proof SHA256:
`52ca4c590160616f8100f9924f3c5cf5fbcc0431258afc2325659974787aafd4`.
Three reconnect epochs use the production three-channel USB owner and actual CE
iAP2/NCM path. Each advertised TCP endpoint receives fragmented OPTIONS, then
pipelined GET `/info`, unpaired SETUP and OPTIONS, followed by peer half-close.
All twelve responses match unchanged Rust RTSP/plist encoders exactly. All three
281-byte info bodies are independently decoded and checked for the full profile.
Totals: 657 request bytes, 1,650 response bytes, six OPTIONS, three info responses
and three denied SETUP requests. NCM frame counts were 110/140 in this run.

All three connections close and re-arm before pending-read USB unplug. The native
records verify erased RTSP and info output, retired protocol/network references,
three USB contexts joined/closed, and final module/mutex disposal. Six fixture
provider jobs complete, the Linux endpoint thread and peer processes close, and
namespace teardown leaves only `lo`. Original ROM and six earlier host binaries
remain unchanged. The emulator uses a private ROM with previously documented
USB driver fixes, synthetic credentials and private USB identifiers.

Reproduce after the existing reference/backend/composite host builds:

```
python carplay-ce/tests/validate_receiver_info.py
python carplay-ce/tests/validate_rtsp_unpaired.py
python carplay-ce/tests/run_info_owner_native.py --isolated-host
python carplay-ce/verify-info-owner.py
```

The strict checkpoint checks current source hashes, raw CE records, expected and
captured response bytes, independent plist decoding, cleanup and current ARM and
listener proofs. It does not substitute for a phone interoperability test.

Still open: actual pairing/crypto and credential storage, encrypted control,
media SETUP and video/audio/touch backends, capability negotiation, in-flight
failure/unplug handling and initializer promotion into the normal app. No normal
headunit executable changed, no real credentials were used, and no physical
phone/car or CarPlay projection session was tested.
