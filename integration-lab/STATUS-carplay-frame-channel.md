# CarPlay frame channel — November 14, 2026

The receiver now has a bounded RGB565 frame channel for handing decoded video
to a separate Windows CE interface process. This is the next component toward
putting projection inside the normal GMarket page. The normal page is not yet
wired to it; the native test uses a separate CE viewer.

`video-frame.c` publishes one complete top-down RGB565 image, up to 800x480,
through `AzeraCarPlay.Frame.v1`. The mapping is 768,128 bytes, including a
128-byte header. Public metadata carries receiver session, USB epoch, stream
revision, sequence, heartbeat and the destination rectangle. It carries no
keys, phone identifiers, pointers or decoder state. The channel is local IPC,
not an authentication boundary against other privileged CE processes.

Conversion happens outside the named mutex. Publication marks the image
incomplete before copying pixels and marks it ready only after the copy.
Readers copy completed pixels into owned storage under the mutex, then release
it before GDI drawing. An interrupted publication, changed identity, malformed
header, abandoned mutex or expired heartbeat invalidates the frame. A static
image stays available while the producer refreshes its heartbeat. The CE
reader also expires its last locally validated lease after 1.5 seconds, so a
persistently busy mutex cannot keep an old image valid indefinitely. Resource
cleanup is retryable; failed unlocks cannot silently consume an unseen frame.
Stop erases the owned mapping and preserves the owner's sequence counter.
An old publisher cannot erase a replacement session's mapping.

Seven compiled ARM test groups cover full WVGA copies, exact layout, geometry,
identity changes, freshness, lock contention, abandoned locks, interrupted
publication, destination capacity, counter exhaustion and injected cleanup
failures. These use mocked OS calls; the following native run checks real CE
calls separately.

On the unchanged original ROM, a native publisher decodes six real Baseline
H.264 frames with the existing bounded ARM decoder. It converts and publishes
each frame through the named mutex/mapping. A child CE process uses the
production reader and a separate DIB to draw each completed image into a
centered 640x384 rectangle at (80,48). The test uses per-frame acknowledgements
to observe all six images; the production channel itself remains a single
latest-frame slot, with no growing queue. The viewer does not borrow shared
pixels while drawing.

Independent verification compares all 3,456,000 decoded YUV bytes with FFmpeg,
all six 768,000-byte reader copies with an integer RGB565 reference, and every
pixel of the 491,520-byte GDI viewport readback with nearest source-center
scaling. Pixels immediately outside all four viewport edges retain the pale
blue background. Publisher withdrawal invalidates the reader. Shared pixels,
reader cache, decoder pool/staging, DIBs, DCs, window, class, child process and
mapping/mutex handles all retire. Peak decoder allocation is 1,490,512 bytes
inside its reserved 4MiB pool; this is not a measurement of total memory use.

Reproduce sequentially:

```powershell
python carplay-ce/tests/validate_video_frame.py
python carplay-ce/tests/run_frame_native.py --isolated-host
python carplay-ce/verify-frame.py
```

Reviewed report snapshots are in `carplay-frame-channel/`. The native run uses
file access-unit fixtures and the original CE ROM. The earlier resident USB
test separately verifies live paired control/timing/events and native video
decoding; this frame channel is not yet connected to that network path.

Remaining integration: publish from the managed receiver, consume through a
persistent GMarket worker with bounded caches, paint on the UI thread, and bind
actual touchscreen input to the same session/epoch/revision and rectangle.
Page changes, focus loss, stale frames and reconnects must cancel active input
and hide old pixels. Display/HID negotiation, audio/microphone streams, real
MFi authentication, physical iPhone/car acceptance and performance validation
remain open. Production capability advertising and factory takeover remain
disabled. No firmware was flashed.
