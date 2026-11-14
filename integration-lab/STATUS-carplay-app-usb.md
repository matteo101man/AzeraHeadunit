# CarPlay app and USB receiver together — November 14, 2026

The actual standalone headunit app now passes a combined native emulator test
with the CE CarPlay control receiver. A pen contact on Phone → CarPlay → Pair
opens permission through the app worker and public mailbox. The receiver consumes
that permission at RTSP setup, enrolls the independent fixture phone into CE
storage, verifies it, then processes encrypted control requests. A private probe
launches both components; production startup is still unfinished.

The same app remains open for two USB reconnects. Both load CE trust and verify
without another Pair action. The app observes the correct publisher generation,
verified state and one saved phone in each epoch, and returns to unavailable
after each disconnect. Its process exits cooperatively at the end. The receiver
retires its protocol keys, policy adapter, publisher and USB/network handles.
The attempt count remains one across all three epochs. A malformed mailbox
operation is rejected before the successful touch-driven Pair command without
dropping the USB receiver.

Screenshot review caught an ambiguity: the generic unavailable-status renderer
hid the distinction between verified phone control and unfinished projection.
The page now shows separate animated check and unavailable icons, each with a
48-pixel touch target and its own explanation. Tapping the check explains the
encrypted phone control connection; tapping unavailable explains the missing
video/audio projection. The combined native probe also taps both explanations.
This retains icon controls and the existing Aero colors, outlines and bounce.

Validation:

- 11 current actual-app ARM UI groups pass, including both status explanations,
  worker commands, late acknowledgements, stale generations and shutdown faults.
- The updated app/publisher test passes on the original ROM, including the
  existing settings/lifecycle suites and shutdown/restart (`000003BF`).
- The combined native UI/USB run passes all 14 app observations, one enrollment,
  two trust reloads, three verifications and nine encrypted requests. Independent
  Linux phone crypto and the unchanged Rust wire/plist oracles check the actual
  24-request exchange, 2,369 request bytes and 3,928 response bytes.
- `carplay-ce/verify-app-receiver.py` checks current source/build hashes, the
  actual raw UI flags, policy records, trust files, phone traffic, successful
  release barriers and cooperative cleanup. It also verifies the existing ARM
  protocol and native USB regression evidence through the parent verifier.

The combined harness uses the private USB emulator and private ROM copy with
the previously documented abort fix. The original firmware remains unchanged.
Its first-phone scheduling barrier waits for app permission; the independent
phone pauses after encrypted info until the UI has observed verification. Those
are test barriers, not protocol success responses or production admission code.
All entropy and credentials are fixtures. Original-ROM UI acceptance and this
private USB run are separate scopes.

The report's `nativeAppUIAndUSBReceiverTested` and
`normalAppUIAndUSBTogetherTested` are true. Its legacy `normalAppIntegrated`
flag remains false because production startup is not installed or enabled.
No real accessory authentication, usable CarPlay projection, physical iPhone,
physical vehicle or unplug-during-save/provider-work acceptance is claimed.

Remaining: managed production receiver startup, persistent readiness before a
phone connects, real accessory authentication, media negotiation/video/audio,
CarPlay input forwarding and physical phone/car acceptance. Other project work,
including Android, ESP32, PC access and native vehicle services, remains open.

Current reports and reviewed screenshots are in `carplay-app-usb/`. Generated
executables, ROMs, local SDKs and test credentials remain excluded from Git.

![Verified control and unavailable projection](carplay-app-usb/verified-control.png)

![Verified phone explanation](carplay-app-usb/phone-detail.png)

![Projection explanation](carplay-app-usb/projection-detail.png)
