# Native homebrew preview

## Radio control revision v4 (October 6, 2026)

The next native preview run uses `usb-sky-menu/AzeraSkyMenu-v4` when that folder
exists. In firmware mode, open Homebrew from the original Radio or Sound header.
AM/FM and the audio controls call the original already-loaded Hyundai libraries.
Bluetooth Previous/Next use the original PComh IPC route. Pairing and Phone
music source selection remain in Hyundai; connection/song fields are unavailable.
Seek/tune require the OEM's reported radio source and band; highlights do not
stand in for vehicle status. The standalone executable reports that the Hyundai
controller connection is unavailable.

The simulated Micom logs validated outgoing guest wire frames. It does not
simulate tuner reception or the amplifier, so this preview cannot establish
physical broadcast playback. The prior package remains available unchanged.
The older highlight-only validation below describes the previous revision.

Open http://127.0.0.1:8765/firmware.html?mode=homebrew while the Azera workbench is running, then choose **Start preview**. The original Windows CE firmware boots and launches `usb-sky-menu/AzeraSkyMenu/AzeraSkyMenu.exe`, the real ARM application. The browser streams the emulator framebuffer; it does not draw an imitation of the app.

Tap AM, FM, SAT, MEDIA or SETUP to select their highlights and trigger a distinct short chiptune sound. Those buttons do not perform their eventual functions yet. Clouds drift and the RADIO letters breathe and bounce. A native low-poly 3D K.K. Slider sits below RADIO and loops a guitar-playing animation. Close returns to the emulated CE desktop. Stop and start the preview to reopen the app.

The preview runs for up to ten minutes. Stop it before starting the Hyundai firmware preview or another CERF test. This mode does not mount the map backup or simulate the car controller, and it does not write to the car or a USB drive.

The app uses the same scene implementation as the OEM `MatMessage.dll` package, so native rendering is useful for checking colors, positions and CE font rendering before installation. Car launcher integration and physical touchscreen behavior still need a car test. The viewer requests a native frame every 50 ms, subject to emulator and computer speed. The native app requests a 40 ms timer and derives its animation phase from elapsed CE time, so a delayed frame does not slow the loop. Physical car frame rate remains unmeasured.

The character is constructed from native integer-projected 3D geometry with flat colors, a moving strumming arm, hand and body. CE renders sixteen small poses once and reuses them through GDI bitmap copies. Outlined RADIO glyphs and the sky also use bounded caches. Steady-state ARM tests verify no per-frame font/brush/bitmap allocation and no per-frame polygon or text rasterization. The 16 character bitmaps use approximately 1.61 MiB at 16-bit color; the full cache and double buffers are approximately 3.46 MiB at 16-bit or 6.92 MiB at 32-bit, excluding GDI bookkeeping. The first loop warms caches and can render more slowly.

The five original selection earcons are 120 ms, 8 kHz mono PCM and use approximately 5 KiB total. Native `PlaySoundW` plays them asynchronously without allocating or synthesizing during animation. Audio driver support in the emulator and physical car playback remain unverified; [AM](../usb-sky-menu/audio-preview/AM.wav), [FM](../usb-sky-menu/audio-preview/FM.wav), [SAT](../usb-sky-menu/audio-preview/SAT.wav), [MEDIA](../usb-sky-menu/audio-preview/MEDIA.wav) and [SETUP](../usb-sky-menu/audio-preview/SETUP.wav) can be auditioned separately on the PC.
# Native selection sounds and OEM entry

The native app embeds five original 120 ms PCM chiptune selections (about 5 KiB
total). They run asynchronously on input only. The preview opts into a bounded,
read-only observation of the original PlaySoundW call and mirrors those exact
PCM bytes to PC speakers. This is a development compatibility feature; it does
not emulate the headunit's SAF7730 DSP or verify physical-car playback.

All five native selection requests were observed in the original CE firmware
and accepted by PC WinMM (1004 bytes each). See
native-selection-sound-validation.json. Speaker audibility and physical-car
playback remain unobserved; the original guest audio return is unchanged.

Firmware preview stages the candidate optional MatMessage DLL into a newly
created emulator RAM DiskA3. Original Radio and Sound headers expose the styled
Homebrew entry. The original firmware DLL loader and touch queue opened the
app and Return restored Sound. Main navigation Setup integration remains pending
its missing NA_LE.haftlt lookup file and separate process integration.

