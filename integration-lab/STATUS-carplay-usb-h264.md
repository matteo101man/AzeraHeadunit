# Native CE video over resident USB — November 14, 2026

The actual resident service/UI USB test now uses the native ARM H.264 decoder
and RGB565 GDI surface. The CE USB driver carries iAP2/NCM, and the existing lwIP
control, timing, event and screen sockets run over it. An unknown synthetic
phone enrolls once through the UI-authorized window, then authenticates two
trusted reconnects from the configured CE store. The normal GMarket process
remains running throughout; video currently uses a separate lab window.

Each USB connection receives, decrypts, decodes and displays six real 800x480
Baseline H.264 frames. The first two video windows retire on stream closure,
returning the UI without waiting for physical USB detach. Decoder pool/staging,
both GDI bitmap/DC groups and window/class ownership clear before the USB owner
releases its backend lease. The decoder's output tokens remain monotonic across
reconnects: 6, 12, then 19.

On the third connection, the receiver decodes a nineteenth picture but holds
its borrowed YUV output without drawing or consuming it. Its authenticated
compressed screen record is also held; the event parser has a 21-byte partial
message and the command service has an unanswered committed command. Control
and synchronized timing remain live until USB unplug. The held picture's
captured pixels match the source, and the native owner records all of these
live states before cancellation. Unplug erases the decoded picture, compressed
buffers and keys, event/command state and decoder working pool, retires GDI and
media sockets, joins all three USB channels, then releases the backend lease.

Independent verification retains the full UI, service configuration, one SRP
enrollment, two trust reloads, pairing signatures, per-epoch control/event/screen
keys, source hashes and USB ownership checks. It additionally compares every
native decoded frame against FFmpeg pixels, checks actual GDI display readback
for all three epochs, checks the held nineteenth picture, and verifies native
cleanup and protocol-close records. The 18 displayed frames and one held frame
total 10,944,000 decoded YUV bytes. Peak decoder allocation stays at 1,490,512
bytes inside its reserved 4MiB pool, with a 1MiB staging buffer.

The existing 34 RTSP requests (19 encrypted), initial setup, clock sync, seven
typed event commands, six matched out-of-order command replies and six lab
request callbacks remain checked. There are no guest-side Ethernet file bridge
calls in this USB run. The test's timing records are guest measurements;
sustained frame rate and physical car performance remain unmeasured.

![Native CE window during the encrypted USB test, showing a synthetic test pattern](carplay-usb-h264/native-usb-video.png)

Reports are in `carplay-usb-h264/`. Reproduce sequentially:

```powershell
python carplay-ce/tests/run_usb_h264_native.py --isolated-host
python carplay-ce/verify-usb-h264.py
```

This closes USB decoder integration for the tested resident path. The normal
GMarket projection surface/input routing, display/HID capability negotiation,
audio/microphone streams, real MFi authentication, DSP acceleration and physical
iPhone/car acceptance remain unfinished. The fixture uses a private USB host
and abort-fix ROM, synthetic credentials/MFi/time and lab event callbacks.
Production capability advertising and factory takeover remain disabled. The
original firmware is unchanged and no firmware has been flashed.
