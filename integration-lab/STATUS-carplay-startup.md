# Screen startup policy and RECORD - November 15, 2026

The native control dispatcher now supports an optional authenticated `RECORD`
media callback. The composite session backend prepares an empty 200 reply only
after timing and event setup have committed. The session becomes recorded only
when the entire encrypted reply has entered the transport's owned send queue.
An empty reply is valid for RECORD; SETUP still requires a nonempty owned plist.
Unpaired requests cannot invoke the callback. Backends that omit it retain the
previous unsupported behavior.

Duplicate RECORD commits are idempotent and allocate no extra timing/event
resources. Nonempty requests, premature requests, exhausted cookies and invalid
backend views reject without starting. Full teardown, stop, pairing loss and a
replacement generation invalidate recorded state. Screen-only teardown retains
the initial session. The existing one-use shared-secret reservation survives
teardown and stop. Recorded state uses a bit in that ledger, preserving the
203744-byte session and 484440-byte control context sizes. `CP_CHANNEL_MEDIA`
adds one optional callback and is now 20 bytes on ARM; dependent components must
be rebuilt together.

The explicit projection profile flag `CP_PROFILE_SCREEN_POLICY` adds
`modes.resources` to `/info`: main screen resource 1, Take type 1, priority 100,
and take/borrow/unborrow constraints 100. The schema and constants follow pinned
[LIVI info.rs](https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/livi-cp/src/info.rs).
This adaptation advertises only the implemented screen resource. It does not
claim audio or application-state management. The default control-only and
display/touch-only profiles remain unchanged; the policy is explicitly selected
by the native startup fixture. The profile still occupies 68 bytes.

Neither the initial policy nor a committed RECORD grants presentation or touch.
Only the phone's authenticated current-ownership notification does that. This
separation follows Apple's [resource-management overview](https://developer.apple.com/videos/play/wwdc2016/723/).
The native fixture gates initial frame configuration, frame publication and
input on recorded session state, while retaining notification-based ownership
gates. The phone peer independently decodes the policy, sends RECORD and waits
for its reply before sending its first ownership notification and video.

Seven new RECORD ARM groups cover real paired control encryption and independent
RTSP bytes, final-byte commit, duplicate calls, partial reply stop/timeout,
teardown, missing dependencies, bad callback output and stale generations. Six
profile encoder and six profile connection groups cover the optional policy,
unchanged defaults and encrypted `/info` replies. Sixteen affected pairing,
session, event and input regression suites were refreshed after the dispatcher
change.

The [RECORD ARM report](carplay-startup/record-arm-validation.json),
[profile encoder report](carplay-startup/profile-arm-validation.json),
[profile connection report](carplay-startup/channel-profile-arm-validation.json),
[native report](carplay-startup/native-validation.json) and
[independent audit](carplay-startup/checkpoint.json) state the exact tested scope
and source hashes.

```powershell
python carplay-ce/tests/validate_record.py
python carplay-ce/tests/validate_session_setup.py
python carplay-ce/tests/validate_projection_info.py
python carplay-ce/tests/validate_projection_channel.py
python carplay-ce/tests/run_usb_startup_native.py --isolated-host
python carplay-ce/verify-usb-startup.py
```

This establishes a tested screen-only startup path, not complete CarPlay
compatibility. The minimal resource policy has not been accepted by a physical
iPhone. Runtime Take/Untake, full application-state negotiation, native
camera/call/display priority, audio/microphone routing, real MFi authentication,
shipping receiver installation and physical car/phone acceptance remain open.
Dimensions/FPS, time, credentials and accessory authentication remain synthetic
fixture policy. No factory firmware was flashed.
