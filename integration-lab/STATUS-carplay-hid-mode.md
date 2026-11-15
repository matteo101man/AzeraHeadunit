# Phone-selected default touch input mode — November 15, 2026

`hid-input-mode.c` handles the phone's authenticated `hidSetInputMode` command
for the advertised `2a2a2a2a` pen device. Its shape is a `POST /command` binary
plist with `type=hidSetInputMode` and nested `params.hidInputMode` and
`params.uuid`. The public sender reference is
[CarDeck AirPlayClient.kt](https://github.com/shaonialife/cardeck/blob/503ed3730d5a9365272294b79306cea5fcce115b/app/src/main/java/io/github/shaonialife/cardeck/airplay/AirPlayClient.kt).

The 28-byte policy starts unarmed on an accepted paired event service. It
supports only default mode `0`, as an integer, for the exact advertised device.
Character, scrolling and dialpad modes are not boolean disable commands; they
are unsupported and leave existing policy unchanged. Repeated valid default
commands acknowledge successfully without resetting a gesture. Unknown command
types pass to the next handler, including an unrelated large plist or a lab
command without a content-type header. Known mode commands retain strict body,
type, device and media-type checks.

The request borrows the receiver's existing bounded plist workspace and wipes
it on every return. No raw message pointer survives. Mode state is tied to
the event service's epoch and generation. Pairing loss, replacement, explicit
stop and disconnect erase local policy without stopping a replacement backend.
The acceptance counter refuses exhaustion without wrapping.

The native composition waits while the mode is unarmed. It publishes the
input channel only after default mode and usable video are both present.
Waiting does not disconnect the receiver. Normal input-owner cancellation,
footer capture, scaling, client leases and disconnect cleanup are retained.
Mode policy alone does not establish video readiness or advertise a HID device.

Seven compiled ARM groups use the actual event parser/service/cipher and an
independent paired phone. They cover authenticated records split across message
boundaries, a live in-flight HID report interleaved with duplicate mode requests,
unsupported modes, malformed fields, wrong media types/devices/paths, parser
erasure, counter exhaustion, replacement and corrupted authentication tags.
Exact encrypted reply plaintexts match the unchanged Rust RTSP reference.

The full USB test replaces the second synthetic lab request with the default-mode
command in every epoch. It retains one enrollment, two trusted reconnects,
nineteen touch acknowledgements, nineteen decoded pictures, eighteen displayed
viewports and held-contact unplug. The first two event sessions retire during
full TEARDOWN, so their mode state is already erased at final capture. The
third session retains its armed state until USB disconnect, then erases it.

The [native run](carplay-hid-mode/native-validation.json),
[independent audit](carplay-hid-mode/checkpoint.json) and
[ARM policy tests](carplay-hid-mode/mode-arm-validation.json) pass.
The [captured phone requests](carplay-hid-mode/phone-mode-requests.json)
record all three actual command bodies and native mode-state ledgers.

Reproduce with the preceding component builds prepared:

```powershell
python carplay-ce/tests/validate_hid_input_mode.py
python carplay-ce/tests/run_usb_hid_mode_native.py --isolated-host
python carplay-ce/verify-usb-hid-mode.py
```

This remains a native integration fixture with synthetic MFi, credentials,
time and physical display policy. Production startup/advertisement, resource
arbitration, `hidCopyInputMode`, non-default input modes, audio/microphone streams,
actual accessory authentication and physical iPhone/car acceptance remain open.
No real phone was connected and no firmware was flashed.
