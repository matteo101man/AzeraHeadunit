# Native CE CarPlay video decoding — November 14, 2026

The headunit can now decode and draw the received test video on Windows CE.
`h264-software.c/.h` wraps the pinned plain-C h264bsd decoder with a bounded
caller-owned allocator and owned mutable bitstream staging. Upstream C sources
remain unchanged. This gives the emulator a real software path while the
vendor DSP command ABI and hardware acceptance remain unfinished.

The initial supported format is Baseline H.264, at most 800x480 coded pixels,
one SPS/PPS, at most two reference frames, no cropping or output reordering.
AVCC configuration and NAL lengths/types are validated before use. Identical
in-band parameter sets are accepted; changes require a new decoder lifetime.
Unsupported formats, invalid bitstreams, allocation failure and output timeout
fail closed. Frames with concealed macroblock errors are not exposed.

Only one decoder is active per process. Its context is 1,160 bytes; allocation
stays inside an explicitly supplied 1–16MiB pool. The native tests reserve 4MiB
and use a 1MiB staging buffer. Peak decoder allocations for this six-frame
WVGA stream are 1,490,512 bytes. A borrowed YUV420 frame blocks further decoding
until consumed; stop/failure erases pool, staging, configuration and views.

`yuv-rgb565.c/.h` converts planar YUV420 using integer arithmetic, with explicit
full/studio range and BT601/BT709 matrix support. The optimized loop shares each
chroma calculation across its four luma pixels. It preserves every output bit
while reducing native-test render cost from 37–38 to 28–29 guest milliseconds
per frame. These are emulator guest timings, not measured car performance.

`ce-video-surface.c/.h` owns a real top-down RGB565 GDI bitmap and DC, presents
frames into a CE window and retains resources for retry if cleanup fails. It
wipes the owned pixel bitmap before deleting it. It does not publish readiness
or implement phone negotiation, frame pacing or the normal projection UI.

Six ARM groups pass: exact decode of six 800x480 frames, single-decoder admission
and complete wipe, malformed/unsupported configuration and frames, dimension
limits and bounded-pool exhaustion with a canary outside the supplied pool,
stale epoch/token and held-output timeout, and RGB conversion against a full
WVGA reference plus 24 range/matrix/color-edge cases. The 3,456,000 decoded
YUV420 bytes match independent FFmpeg output exactly:
`e2144e86958df3deb307a35945c77279447e2884bf7035d0e841191fe3536a6c`.

The standalone original-ROM native test decodes those same access units, draws
all six frames into a fullscreen CE window, and reads the displayed pixels back
through GDI. Both decoded YUV and the RGB565 display readback match independent
references. Decoder buffers, both bitmap/DC groups and the window/class retire.
Reports are under `carplay-h264-video/`.

The combined original-ROM network test replaces the earlier file-only screen
consumer with that decoder and GDI surface. Paired initial SETUP, synchronized
timing and bidirectional events remain active. Six authenticated TCP screen
frames decode and display on CE while the separate UI process exercises four
encrypted touch reports, graceful client close and vanished-window lease
release. The input viewport matches the displayed 800x480 surface. Full
teardown retires two unanswered commands, partial event input, decoder/GDI
resources, sockets and child-process ownership. Independent verification
rederives pairing/event/screen keys, checks native decoded pixels and actual
display readback, and retains all prior control/timing/input cleanup checks.
Reports are under `carplay-h264-session/`.

```powershell
python carplay-ce/tests/validate_h264_software.py
python carplay-ce/tests/run_h264_video_native.py --isolated-host
python carplay-ce/verify-h264-video.py
python carplay-ce/tests/run_h264_session_native.py --isolated-host
python carplay-ce/verify-h264-session.py
```

This closes the PC-only-decoding limitation for the tested TCP path. The normal
GMarket projection screen, USB decoder integration, audio/microphone media,
display/HID capability negotiation, actual MFi and physical iPhone/car acceptance
remain unfinished. High-profile/CABAC, cropping and higher resolutions are not
claimed. The hardware DSP path and real-world sustained frame rate still need
work. Fixture credentials/time and an Ethernet bridge are used; PC decoding is
only an independent reference. Factory takeover and production capability
advertising remain disabled; no firmware was flashed.

The backend is [h264bsd](https://github.com/oneam/h264bsd) at commit
`42bcb5d753ad86d84903354bf3c68423c28adb7b`; source hashes, AOSP Apache-2.0 and
standalone MIT notices are retained in `../carplay-ce/third_party/h264bsd/`.
