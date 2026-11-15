# Video inside the main CarPlay page — November 14, 2026

The normal GMarket application now consumes the decoded frame channel and
paints video inside its CarPlay page. A persistent worker opens and reads the
CE mapping; the UI owns the DIB and performs GDI drawing on its own thread.
The shared-frame mutex is released before copying to the local handoff cache,
and the local cache mutex is released before drawing. UI lock attempts have
zero timeout. There is one latest-frame cache, with no growing video queue or
thread creation per frame. Waiting for the first image uses a slower retry;
active frame reads run at 20ms and the existing animation timer paints at 40ms.
These intervals describe scheduling policy, not measured physical frame rate.

The page accepts only fresh verified public receiver status and frames from
the same receiver session and USB epoch. The worker pins the stream revision.
The image must fit below the title and above the existing navigation bar and
be horizontally centered. The tested 800x480 stream draws at 600x360, starting
at (100,60). The five 48px-tall footer controls remain visible and usable.
Video replaces the pairing controls while present. Video taps are currently
consumed; forwarding actual contacts to the HID input owner remains open.

The worker refreshes the cache lease only from successful shared-header
validation. A busy frame mutex cannot refresh it. Withdrawal, stale metadata,
abandoned locks or a changed stream retire the worker. A page change, receiver
identity change or cooperative app shutdown stops it and hides the UI image.
Worker cleanup erases its staging/cache pixels and closes the frame reader.
The UI wipes its DIB and retains ownership of GDI objects on cleanup failures.
A new worker starts only after the old one is joined and its local mutex is
closed. The app's shutdown drain now includes the video worker and surface.

The native test runs the actual built GMarket executable on the unchanged
original CE ROM. A separate publisher supplies real decoded Baseline H.264
through the production frame protocol, with fixture public receiver status.
The test opens CarPlay through real pen messages, observes all six displayed
sequences, captures each actual window viewport through GDI, leaves via the
Home icon after frame three, waits for all video resources to drain, and
returns through Phone/CarPlay. The static third frame is copied again after
reopening: two worker lifetimes and seven UI copies for six distinct images.
Publisher withdrawal hides the image. The app then exits cooperatively and
the parent joins it with exit code zero.

Independent verification compares all six native decoded YUV frames with
FFmpeg and every pixel of all six 600x360 GDI captures with an independent
integer RGB565 conversion and CE nearest-coordinate scaling. The complete
800x480 page capture contains the same viewport and the footer. Source hashes,
original-ROM imports, frame acknowledgements and native resource retirement
are checked. Reports are in `carplay-main-video/`.

![Actual GMarket page with a synthetic H.264 test image](carplay-main-video/main-page.png)

Reproduce sequentially:

```powershell
python usb-sky-menu/source-replacement/build.py --component app
python carplay-ce/tests/run_frame_app_native.py --isolated-host
python carplay-ce/verify-frame-app.py
```

The additional UI image storage is bounded at two 768,000-byte buffers plus
one coded-size RGB565 DIB of up to 768,000 bytes, in addition to the mapping
and pre-existing scene buffers. This is not total process memory or a physical
performance measurement. The ARM decoder remains outside GMarket.

The live resident USB receiver still needs to publish into this channel; the
earlier USB test decodes into a separate lab window. Public receiver status in
this new run is a local fixture, and encoded access units come from files.
Touch-to-HID routing, display/HID negotiation, audio/microphone streams, real
MFi authentication, DSP acceleration and physical iPhone/car acceptance remain
unfinished. Capability advertising and factory takeover remain disabled.
No firmware was flashed.
