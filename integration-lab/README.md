# Replacement continuation - November 15, 2026

Latest: [PC maintenance, audio and actual iOS capture](STATUS-pc-audio-iphone.md)
adds the paired desktop/file client, PCM jitter, microphone/Opus components and
real ReplayKit/CryptoKit USBmux tests. Native CE live phone transport and factory
audio acquisition remain open; the report states each test boundary.

Latest ownership: [paired audio resources and local authority](STATUS-carplay-audio-resource.md)
require both phone ownership and a separate factory grant. Native tests verify
audio withdrawal with queued buffers while screen ownership/RECORD persist.

Latest coordinator: [nonblocking playback admission](STATUS-carplay-audio-receiver.md) holds SETUP
for native driver warmup, delivers negotiated PCM and retires revoked output.
Native audio and the three-cycle screen/USB transport regression pass.

Latest native audio: [negotiated session through CE playback](STATUS-carplay-audio-session-native.md)
passes pairing, encrypted setup/RECORD, 36 UDP packets and original-driver DMA
checks in one run. Control transport remains a synthetic TCP/file boundary.

Latest admission: [authenticated audio session router](STATUS-carplay-audio-session.md) passes
18 ARM groups, including negotiated-key Ethernet/UDP and final-reply-byte gates.
Combining this router with native CE playback remains the next step.

Latest audio transport: [native IPv6/UDP to CE audio](STATUS-carplay-audio-ip6.md) passes
36 encrypted Ethernet packets through the original driver and DMA capture.
Authenticated RTSP audio binding remains the next integration step.

Latest admission work: [audio SETUP parser and shared stream-key ledger](STATUS-carplay-audio-offer.md).
Eleven ARM groups pass; RTSP/UDP integration remains open.

**Latest CarPlay audio:** [DMA half/frame verification](STATUS-carplay-audio-dma.md)
passes read-only original-driver buffer comparisons; the wrong-IRQ control
detects stale PCM despite successful callbacks. RTSP/UDP audio remains open.

**Current CarPlay audio:** [native clock correction](STATUS-carplay-audio-clock.md)
passes original-ROM playback on a separate emulator using the original driver
clock contract. The audit verifies 36 encrypted packets across voice/stereo
formats and native cleanup. Timing limits and other hosts are unchanged. Audio
negotiation, microphone capture and factory routing remain open.

**Earlier CarPlay audio work:** [packet and CE PCM port](STATUS-carplay-audio.md)
adds duplex authenticated RTP and a bounded playback owner. Nine packet and six
playback ARM groups, plus 20 upstream Rust packet tests, pass. That checkpoint
recorded native playback failures; original-ROM measurements and an emulator codec-clock mismatch
are documented. Installed CarPlay audio remains unavailable.

**Current CarPlay startup:** [first screen activation](STATUS-carplay-admission.md)
requests the screen from the actual verified UI before video. Three native USB
connections start with native screen ownership and no autonomous phone claim.
Seven new ARM groups, 35 typed commands, 19 decoded frames, all 18 displayed
images and 19 touch reports are checked. Audio/microphone, factory arbitration,
real MFi, shipping installation and physical acceptance remain open.

**Earlier CarPlay screen transfers:** [permanent UI handoff](STATUS-carplay-permanent.md)
uses Take/Untake for ordinary page navigation and retains temporary borrow/return.
Seven new ARM groups and three native USB sessions pass with an unmodified
independent phone resource model; the full wire/pixel audit and existing
UI/touch/service checks pass. Current and permanent ownership remain separate.
Audio/microphone routing, full factory arbitration, real MFi
and physical acceptance remain open.

**Earlier CarPlay startup:** [screen policy and RECORD](STATUS-carplay-startup.md)
adds explicit screen-only initial modes and authenticated RECORD with full-reply
commit. Seven RECORD, six profile encoder and six profile connection ARM groups
pass, along with sixteen refreshed regression suites, three native USB sessions
and the independent wire/pixel audit. Audio/microphone routing, runtime
Take/Untake, real MFi, shipping installation and physical acceptance remain open.

