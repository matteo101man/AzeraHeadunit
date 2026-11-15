# Recognizable CarPlay emulator preview — November 15, 2026

The rainbow bars, diagonal stripe and pixel blocks were FFmpeg's `testsrc2`
diagnostic pattern, not the intended interface. Independent decoder/pixel checks
confirmed that the CE renderer was reproducing that input correctly. The visible
demo should have made its diagnostic purpose clear.

The new visible integration scenario supplies a recognizable dashboard instead:
map illustration, music controls, large icon buttons and the existing Aero
artwork. Its colors match the surrounding headunit interface. Small route and
progress changes keep this a real encoded multi-frame stream. The six input
frames retain a conspicuous **SIMULATED PHONE** label; navigation and music
content are illustrations, and the buttons do not launch real phone apps.

![Actual CE window readback](carplay-phone-preview/native-page.png)

This screenshot comes from the actual CE GMarket window after USB iAP2/NCM,
pairing, encrypted H264 reception, native decoding, RGB565 conversion and frame
IPC. It is not a local overlay replacing phone video. All 18 native displayed
frames are independently compared with the reference decoder. The existing
three-cycle control/event/touch and native PCM/DMA assertions also pass with
the new dashboard stream. Diagnostic codec vectors remain available unchanged
for regression tests; the new visible scenario uses the dashboard by default.

```powershell
python carplay-ce/tests/run_usb_phone_preview_native.py --isolated-host
python carplay-ce/verify-usb-phone-preview.py
python carplay-ce/tests/archive_phone_preview.py
```

The [saved inputs, native readback and reports](carplay-phone-preview/) have a
SHA-256 manifest. The preview demonstrates the renderer and interface layout;
it does not finish Apple CarPlay, add real phone apps or establish physical
iPhone/MFi/car acceptance. Incoming real phone video is not replaced by this
fixture. The audio lifecycle scenario also uses the dashboard for visible runs.
