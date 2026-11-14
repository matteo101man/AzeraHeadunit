# iPhone screen mirroring over the factory USB cable

2026-10-12. Goal: show the iPhone 13's screen on the 2013 Azera head unit without CarPlay hardware.
CarPlay is ruled out: it needs Apple's MFi authentication chip, which software cannot provide.

## Approach

iPhones have a hidden USB screen-capture mode, the one macOS QuickTime uses. A vendor control request
(`0x40, 0x52, value 0, index 2`) makes the phone disconnect and come back with one more USB
configuration (n+1, so **5** on this phone). That configuration has a `FF/2A/FF` interface with two bulk
endpoints. Over those endpoints the phone streams H.264 video, plus audio, using a simple framed protocol.
The reference is [quicktime_video_hack](https://github.com/danielpaulus/quicktime_video_hack) (MIT).
Its real packet captures are kept in `iphone-usb/tests/fixtures/qvh` as test vectors.

## Decoder side (see `decoder-check.md`)

- The chip is a TI OMAP3530.
- There is a hardware H.264 decoder on the DSP, reached through the `VID1:` driver and `DeviceIoControl` codes 0x220804–0x220854.
- DirectDraw YUV overlays are available for display.
- The OEM player limits video to 1280x720 or smaller.
- **Key risk:** the reference capture is 1126x2436 H.264 **High** profile, level 5.1. The DSP may only accept
  Baseline or Main at 720p or below. The probe therefore also asks the phone for an 800x480 display, to see whether
  the phone scales its output down.

## Probe (built, emulator-tested, not yet run in the car)

This is mode 4 of the existing IPhoneLab tool (`iphone-usb`). It runs in this order:

1. Setup writes the lab-owned `bConfigurationValue = 5`. On a normal 4-configuration phone, value 5 does not
   exist, so the original HCD selector falls back to the default configuration 1. This is verified by the recovered
   `usbd.dll` emulation (selector case 5).
2. The driver attaches, finds no capture configuration, and sends the enable request. Then it waits for
   the phone to disconnect.
3. The phone re-enumerates with 5 configurations, and the HCD now selects 5. The driver verifies CE's
   interface cache, clears both endpoint halts, opens the pipes and runs the handshake:
   PING, CWPA/HPD1/HPA1, AFMT, CVRP/NEED, CLOK, TIME, then FEED video frames.
4. It streams for 12 s after the first frame, then sends HPA0/HPD0 and waits for the RELS releases.
5. The session's results go to `AzeraIPhone-mirror.bin`, with per-run copies `AzeraIPhone-run-N-mirror.bin`, and are
   exported to `\DiskB\IPhoneLab` when the flash drive is back. The file holds frame counts, resolution, profile,
   level, timing, and up to about 3 MB of raw frames.
6. Sessions alternate the requested DisplaySize: odd sessions ask for 1920x1200 (the reference size), even
   sessions ask for 800x480.

If the phone's capture configuration is not number 5, the driver reports 0x2120 with the real value. The UI then
retargets the lab policy once and asks for one more reconnect.

## Car run 1 (2026-10-12): no capture configuration

Evidence is in `iphone-usb/evidence/car-mirror-probe-1`, with hashes. There were 6 attaches and 4 enable requests. The phone always returned with
its normal 4 configurations: config 1 active, the policy fell back from value 5, and no FF/2A interface appeared. The run ended with 0x2122 (enable limit).
The enable transfers themselves were not archived.

The phone was in the PTP-only configuration 1 when each request was sent. Reference hosts send it with a usbmux
configuration active: Linux usbmuxd selects one, and macOS QuickTime runs with usbmuxd.

**v2 (staged to the flash drive):**
- Before the enable request, the driver sends a raw SET_CONFIGURATION to a usbmux configuration: 3 on odd attempts, 4 on even ones.
- No pipes are opened in that state.
- A persistent attempt log in the mirror file records each attach (configurations offered/active), the
  SET_CONFIGURATION and enable outcomes, and whether the phone detached. The UI now saves it at every state change.
- Run the same car procedure. If v2 also fails, the log shows whether the phone ignored the request (no detach) or
  re-enumerated without the extra configuration. The remaining candidates then are an iOS-side restriction, such as a trust prompt or an unpaired host,
  or the request needing a usbmux session.

## Car run 2 (2026-10-12): request reaches the phone, mode unchanged

Evidence is in `iphone-usb/evidence/car-mirror-probe-2`. The attempt log shows all 4 tries the same way:
- SET_CONFIGURATION to 3 or 4 completed.
- The old-form enable (`0x40/0x52`, no data stage) completed with no USB error.
- The phone **detached 98–178 ms later** and re-attached about 4 s later, still with only 4 configurations.

So the request reaches the phone, but this iOS (18.7.8) treats the old form as a reset and does not switch mode.

Current libimobiledevice usbmuxd (`src/usb.c`, 2024) uses a different form:
- GET_MODE: `0xC0`, `0x45`, 4-byte reply (`3:3:3:0` initial, `5:3:3:0` switched).
- SET_MODE: `0xC0` **IN**, `0x52`, wIndex = mode (2 = Valeria), 1-byte reply where 0 = accepted.

**v3 (staged):**
- Logs GET_MODE at every attach.
- Sends the usbmuxd SET_MODE 2 form: from the default configuration on odd attempts, and after SET_CONFIGURATION 3 on even attempts.
- Logs the phone's reply byte.

## Car run 3 (2026-10-12): phone accepts Valeria, returns unchanged

Evidence is in `iphone-usb/evidence/car-mirror-probe-3`. The flash drive logs were deleted afterwards at the owner's request, after hash-checking that every file had a saved copy.

**Attempt 1:**
- GET_MODE replied `4:4:3:4`. This is not usbmuxd's documented `3:3:3:0` / `5:3:3:0`.
- SET_MODE 2 (IN form) completed with reply byte **0 (accepted)**.
- The phone detached 157 ms later, re-attached about 4 s later with 4 configs, and GET_MODE still read `4:4:3:4`.

**Attempt 2:** SET_CONFIGURATION 3 then SET_MODE stalled. Cancellation was stuck (0x2001), so the driver latched "abandoned". It then rejected every later attach until reboot: reason 6, which the screen shows as "CE called the driver; attachment was rejected". That is a safety latch, not a new fault.

**Conclusion:** the request is right and is accepted. iOS 18 reverts to the initial mode on re-enumeration with this host.

The leading hypothesis is a trust/pairing gate. QuickTime on macOS only mirrors a trusted iPhone.

## Borrowed trust (v4, staged)

The head unit logs into lockdown as the already-trusted PC, then sends SET_MODE
while that session is open. No MFi chip: Valeria is not CarPlay.

`python iphone-usb/tools/extract_host.py --udid 00008110-000538311E46801E`
wrote the iPhone 13 record. Windows stores HostID and SystemBUID as decimal
strings, not hyphenated UUIDs. `AzeraIPhone.host` has those two labels.
`AzeraIPhone.pair` adds HostCertificate, HostPrivateKey and DeviceCertificate
as DER. It does not copy EscrowBag or RootPrivateKey. Apple's private key is
PKCS#8, and the 2048-bit modulus INTEGER is 257 bytes because of the leading
`0x00`; the driver accepts that form. The host certificate matches the private
key. Both files are on `E:\IPhoneLab` with the rebuilt lab binaries. Do not
commit `.pair`.

Mode 4 now keeps configuration policy **3** so usbmux is available on the first
attach. After the phone actually offers capture configuration 5-8, the UI
retargets as before (error 0x2120). SET_CONFIGURATION is no longer sent.

**Stage A:** connect to lockdown (port 62078), `QueryType`, then `StartSession`
with the pairing record's HostID and SystemBUID. The reply is logged:
- `InvalidHostID` — the phone does not know this PC identity
- `EnableSessionSSL=true` — it recognizes the PC and wants TLS
- session without SSL — rare on modern iOS

Then SET_MODE 2 is sent on the still-open mux session.

**Stage B:** if the phone asked for TLS *and* `AzeraIPhone.pair` has the private
key, complete a TLS 1.2 handshake with the HostCertificate (client cert) using
ECDHE-RSA-AES128-GCM-SHA256 or RSA-AES128-CBC-SHA256, then SET_MODE. CE 6
SCHANNEL is TLS 1.0 only, so this is a small software TLS 1.2 client, not the
OEM schannel.dll.

USB-level imitation of a Mac (extra vendor requests, including a charge-current
draw) is still reserved and not sent.

## Car procedure

The flash drive's `E:\IPhoneLab` holds the lab binaries, `AzeraIPhone.mode` = `4`,
`AzeraIPhone.pid`, and the pairing files from `extract_host.py`.

1. With the phone unplugged, reboot the head unit. The old lab DLL stays pinned in memory until a reboot.
2. Copy `DiskB\IPhoneLab\*` over `DiskA3\IPhoneLab\`.
3. Open `DiskA3\IPhoneLab\AzeraIPhoneTest.exe`. It should say "Screen-capture test ready". The details card will later show Trust: InvalidHostID, recognized/TLS, or TLS session open.
4. Swap the flash drive for the **unlocked** iPhone. The screen should show "Asking iPhone for screen-capture mode",
   then the phone reconnects by itself, then "Receiving iPhone screen video...", and finally "iPhone screen video received!".
   Keep the phone unlocked and on a moving screen, such as a scrolling page or a video.
5. Unplug, then replug once more to test the 800x480 request.
6. Reinsert the flash drive. The reports copy automatically.

Note the card's resolution, profile and frame rate. "Frames: 0" with a fault message is still useful evidence.

To return to mux testing, delete `AzeraIPhone.mode`, or set it to `2`, and reopen the app. The lab-owned policy then
goes back to configuration 3.

## Offline analysis

```text
python iphone-usb/tools/read_mirror.py AzeraIPhone-run-0000000N-mirror.bin --h264 phone.h264
ffprobe phone.h264
```

`read_mirror.py` rebuilds an Annex-B stream using the SPS/PPS from the format description. With the emulated
capture, ffprobe decodes all 3 frames as 1126x2436 High.

## Fault codes (mode 4)

| Code | Meaning |
|---|---|
| 2120 | Capture configuration offered but not selected (registry value mismatch; UI retargets) |
| 2121 | Enable sent; phone did not re-enumerate within 10 s (trust/unlock? unsupported?) |
| 2122 | Four enable attempts without a capture configuration |
| 2123 | Enable request transfer failed |
| 2124 | CE interface cache mismatch, or a clear-halt transfer stuck |
| 2125 | Pipe open failed |
| 2126 | Read failed or phone detached mid-session |
| 2127 | Malformed or oversized (>1 MB) frame |
| 2128 | Write failed |
| 212A | Capture opened but no video frame within 20 s |

## Verification so far (no hardware)

- `tests/qt_test.c` checks the protocol against the real captures. HPD1, HPA1, NEED, AFMT/OG/SKEW/STOP replies are byte-identical,
  and format, profile and level parsing are checked.
- `tests/mirror_arm_test.py` runs the actual ARM driver with an emulated phone through: enable, then re-enumeration,
  then handshake, 3 frames (one 91 KB, fragmented across reads) and a clean close. It also covers the second session's 800x480 request,
  coalesced frames, a wrong selected configuration, a cache mismatch, a silent phone, and no re-enumeration.
- `tests/ui_mirror_test.py` runs the actual ARM UI with 13 cases: policy 5, scheduling without mux endpoints, saving and exporting the capture,
  the result card, retargeting, refusing value 4, and removal.
- All earlier suites still pass: driver 37, UI 36, registrar 10, original selector 5, core and host checks.

## Not established

- That the head unit's USB host lets the phone re-enumerate into configuration 5.
- That iOS 18.7.8 exposes the mode to a host without a trust prompt.
- That `DisplaySize` changes the encoded resolution.
- DSP decoder compatibility with the actual stream.

Live display is the next stage, after evidence from the car.


# Car mirror run 4: lockdown connect stalled (2026-10-12)

The drive capture has one attempt. Configuration 3 was active, mux was offered on 3/4, and no capture interface was offered. GET_MODE completed with 4:4:3:4. Both identity files loaded; neither HostID acceptance nor TLS was tested.

The version-2 hello received 20 bytes immediately. Setup and the 36-byte SYN to port 62078 completed. The subsequent 512-byte IN read took 5451 ms, reported zero bytes, and cancellation remained incomplete (0x2001). Borrowed trust code 2 / detail 1 identifies connect failure before QueryType and StartSession. The legacy SET_MODE record is a placeholder: control_in refused submission because the transfer was already abandoned. Fault 0x2123 therefore did not show a rejected mode request. The second callback was rejected with reason 6 / detail 1. No video arrived.

## Correction staged for the next car test

- Before the connection is established, request the base SYN response size: 36 bytes for mux v2, 28 for v1. Fragmented responses accumulate; once a length is available, remaining bytes are bounded to that packet and the receive buffer. Connected traffic continues using the endpoint packet size. This isolates the exact-read versus oversized-read behavior; it does not prove the original read's underlying hardware cause.
- If trust leaves an abandoned transfer or a detached device, skip SET_MODE and record event 12 (enable_not_submitted), fault 0x212b. The screen names usbmux connect failure before login.
- After detach and worker exit, a new attach uses the old API table to check and close a retained transfer. Only after successful completion, transfer closure, and pipe closure may the buffers and API table be reused. A still-incomplete transfer remains retained and reconnect is rejected; reboot is still required if the controller never releases it.

The setup/SYN wire format was checked against upstream usbmuxd src/device.c:
https://github.com/libimobiledevice/usbmuxd/blob/master/src/device.c

Actual ARM simulations passed: 37 transport cases, 15 mirror cases, 36 UI cases, 15 mirror UI cases. New cases cover exact SYN read sizing, stuck cancellation with no SET_MODE submission, retained ownership after detach, and recovery after late completion. These are simulated CE/USB calls; the changed driver has not yet been tested in the car.

## Next run

Disconnect the phone and reboot the head unit before replacing the pinned DLL. Copy the three binaries from E:\IPhoneLab into \DiskA3\IPhoneLab, keeping the existing .pid/.mode/.host/.pair files (mode 4). Open the internal diagnostic, connect the unlocked phone, and wait for the terminal result. Return the flash drive and allow report export. The first post-SYN IN operation should request 36 bytes; if it completes, the next evidence is QueryType, StartSession, then TLS. If the driver reports a stuck cancellation again, save reports before rebooting.

The original capture and original three binaries are preserved here. Pairing files are not copied into this evidence folder. The flash drive's returned reports remain in place.
