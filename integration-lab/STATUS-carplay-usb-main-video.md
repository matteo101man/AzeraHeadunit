# Live USB video in the main interface — November 15, 2026

Follow-up: [paired USB touch integration](STATUS-carplay-usb-main-touch.md)
adds real window-message HID delivery using this viewport and video path.

The resident USB test now publishes native decoded video into the actual
GMarket CarPlay page. It no longer creates a separate receiver-owned video
window. The managed resident service, its configuration/store handoff, CE
USB iAP2/NCM driver, lwIP sockets, paired control, timing and event dispatcher
run together with the real GMarket executable and its frame worker.

`ce-frame-writer.c` is the new production receiver-side owner of the named
frame mapping and mutex. It takes complete owned RGB565 images; decoding,
conversion, transport and drawing happen outside its mutex. All lock attempts
are nonblocking. A failed unlock after publication retains a pending commit;
retrying acknowledges that same frame once, without copying or incrementing
the sequence again. Heartbeat calls cannot consume that acknowledgement.
Close retains failed resource ownership, erases only the owned identity, and
preserves the sequence across reconnects. Six compiled ARM test groups cover
full raster copies, heartbeat, contention, malformed input, abandoned locks,
open/close failures, committed retry, replacement mappings and exhaustion.
The 76-byte writer owns handles/metadata; its caller owns conversion storage.

Across one SRP enrollment and two trusted reconnects, the independent synthetic
phone sends six real 800x480 Baseline H.264 frames per USB epoch. The CE decoder
converts them to RGB565 and publishes them with the live resident session and
USB epoch. The real GMarket page draws each one in the centered 600x360 area
at (100,60), above its navigation icons. A separate native probe captures each
actual window viewport through GDI and acknowledges it to pace the test peer.
This pacing makes all 18 frames observable; production remains a single latest
frame slot without per-frame acknowledgements or an accumulating queue.

For the first two sessions, stream closure retires the decoder/frame writer
and hides the UI image before USB detach. Each detach also drains the UI's
reader worker, local cache and DIB. Frame sequences continue 1–6, 7–12 and
13–18 across the three epochs. On the third connection a nineteenth decoded
picture is held without publication or consumption. The authenticated screen
input, a 21-byte partial event and an unanswered committed command remain
live with synchronized timing/control until unplug. Native teardown clears
the decoder working pool/staging, conversion raster and frame owner, retires
the transport sockets and joins all three USB channels before releasing the
backend lease. The UI then hides its last image and drains its resources.

Independent verification retains the pairing, stored-trust reload, signature,
control/event/screen key separation, protocol, USB ownership and resident/UI
checks. It compares all 19 native decoded pictures with independent FFmpeg
output and every pixel of all 18 captured main-window viewports with integer
RGB565 conversion and CE nearest-coordinate scaling. Full-page captures agree
with their viewport and retain the footer. The 19 decoded pictures total
10,944,000 YUV bytes; the UI viewport captures total 7,776,000 RGB565 bytes.
Peak decoder allocation remains 1,490,512 bytes inside its reserved 4MiB pool.
This does not measure total memory use or physical car performance.

Reports and a captured main page are in `carplay-usb-main-video/`.
The existing 11-group ARM pairing UI checks and original-ROM standalone
service/host regressions were refreshed for the current GMarket executable.

Reproduce sequentially:

```powershell
python carplay-ce/tests/validate_frame_writer.py
python usb-sky-menu/source-replacement/build.py --component app
python usb-sky-menu/source-replacement/validate-carplay-ui.py
python carplay-ce/tests/run_service_native.py --isolated-host
python carplay-ce/tests/run_host_native.py --isolated-host
python carplay-ce/tests/run_usb_main_video_native.py --isolated-host
python carplay-ce/verify-usb-main-video.py
```

The USB receiver composition remains an explicit native integration fixture,
not an installed production USB driver/startup package. It uses a private USB
host/abort-fix ROM and synthetic MFi, credentials and timing. Display/HID
capability negotiation, actual touchscreen-to-HID forwarding using this same
viewport, audio/microphone streams, real accessory authentication, DSP support
and physical iPhone/car acceptance remain unfinished. Production capability
advertising and factory takeover remain disabled. Original firmware bytes
are preserved and no firmware was flashed.