**Earlier CarPlay navigation:** [normal page handoff](STATUS-carplay-navigation.md)
wires footer leave and Phone/CarPlay reopen to native borrow/return requests.
Seven navigation and ten core mailbox ARM groups pass, plus the existing UI/touch
suites, three native USB sessions and the independent wire/pixel audit. Long
gestures keep the control channel alive while dispatch waits for touch release.
Initial startup policy, audio/microphone arbitration, real MFi, shipping receiver
installation and physical acceptance remain open.

**Earlier CarPlay local control:** [public screen request channel](STATUS-carplay-screen-control.md)
replaces test command marker files with a bounded named CE mailbox and production
receiver bridge. Nine ARM groups, six actions across three native USB sessions
and the independent wire/pixel audit pass. The faster channel exposed and fixed
a return-versus-touch-release ordering race. Installed navigation hooks, initial
startup policy, factory arbitration and audio remain open.

**Earlier CarPlay screen requests:** [explicit borrow and return](STATUS-carplay-screen-transfer.md)
send typed paired-event requests and wait for ownership notifications instead
of assuming a 200 reply grants control. Six ARM groups, six native requests
across three USB sessions and the independent wire/pixel audit pass. Normal
app navigation routing, initial startup policy, factory arbitration and audio remain open.

**Earlier CarPlay screen focus:** [ownership handoff](STATUS-carplay-screen-focus.md)
withdraws native video/input and releases a held contact when the phone yields
the screen. Restoration requires fresh video and rejects old queued contacts.
Seven resource and six focus ARM groups pass, plus three native USB ownership
cycles and the independent wire/pixel audit. Outgoing focus requests, factory
display arbitration, audio and physical acceptance remain open.

**Earlier CarPlay touch arming:** [phone-selected default input mode](STATUS-carplay-hid-mode.md)
parses the phone default-mode command and gates input publication until it is accepted.
Seven ARM groups, the native three-session USB/video/touch test and independent
wire/pixel audit pass. Mode state clears on TEARDOWN or unplug; unsupported
character/scrolling modes do not silently change touch behavior.

**Earlier CarPlay profile:** [explicit display/touch advertisement](STATUS-carplay-projection-profile.md)
binds the centered video and touch capabilities into the paired control protocol.
Five encoder and five connection ARM groups pass, plus the full native USB
video/touch/reconnect/unplug run and independent wire/pixel audit. Physical panel
dimensions and FPS remain synthetic test values; shipping and hardware acceptance remain open.

**Earlier CarPlay USB input:** [main-window touch over paired USB](STATUS-carplay-usb-main-touch.md)
connects the real UI worker to the production input/event owners. The native
run delivers and acknowledges 19 pointer-derived HID reports across enrollment
and two reconnects, with 18 displayed video frames and held-contact unplug.
Shipping startup, capability negotiation, audio, real MFi and physical acceptance remain open.

**Earlier CarPlay input UI:** [main-window touch routing](STATUS-carplay-main-touch.md)
passes four binding ARM groups, four actual-UI queue/capture groups and native
CE window tests. Drag/release, page changes, mismatched geometry, video loss
and a 511ms stalled-UI release pass. This earlier checkpoint covers raw input IPC;
the paired-USB follow-up above adds encrypted HID delivery to the emulator peer.

**CarPlay USB/video checkpoint:** [live USB video in the main page](STATUS-carplay-usb-main-video.md)
composes the resident service, real CE USB/protocol path, native decoder and
actual GMarket page across three epochs. It checks 18 main-window captures,
stream withdrawal, held-picture unplug and UI/USB ownership retirement. This
is an integration fixture; production startup, touch/HID, audio and real MFi remain open.

