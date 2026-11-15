# Main-window CarPlay touch over paired USB — November 15, 2026

This checkpoint connects the actual GMarket touch worker to the production
projection-input owner, touch encoder and encrypted event-command service in
the native CE USB integration fixture. It retains the centered 600×360 video
viewport at (100,60), native H.264 decoding, USB ownership and stored pairing
from the earlier main-video checkpoint.

The [native run](carplay-usb-main-touch/native-validation.json),
[independent audit](carplay-usb-main-touch/checkpoint.json) and refreshed
original-ROM service/host regressions pass. The audit checks 26 typed event
commands, nineteen native decoded pictures and eighteen displayed viewports.
The evidence reports are saved in `carplay-usb-main-touch/`.

The phone peer decrypts and independently checks nineteen real window-message
HID reports across one enrollment and two trusted reconnects. These cover down,
move, an outside drag clamped to the screen limits, release over the footer,
focus-loss all-up and a final contact held during unplug. Coordinates use the
displayed viewport and the explicit lab HID descriptor's 800×480 logical maxima.
The footer release must leave the projection page open. Each report receives
an authenticated response with its exact command sequence number.

The receiver takes and acknowledges detached input work under the named IPC
mutex, then applies it and queues HID commands outside that mutex. A busy
acknowledgement retries the same work without replaying it. Input mappings,
handles, owner state and detached work retire before the backend lease. The
third disconnect also holds the nineteenth decoded picture, its authenticated
screen record, a partial event request and an unanswered command.

The longer test exposed a fixture lifetime mismatch: its synthetic authentication
peer exited after 180 wall-clock seconds, taking the Linux phone peer down
mid-session. The dedicated long-test build changes only that wrapper lifetime
to 480 seconds. The upstream authentication handler and synthetic coprocessor
are unchanged, and the short component-test executable is preserved. Receiver
response and partial-record deadlines are unchanged. The deliberately unanswered
command is queued only once the unplug test's held picture is ready.

The independent verifier retains the existing USB, pairing, cryptographic,
stored-trust, resident-service, native decoder and exact UI-pixel checks. It
also checks each decrypted HID report against the pinned Rust reference, each
phone acknowledgement, input cancellation and native teardown records. The
long peer's generated source must differ solely in its fixture lifetime.

Run sequentially after preparing the existing component builds:

```powershell
python carplay-ce/tests/build_long_mfi_reference.py
python carplay-ce/tests/run_service_native.py --isolated-host
python carplay-ce/tests/run_host_native.py --isolated-host
python carplay-ce/tests/run_usb_main_touch_native.py --isolated-host
python carplay-ce/verify-usb-main-touch.py
```

This remains an explicit integration fixture using a private USB host/abort-fix
ROM and synthetic MFi, credentials and timing. It does not establish physical
iPhone/car acceptance or physical performance. Shipping receiver startup,
display/HID negotiation, audio/microphone streams, actual accessory authentication
and hardware acceptance remain open. Production capability advertising and
factory takeover remain disabled; no firmware was flashed.
