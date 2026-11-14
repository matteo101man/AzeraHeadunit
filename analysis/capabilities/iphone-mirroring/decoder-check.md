# H.264 decoder check for iPhone screen mirroring (read-only research, 2026-10-12)

## Verdict

**(a) A hardware (DSP-offloaded) H.264 decoder is present.** It runs on the OMAP3530's IVA2.2 C64x+ DSP.
The ARM side reaches it through two stream drivers: `DSP1:` (dsp_bridge.dll) is the transport, and
`VID1:` (VideoDev.dll) gives a command-level decode API. The OEM video player LibMMCodec.dll already
uses it for DivX, XviD, H.264, WMV and MPEG-2 files, and for the T-DMB transport stream path. Decoded
frames go to a DirectDraw YUV overlay (DSS video pipeline), so displaying them costs little.
Gaps that are still open: the supported H.264 profile (CABAC/High is unconfirmed, and there is an
"Unsupported H.264 Profile" error path), the real decode throughput, and the exact IOCTL struct layouts.

## 1. SoC / CPU: TI OMAP3530 (Cortex-A8 + C64x+ DSP + PowerVR SGX530)

| Evidence | Source |
|---|---|
| Kernel UART banner `Hyundai Autonet Windows CE Kernel for EVM 3530,Built Nov 17 2011` | analysis/emulator-tools/azera-ported-console.txt (original-os.nb0 booted in CERF) |
| `EVM3530-` @0x2c98; `evm3530_bus.pdb`, `omap3430_dma.pdb`, `omap3430_spi.pdb`, `omap3430_rtc.pdb` (BSP built from the OMAP34xx/35xx tree) | analysis/firmware/original-os.nb0 |
| `PowerVR SGX 530` @0xaacbdc, `SGX revision = %u.%u.%u`; ROM has srvkm.dll, libGLESv1_CM/libglesv2/libopenvg | original-os.nb0, rom-module-list.txt |
| IVA2 MMU at PA 0x5D000000 (8-entry TLB) had to be modelled before dsp_bridge would load its DSP program | analysis/firmware/desktop-emulation-findings.md ("IVA boot path") |
| 256 MiB contiguous RAM (OEMAddressTable KVA 0x84000000 -> PA 0x80000000, 0x100 MiB) | desktop-emulation-findings.md |

The `omap2430_*` driver names and the dsp_bridge string "ARM11 timed out waiting for DSP alive" are left
over from an OMAP2430 code base. The silicon is OMAP3530. Typical clocks are an ARM Cortex-A8 at
500-720 MHz with NEON, and the C64x+ at about 360-520 MHz. No MHz/OPP string was found, so the exact
operating point (OPP) is unknown.

## 2. Hardware video decode stack (custom, not TI DSPLink, Codec Engine or OpenMAX)

Search results: no `dsplink*`, `cmem`, `*.x64P`, `*.dll64P`, OMX or DMAI files exist anywhere.
There is no `quartz.dll`, no `*.ax`, and no DirectShow or WMV filter in the 189 ROM modules or the
backups. The stack is an OEM/third-party "shuttle" design:

**Registry** (analysis/platform-registry-readable.txt, a live-unit snapshot):
- `Drivers\BuiltIn\ARMDSP`: Prefix=DSP, Dll=dsp_bridge.dll, Order=64. Active as `DSP1:` (Active\40).
- `Drivers\BuiltIn\VideoDev`: Prefix=VID, Dll=VideoDev.dll, Order=144. Active as `VID1:` (Active\47).
- `Drivers\BuiltIn\DMB`: Prefix=DMB, Dll=dmb.dll. Active as `DMB1:`. `CAMERA` (CAM1:, IRQ 24) is also present.

**dsp_bridge.dll** (Windows\, 2,465,792 bytes; .text 0x2581fc; exports DSP_Init/Open/IOControl/Close/...):
- Contains the whole DSP program as a raw blob (not TI COFF). The ARM driver code starts at about 0x250000.
- DSP-side strings: `Instantiated Video Codec Handler Task` @0xf0b08; `H.264 Decoder Initialize Command` @0xf0b30;
  `H.264 Decode Command` @0xf0c0c. There are matching MPEG1/MPEG2/MPEG4/DivX 3.11/WMV9 init and decode
  commands @0xf0b54-0xf0c88. `Decode Time in ms = %d` @0xf0cd0; `Decode Compose Frame for Stream %d` @0xf2938.
  The blob also has a VC-1 decoder (`vc1DECMB_*`, "Coded width bigger than max coded width"), an image
  task (JPEG/BMP/GIF/PNG/TIFF, "Image Resize Command"), `4:2:0 to BT656 conversion`, and audio codecs
  (`ADS 4245/4251/4260/4262/4270/4280`, AC-3).