**Earlier CarPlay UI component:** [video in the actual main page](STATUS-carplay-main-video.md)
uses a persistent reader worker and centered UI-thread drawing. Six native
viewport captures match independent pixel references; pen page changes,
withdrawal and app shutdown pass on the original ROM. Live receiver publication
into the channel, actual touch/HID, audio and MFi remain unfinished.

**Earlier CarPlay frame channel:** [separate native CE video consumer](STATUS-carplay-frame-channel.md)
passes seven ARM groups and an original-ROM two-process run. Six decoded
RGB565 frames and every pixel of a centered 640x384 GDI readback match
independent references. Ownership, stale-frame expiry and cleanup pass.
Normal GMarket and resident network integration of this channel remain open.

**Current CarPlay USB checkpoint:** [native CE decode/display](STATUS-carplay-usb-h264.md)
runs inside the resident service/UI USB path across one enrollment and two
trusted reconnects. It verifies 18 displayed frames, a nineteenth decoded
picture held at unplug, paired control/timing/events, exact display pixels
and cleanup before backend lease release. Normal GMarket projection UI, audio,
actual MFi and physical phone/car acceptance remain unfinished.

Earlier checkpoints retain the limits of their respective test scopes.

**Earlier CarPlay session checkpoint (November 14):** [initial session/timing/events/screen](STATUS-carplay-initial-session.md)
passes twenty new ARM groups and actual original-ROM CE/Linux pairing,
encrypted initial negotiation, timing synchronization, event AEAD and video.
Full teardown erases a borrowed event; stream teardown retains the session.
USB initial negotiation, application event/HID dispatch and native playback remain pending.

**Earlier CarPlay timing work (November 14):** [native UDP owner](STATUS-carplay-timing-udp.md)
passes ten ARM groups and actual original-ROM CE/Linux timing exchange across
two socket lifetimes. Commit gating, peer filtering, real queue backpressure,
pending-send erasure and same-port reopening pass. Initial session SETUP and
event-listener integration remain pending.

**Earlier CarPlay session work (November 14):** [integer timing clock](STATUS-carplay-timing.md)
passes nine ARM groups and 2,083 original-ROM CE timing records against an
independent oracle. It uses 144 bytes and no floating point. Timing UDP ownership,
the event port and initial encrypted session SETUP remain pending.

**Earlier CarPlay USB media checkpoint (November 14):** [screen reception and live unplug](STATUS-carplay-usb-screen.md)
combines the actual resident service and UI with USB enrollment, two trusted
reconnects, encrypted screen negotiation and 18 authenticated H.264 frames.
The third unplug clears a borrowed seventh frame and live control connection.
Native CE decoding/display, actual MFi and physical iPhone acceptance remain pending.

**Earlier CarPlay screen setup (November 14):** [encrypted RTSP setup/lifetime](STATUS-carplay-screen-setup.md)
passes ten ARM groups and live CE/Linux TCP pairing, screen negotiation, video,
replay rejection and teardown. Existing standalone-service USB enrollment and
two reconnects also pass with the new default-disabled control backend.
Initial timing/events, USB media and native decoding/display remain unfinished.

**Earlier CarPlay session preparation (November 14):** [validated screen offer/key handoff](STATUS-carplay-screen-offer.md)
passes ten ARM groups and actual CE pairing-to-derived-key video recovery,
including partial-M4 denial and duplicate-ID rejection after local restart.
RTSP setup/listener integration and complete projection remain unfinished.

**Earlier CarPlay screen transport (November 14):** [native TCP receiver](STATUS-carplay-screen-tcp.md)
passes nine ARM groups and actual CE-to-Linux TCP video receipt, consumer
backpressure, orderly close and tampered-stream reset. RTSP/key handoff, USB
media, native decoding/display and complete projection remain unfinished.

