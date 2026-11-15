# Native CE touch-to-CarPlay input — November 14, 2026

`hid-touch.c/.h` ports the LIVI two-contact HID descriptor and 12-byte report
format. Device metadata associates the touch UUID with an explicit display
UUID. It encodes an owned binary plist; it does not automatically enable or
advertise input. Pixel maxima are restricted to 1..32767 because the descriptor
uses a signed 16-bit HID logical maximum. The report encoder validates fixed
contact slots, coordinates and contact state. The native CE pen supplies one
contact; the second slot stays released.

`touch-input.c/.h` maps an explicitly configured visible viewport to those
logical coordinates with integer arithmetic. Pointer-down in a letterbox bar
is ignored, while an existing gesture clamps to the viewport edge. Adjacent
drag samples coalesce, preserving down/up transitions. A 16-report queue limits
memory and preserves reports when the encrypted command service backpressures.
If overloaded, it discards unsent gestures and prioritizes an all-up report,
blocking new gestures until that release enters the ordered command service.
Focus loss, cancel mode and capture loss also queue all-up. Disconnect/stale
generation erases the input rather than replaying it on a new phone session.
The complete input owner is 344 bytes and performs no floating-point work.

Eight ARM groups pass. Device plists/descriptors and 72 reports match the
unchanged pinned upstream Rust HID, plist and numeric modules, with only the
device's human-readable name changed to Azera Touchscreen in the test wrapper.
The tests exercise letterboxing, integer rounding, extreme coordinates, drag
coalescing, queue overload, focus/capture loss, eight-command transport pressure,
stale generations, stop erasure and invalid viewports. The actual paired event
cipher produces independently decrypted HID commands from the input owner.

The original-ROM native test creates a hidden window through the real CE
window manager. `SendMessageW` delivers pen-down, pen-up, another pen-down and
focus-loss messages to its WndProc, which calls the production CE message
adapter. The headunit sends three HID commands across the actual paired TCP
event channel: down at (0,0), up at (800,480), and a focus-loss all-up at
(401,241). The latter replaces an unsent down. The independent peer returns
out-of-order HTTP/RTSP replies while pipelined requests, clock synchronization
and six authenticated H.264 frames still run. Full teardown erases an unanswered
command and incomplete inbound event message. Window destruction, class
unregistration and complete input erasure pass.

The independent verifier derives event keys from the signature-checked pairing
exchange, decrypts and compares all three touch reports, and retains the
existing control, timing, video-pixel, source/hash, original-ROM and socket
cleanup checks. Reports are in `carplay-touch-input/`. Reproduce sequentially:

```powershell
python carplay-ce/tests/validate_touch_input.py
python carplay-ce/tests/run_touch_input_native.py --isolated-host
python carplay-ce/verify-touch-input.py
```

This proves the production input module and a CE test-window route. The normal
headunit projection WndProc, pointer capture, visible projection surface and
receiver display/HID capability wiring remain unfinished. The regular receiver
continues to advertise empty displays/HID rather than claiming a usable
projection screen. The test uses fixture credentials/time, an Ethernet bridge,
lab callbacks and PC video decoding; it does not prove physical digitizer
behavior, real MFi, CE video/audio playback or a real iPhone CarPlay session.
Factory takeover remains disabled and no firmware was flashed.

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI).
The pinned reference source, commit and hashes are recorded in
`../carplay-ce/tests/reference/hid-source.json`; license terms are retained in
`../carplay-ce/LICENSE` and `../carplay-ce/NOTICE`.