- ARM-side strings: `RDRV_DSP_ReloadDSPProgram`, `RDRV_DSP_InitShuttle`, MBOX_* (OMAP mailbox),
  `DspMmuFaultIst`, `DSP_RunCmd TIMEOUT`, `DSP_RunCmd RESTARTED after DSP fault`. Commands are
  `VIDEO_GetDspCmd`/`VID_SetArmCmd`/`VIDEO_GetDspReply` mailbox pairs.

**VideoDev.dll** (60,928 bytes; exports VID_Init/Open/IOControl/...; it opens `DSP1:` through `CBridgeInterface`):
- Decode command fields (debug strings): `m_DecInitCmd.params.{streamNum,codecType,priority,xSize,ySize}`;
  `m_DecodeCmd.params.{streamNum,curFramePtr,inputPacketPtr,inputPacketLength,refFramePtr,rotateOutput,seiMessagePtr,outputStride}`;
  `m_VidMemQuery.params.{maxNumberOfReferenceFrames,maxEncodedXsize/Ysize,maxSystemXsize/Ysize}`, `...h264d.framesInDisplayOrder`.
  Buffers are passed as physical addresses into DSP-shared memory.
- Error paths: `ProcessDecodeRsp: Unsupported H.264 Profile`, `Invalid Dimensions - too many Ref Frames`,
  `CVideoDecoder::CheckAvailableDecoders:Unsupported Codec`, `Attempting to reload DSP object...`.
- It also has H.264 and MPEG-4 encoders (`h264e.profile/level/useCabac`, `mp4140jvt`, `mp4190e`), image
  decode, `m_ProcCmd` resize/colour-space conversion (`inputWidth..outputBufWidth, colorSpace, scale`) and ImageFX.