**Earlier CarPlay media work (November 14):** [encrypted screen receiver](STATUS-carplay-screen-stream.md)
passes eleven ARM groups and actual original-ROM decryption of six real 800x480
H.264 frames. PC decoding reproduces the source pixels exactly. Screen setup,
native TCP/USB media, hardware decoding/display and complete projection remain
unfinished.

**Earlier CarPlay host/USB integration (November 14):** [standalone service with USB](STATUS-carplay-host-usb.md)
passes touchscreen Pair, one native USB enrollment and two trusted reconnects
using the actual resident executable and its configured private store. Eight
configuration-handoff and nine receiver ARM groups pass. Real authentication,
media, production installation and physical acceptance remain unfinished.

**Earlier CarPlay startup work (November 14):** [standalone host and manual launcher](STATUS-carplay-host-launcher.md)
builds three CE executables and a manual development bundle. Seven configuration
ARM groups and 14 native original-ROM startup checks pass. The newer combined
test above covers actual-host/USB configuration handoff. Automatic installation,
authentication and media remain unfinished.

**Earlier CarPlay receiver integration (November 14):** [resident service and USB](STATUS-carplay-resident-usb.md)
passes actual touch Pair before USB attachment, one enrollment and two trusted
reconnects through the persistent cross-process service, with its original
deadline and attempt budget retained. Production startup, actual authentication,
media and physical acceptance remain unfinished.

**Earlier CarPlay lifecycle work (November 14):** [resident service foundation](STATUS-carplay-resident-service.md)
passes 14 ARM groups and original-ROM actual-UI/separate-process bus tests,
including Pair before a backend exists and readiness after detach. Migrating
the USB receiver to this worker and production startup remain pending.

**Earlier CarPlay integration (November 14):** [touchscreen app and USB receiver together](STATUS-carplay-app-usb.md)
passes touch-driven enrollment and two trusted reconnects in the native USB lab,
with verified/disconnected UI observations and separate control/projection icons.
Production startup, real accessory authentication and media remain unfinished.

**Earlier CarPlay receiver work (November 14):** [policy-gated USB enrollment](STATUS-carplay-receiver-policy.md)
uses app mailbox permission at the real RTSP setup boundary, then verifies two
trusted reconnects with one retained attempt. Production app/receiver startup,
their combined UI/USB test, actual authentication and media remain unfinished.

**Earlier CarPlay app work (November 14):** [pairing controls and public status](STATUS-carplay-app-controls.md)
pass 13 policy and 10 UI ARM groups plus native original-ROM app/publisher IPC.
Pair and Cancel now work with the managed policy fixture. Wiring that policy to
the USB receiver, production startup, authentication and media remain unfinished.

**Earlier CarPlay USB proof:** [native enrollment and persisted-trust reconnects](STATUS-carplay-native-enrollment.md)
passes one unknown-phone enrollment, two CE file reloads, three pair-verifications
and nine encrypted requests through the shared USB lab. Normal-app integration,
real MFi credentials, media and physical phone acceptance remain unfinished.

**Earlier CarPlay transport:** [opt-in RTSP/TCP enrollment](STATUS-carplay-enrollment-channel.md)
passes unknown-phone enrollment, durable trust, pair verification and encrypted
info on ARM, including partial M6/M4 output. The updated receiver retains the
three-reconnect native USB control proof. New enrollment over native USB and
normal-app integration remain pending.

**Earlier CarPlay enrollment work:** [standard M1–M6 and durable trust](STATUS-carplay-pair-setup.md)
now pass independent ARM and original-ROM tests, including pair verification
after enrolling an unknown fixture phone and reloading storage. RTSP/USB and
normal-app integration, MFi4 and physical phone acceptance remain unfinished.

**Earlier CarPlay enrollment work:** [SRP-3072 backend](STATUS-carplay-srp.md)
passes independent ARM and original-ROM challenge/proof/key comparisons with
bounded workspace and no heap. Pair-setup TLV and its integration with trusted
phone storage/RTSP remain unfinished; this does not enable enrollment yet.

**Earlier CarPlay backend:** [persistent identity and trusted phones](STATUS-carplay-pair-store.md)
passes 17 ARM groups and original-ROM file reload, actual pair verification,
revocation and corruption refusal. New-phone enrollment, production private
storage/entropy and integration with the app/USB owner remain required.

**Earlier CarPlay integration:** [paired encrypted RTSP over native USB](STATUS-carplay-control-channel.md)
passes three reconnects, 21 requests and nine encrypted exchanges with the Linux
peer. This supersedes the CPU-only transport limitation below. Real enrollment/
credentials, media, normal-app integration and physical phone acceptance remain.

**Earlier CarPlay work:** [encrypted record ownership and pair handoff](STATUS-carplay-control-cipher.md)
now pass ARM and original-ROM native interoperability checks. TCP/USB upgrade,
enrollment/credentials, media and physical phone acceptance remain unfinished.

**Additional PC access scope:** [keyboard and native file backend](STATUS-pc-access.md)
now have ARM and original-ROM evidence. The private GitHub source repository is
https://github.com/matteo101man/AzeraHeadunit. PC connection/drag-drop/remote
desktop and physical keyboard/mouse acceptance remain open alongside CarPlay.

**November 14 wired receiver update:** [native receiver information](STATUS-carplay-receiver-info.md)
passes twelve RTSP requests over three shared iAP2/NCM USB reconnects, with exact
reference response bytes and independent capability decoding. The
[pairing TLV8 codec](STATUS-carplay-tlv8.md) now passes production ARM reference
checks. Pairing crypto/state, encrypted control, media and normal-app integration
remain unfinished; these are private emulator proofs rather than phone acceptance.

The [pairing primitive backend](STATUS-carplay-crypto.md) now also passes ARM
independent-reference tests and an original-ROM CE execution probe. This closes
the primitive implementation gap; entropy/identity integration, pairing state
and encrypted control remain the next dependencies.

**Latest iPhone work:** [the iOS runtime and ARM USB checkpoint](STATUS-ios.md).
The guarded VM now boots, and the actual ARM driver confirms lockdown QueryType
against its live USB device. Full pairing/TLS, the installed app and original-ROM
CE integration remain pending.

**Latest continuation:** read [the file-transfer and Android checkpoint](STATUS-file-transfer.md).
The [network service checkpoint](STATUS-network.md) adds original-ROM app →
service → CE PPP → combined USB-driver execution with an emulated radio/device.
It supersedes the implementation/download status in the earlier checkpoint below.
The headunit inbox, Swift and Java senders, built Android APK, and authenticated
virtual BLE file-transfer tests are now implemented. Android and the original CE
ROM now pass a coupled transfer through the production inbox and real CE files.
Static-page redraw pacing also passes ARM routing and coupled regression checks.
Full replacement acceptance,
Wi-Fi integration and physical car acceptance remain unfinished.

## Earlier checkpoint — before the streaming transfer batch

The active product is `usb-sky-menu/source-replacement`, not the older
HGAMedia-hosted `source-local` plugin. The October 9 standalone handoff and
October 13 iPhone USB README are the recovered continuation points. Existing
factory backups, phone pair material and sealed ZIPs remain preserved.

## Current changes and evidence

- Centered bottom navigation: equal 24 px margins, five 144 x 48 px targets,
  visible gaps that do not activate adjacent buttons. Source-grid gaps also
  reject taps. `validate-touch-layout.py` checks 425,984 coordinate pairs.
- Sources > USB opens a native read-only USB/SSD browser. Enumeration and file
  reads run on a joined worker, never in painting/tap handlers. Four 48 px rows,
  folder/up/refresh/previous/next controls, size display and a 64-byte hex preview.
  Paths stay under `\DiskB`; dot entries and reparse entries are skipped.
  Current limit: first 64 accepted entries / 256 enumerations per directory.
  This is a first file browser, not a complete media player or transfer manager.