**IOCTLs** used by LibMMCodec.dll (recovered from constants in the Ghidra corpus,
analysis/internal-audio/corpus/LibMMCodec.dll/functions/*.json):

| Code | Meaning (from adjacent strings and callers) | Function |
|---|---|---|
| 0x220804 | shared phys buffer / setup (called by appInit) | 00112b94, 001134d4 |
| 0x220808 | IOCTL_VDEV_VID_DECINIT | 00112d44 |
| 0x22080C | IOCTL_VDEV_VID_DECODE (one call per frame) | 00112e18 |
| 0x220810 | IOCTL_VDEV_VID_DEC_DEINIT | 00112ea8 |
| 0x22081C | reload/reset (called from mafInvokeSTOP "try to reload DSP") | 00112f40 |
| 0x220824 / 0x220828 | audio decode / audio cleanup | 0011354c / 001133c0 |
| 0x220838 / 0x22083C / 0x220844 / 0x220884 | IMG_DECINIT / img decode / img ... / IMG_QUERYINFO | 00113098 / 00113180 / 00113260 / 00112fb8 |
| 0x220854 | DSP version (`VE=%08X VD=%08X AE=%08X AD=%08X` capability masks) | 001135c4 |

`VID1:` is opened in 001129d8 ("VideoDev: Can't open device").

**LibMMCodec.dll** (My Device/DiskA/application/AV, 615,424 bytes; imports only COREDLL, DDRAW!DirectDrawCreate, LibComm):
- FourCC table `divxxvidDIVXMJPGXVIDh264H264WMV3DIV3MP43WMV2M4S2WMV1DX50div3` @0x8704, plus `avc1` @0x7a54.
  Parsers: AVI, ASF, MP4, MPEG-2 PS, and TS (`bsiTSDParserInit: H264 Video`).
- Limits and tuning: `bsiThread: file dimension greater than 1280x720` (the player caps input at 720p);
  `checkVideoBitRate(): Video bitrate(%d) is heigher than limit(%d)`; `CheckDecodingTime: decoding time(ms)...
  decoding rate(%)` (the OEM benchmarks the DSP before playing); `mafCapCount ... FPS %d`.
- `H264(H263) Codec is not support !` and `WMV Codec is not support !` are gated by the DSP version masks.
  The H.264 enable bit should be confirmed on the car (log of IOCTL 0x220854).
- Exports: lmmCodecInit/Open/Play/ShowVideo/SetVideoSize/NotifyDMBState/... (file-based player API, driven by HGAMedia.exe).

**T-DMB:** dmb.dll is only the INC T3500 baseband driver (I2C1 plus SPI3 DMA delivering TS, test
path `\Diska\MAP_video006.ts`). It has no decoder. DMB video is H.264 in TS. It is demuxed by
LibMMCodec's TSD parser and decoded on the DSP. That shows the DSP H.264 path handles at least
T-DMB-class baseline streams (320x240 and up).

**Software fallback:** no software H.264 decoder ships on the ARM side (no ffmpeg/avcodec strings). A
custom NEON software decoder on the Cortex-A8 would manage roughly 480x270 to 640x360 baseline at 30 fps,
and 800x480 would be marginal.

## 3. Display path

- Panel: 800x480 (analysis/capabilities/touch-driver-analysis.md). `ddraw.dll` (DirectDrawCreate/Clipper/EnumerateEx) sits on `ddi.dll`, the OMAP DSS GPE driver.
- ddi.dll strings: FourCC lists `YV12YUY2UYVYYUYV` @0x10ee4 and `UYVYYUYVYVYUYUY2` @0x2ea00. `DDraw ShowOverlay - already showing 1 overlays`
  means one overlay at a time. It also has `Set Alpha Blending opacity value`, `OMAPFLATsURFACE ... Physical address 0x%p`,
  and TVOut resize/offset keys.
- LibMMCodec's display path (`DDrawInit:Unable to create overlay surface`, `UpdateOverlay`, `change width or height to be div by 16`,
  `letter box mode resizing limited`) shows that decoded YUV goes to a hardware overlay, which the DSS scales. The ARM needs no RGB conversion.

## Realistic target for iPhone mirroring

- The phone or a bridge must send **H.264 at <=1280x720, preferably 800x480 or 854x480 (dimensions divisible by 16), 25-30 fps,
  Baseline/Constrained-Baseline (CAVLC, no B-frames, 1-2 reference frames), a few Mbit/s.** A 1170x2532 portrait stream
  cannot be used directly. Rotate/letterbox it to landscape at or below the 720p cap, or crop to 480 lines.
  `rotateOutput` exists in the decode command but has not been tested.
- High profile with CABAC is the iOS default for screen capture. Whether the DSP accepts it is unknown, and the
  "Unsupported H.264 Profile" path makes it risky. Force Baseline on the encoder side.
- Expected performance: an OMAP3530-class IVA2.2 decodes D1/WVGA baseline at 30 fps comfortably. 720p30 might be
  possible but is unproven for this vendor codec. Measure it the way the OEM's CheckDecodingTime does.
- The DSP is shared with OEM audio (DSP AAC/WMA/EQ paths), and LibMMCodec reloads it on faults. Stop
  HGAMedia video playback before taking over `VID1:`. Expect one decode stream and one overlay.

## Most promising API for a custom native CE app

1. `CreateFile(L"VID1:")`, then `DeviceIoControl` with the codes above: 0x220854 (version/caps), 0x220804
   (get the shared physical buffer), 0x220808 DECINIT (codecType=H.264, xSize/ySize, priority), 0x22080C DECODE once per
   access unit (inputPacketPtr/Length are physical addresses in the shared buffer; curFramePtr, refFramePtr and outputStride
   give the output YUV), and 0x220810 DEINIT. Struct layouts and the codecType enum still need to be recovered from
   LibMMCodec FUN_00112d44/00112e18 and their callers 0010ddc0/0010f984/00114adc (mafDecInitVideo), and from VID_IOControl in VideoDev.dll.
2. Display through `DirectDrawCreate`, then create a YUY2/UYVY (or YV12) overlay surface with `UpdateOverlay`. Copy or
   convert the DSP output into it, or point the decoder output at the overlay's physical memory. The VID1 `m_ProcCmd` resize/colour-space command can do the scaling.
3. Fallback with no reverse engineering: call the LibMMCodec exports to play a TS or MP4 *file*. This suits a feasibility test
   with a pre-recorded iPhone capture, but is not suitable for live low-latency streaming.

First step on the car: a read-only probe that opens `VID1:` and logs the IOCTL 0x220854 version and caps masks,
then times DECINIT and DECODE on a recorded 800x480 Baseline elementary stream.