- `validate-storage-ui.py` executes the actual integrated ARM translation unit
  with declared CE filesystem/thread peers. Covers paths, pagination, limits,
  detach/read/enumeration failures, pending jobs and failed handle cleanup.
- `run-native.py --brightness-peer` now also navigates through the enlarged
  footer to USB, enumerates the real disposable CE guest share, selects the
  actual GMarket executable and verifies its 64-byte preview begins with MZ.
  The final native result is `checks 000001FF`; physical SSD hardware is absent.
  The normal clock/settings/IPC/singleton/shutdown tests still pass.
- Current development executable SHA256:
  `64ed8cb99fab991e8c6d67b7481f1a344cf53cc1170f495d483822b13e7d6b42`.
  Its 90 imports resolve against recovered original ROM exports.

Do not use an older green package report as evidence for this new executable.
The maintenance manager embeds the earlier app and the old sealed ZIP is an
earlier release. A full current-build regression/manager rebuild/strict package
seal is still needed. Startup takeover and live hardware transport stay disabled.

## Connectivity and hardware feasibility

**iPhone.** Existing direct USB code physically negotiated mux v2 and reached
lockdown StartSession; final TLS/detach/video acceptance remains pending. Reuse
`iphone-usb` rather than restarting this work. The existing ESP32 BLE companion
is an alternative custom data path. Neither constitutes CarPlay acceptance.

**Android.** Android BLE central support can use the same bridge UUIDs and
bounded framing. An Android companion and integration remain required.
Android Auto requires a compatible receiver; adding an APK alone does not
implement that receiver. Official SDK tools are being installed to
`D:\AzeraEmulators`; `bootstrap-android.py` verified the official repository
archive length/checksum and installed the command tools. Platform tools also
downloaded. The emulator package is downloading in exec session **93804**;
follow that process to terminal before running another SDK mutation.
The new sdkmanager adapter incorrectly split the semicolon-separated system
image identifier into four missing packages. The image still needs installation
using the new `android.exe` CLI directly, after checking its argument syntax.
Do not claim emulator setup yet. Set ANDROID_USER_HOME to
`D:\AzeraEmulators\user`, ANDROID_AVD_HOME to `D:\AzeraEmulators\avd`,
JAVA_HOME to `C:\Program Files\Microsoft\jdk-21.0.12.101-hotspot` and
the SDK root to `D:\AzeraEmulators\sdk` in each new shell invocation.
Emulator transport simulations must be reported separately from physical BLE,
USB role negotiation and actual car audio.

**ESP32 Wi-Fi.** Feasible with the existing native-USB ESP32-S3 foundation.
The board supplies Wi-Fi, not a cellular connection; internet needs an upstream
access point/hotspot. Existing bridge is BLE text/ping only and provides no CE
internet interface. Prefer first a bounded application service over the existing
USB client, with Wi-Fi work on the ESP32 and copied results on CE. A later true
CE network interface requires an implemented/tested CE miniport or compatible
RNDIS/ECM host stack, not just new USB descriptors. ESP-IDF documents USB device
network classes, but this does not prove the Azera has their host driver.
Wi-Fi/BLE share 2.4 GHz radio scheduling. Keep network buffers/queues bounded.
An S3's single OTG controller cannot be both the car-facing USB device and the
SSD-facing host simultaneously; direct SSD access uses the headunit host, with
a tested powered hub if simultaneous peripherals are needed.

**SSD.** Captured platform registry specifically contains USBHDProfile named
USB Hard Disk Drive, mount folder DiskB and FATFS configuration:
`Azera-platform-backup/Run00000001/report.txt:1217`. The active-driver capture
also records DSK2 using Mass_Storage_Class/6. This is stronger than assuming
support from CE version alone. It does not prove a particular SATA/NVMe bridge,
large/GPT/4Kn disk, exFAT/NTFS volume, USB hub or power budget. FAT storage is the
first compatibility target; do not format any user disk automatically. The new
browser uses the existing filesystem APIs and does not replace disk drivers.

**Bluetooth data/files.** Both platforms expose BLE GATT APIs, making an app
protocol through ESP32 practical. The existing 192-byte text protocol is not yet
a file-transfer protocol. Still required: streaming chunks, transfer identity,
offset/length/integrity, cancel/disconnect cleanup, explicit receive destination,
capacity checks, atomic completion and a transfer UI. Do not present arbitrary
iPhone file access, AirDrop interoperability or factory OBEX interoperability as
implemented. The factory Bluetooth audio/call service remains a separate backend.

## iPhone emulator findings and transferable design

The existing D:-backed VM boots using its guarded RTX 3090 launcher. A first
request returned the guest control service's HTTP error (service reachable);
later boots were not confirmed healthy by `check-ios.py` (connection resets,
then a timeout). Both attempts triggered the existing two-sample <5 GiB Windows
free-memory guard and shut down cleanly. The second attempt had no concurrent
native CE test: serializing alone did not resolve pressure. The next emulator
step must measure the VM's working set and use a smaller supported profile,
preserving the guard. Avoid a third unchanged launch.
Do not alter Apple Account/auth services for this task.

Existing iOS lab research documents GPU shared-memory coherency fixes and
bounded memory pools, but no verified UI FPS improvement. Those GPU patches are
for the host VM, not drop-in CE optimizations. Transfer the principles instead:
stable ownership of async buffers, single-writer snapshots, bounded queues,
reduced allocations, cached simple artwork and measurement before speed claims.
For interaction use clear page hierarchy, persistent large navigation and
explicit connection/transfer states. Avoid requiring multitouch gestures on the
old resistive-style input path; the exact physical panel capability still needs
driver evidence. Keep the existing native GDI implementation and 800 x 480 panel
coordinates rather than assuming the car can run UIKit or a modern web stack.

## Remaining scope and next execution order

1. Finish SDK download/install and create a small Android test device. Check
   hypervisor support without changing Windows boot configuration. Test it
   separately from iOS until measured memory permits overlap.
2. Obtain a stable credential-free iOS control/transport probe, inspect the
   actual virtual USB/Bluetooth/network topology, then link a companion through
   supported paths. VM control reachability is not phone transport acceptance.
3. Extend the ESP32/CE protocol for bounded file transfer and Wi-Fi app services;
   implement both phone companions and the native connection/transfer pages.
4. Complete the SSD browser beyond the first bounded batch, add safe media
   selection/playback and test empty, large, corrupt and disconnected volumes.
5. Improve native touch activation/cancel behavior and redraw scheduling, with
   actual ARM and original-ROM UI regression and latency/memory measurements.
6. Continue the original replacement feature inventory: managed Bluetooth,
   audio/call/voice arbitration, radio, camera, power/ignition, physical controls,
   media and diagnostics. Prior contract excludes navigation from replacement
   acceptance. Do not shrink completion to the newly added browser alone.
7. Rebuild manager, rerun affected full regression and strict package seal.
   Physical car acceptance and recovery remain explicitly pending for later.

Primary references checked November 13:

- [ESP32-S3 USB device stack](https://docs.espressif.com/projects/esp-usb/en/latest/esp32s3/usb_device.html)
- [ESP32-S3 Wi-Fi/BLE coexistence](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/coexist.html)
- [Android BLE central APIs](https://developer.android.com/develop/connectivity/bluetooth/ble/ble-overview)
- [Apple BLE data sample](https://developer.apple.com/documentation/corebluetooth/transferring-data-between-bluetooth-low-energy-devices)
- [Android Auto platform](https://developer.android.com/training/cars/platforms/android-auto)
- [Android emulator command line](https://developer.android.com/studio/run/emulator-commandline)
