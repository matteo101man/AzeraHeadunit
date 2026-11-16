# Project pause — November 15, 2026

**Superseded for current work:** see
[the newer lyrics/mirroring/audio handoff](HANDOFF-2026-11-15-LYRICS-MIRROR-AUDIO.md).
The inventory below describes an earlier stopping point and older commits.

Feature work is stopped at the user's request. The last feature commit is
`b76f8a533744b00c07d0dd59979fd76a18bfb4fc`. This handoff adds documentation only.
The user cleared the active goal; the goal tool confirms no active goal remains.
Do not resume feature work or arm a new goal without the user's instruction.
The independently requested cleanup chat may finish its read-only audit and
cleanup BAT; it is not authorized to execute deletion.

## What this inventory means

This records functionality implemented or materially advanced during the
November 13–15 continuation. Tests executing real ARM/CE code with emulated
devices are distinguished from tests on physical hardware. Earlier base UI,
clock, brightness, speech and firmware-recovery work is not being relabeled as
new work from these two days.

There is no finished replacement OS/firmware release, verified physical CarPlay
session, Android Auto receiver, or completed PC remote-desktop/file-transfer
product. No replacement was installed or flashed to the car. Current default
factory takeover and vehicle transport remain disabled. Different component
reports and older ZIPs describe different builds; they are not one fully sealed
release containing every change below.

## Functionality completed or advanced

| Area | Implemented functionality / demonstrated result | Boundary still open |
|---|---|---|
| Native interface and artwork | Extended the standalone Windows CE replacement app with centered touch controls; illustrated Aero icons matching the existing K.K. Bossa home; icon-based hubs, footer and common actions; bounce effects; animated pending/error/unavailable/disconnected states and tappable diagnostics. Refined visible icon size, padding, blue outlines, ivory faces and compact button proportions. Artwork is packed/cached for CE. | Further legacy-control consistency and physical touchscreen usability. This is a native application, not a newly written CE kernel. |
| Touch, keyboard and rendering behavior | Complete captured touch contacts; small-release-wobble tolerance; drag/orphan/stale-contact cancellation; page/focus-loss cleanup. Added Tab/Shift+Tab, spatial arrow focus and Enter/Space activation. Reduced unnecessary static-page repainting while keeping worker polling, immediate status/tap updates and home animation responsive. | Physical panel, the user's actual keyboard/mouse, complete legacy-control focus coverage and real-car performance. Existing CE HID driver presence was confirmed, not newly implemented. |
| USB/SSD browsing | Native mounted-folder browser, bounded pagination with Next/Previous/Refresh, exact small-file preview, empty/unavailable-directory distinction, removal/recovery and cooperative close. Verified beyond the first page, including 1,025-file ARM scenarios and 150-file original-ROM fixtures. | Physical SSD/USB bridge enumeration, large/modern filesystems, power budgets, media selection/playback and hot-unplug on the car. No universal SSD compatibility claim. |
| Phone file-transfer inbox | Explicit Internal or USB/SSD receive destination; receiving off by default; chunked files, progress/status, ordering, integrity/size checks, staged completion, refusal of overwrite, cancellation/disconnect cleanup and joined workers. | This custom BLE/ESP32 protocol is not AirDrop, OBEX or arbitrary iPhone filesystem access. Physical radio/USB throughput and larger-file acceptance remain open. |
| Android companion | Built the actual Android APK and emulator setup. Demonstrated authenticated/encrypted virtual BLE file sending through the bridge/USB relay into the actual original-ROM CE inbox, with the final saved file independently checked. Added local microphone capture/preview source. | Android Auto projection is not implemented. Latest microphone APK needs a coherent whole-app regression refresh. External audio-injection validation failed its waveform check; that is not a passed microphone integration test. |
| iPhone companion and iOS transport | Obtained/preserved Apple's SDK; built the SwiftUI/CoreBluetooth companion. An earlier companion build installed/launched/rendered in the iOS VM. The ARM USB client negotiated USBmux and queried the live VM's lockdown service. Production C/ARM TLS completed against the VM under documented clock coordination. Added AVAudioEngine-based microphone source and compiled its IPA. | CoreBluetooth is unsupported in this VM, so no iPhone BLE/file-transfer proof. New microphone IPA has no runtime-capture proof. Coordinated ARM TLS does not prove original-ROM or physical-phone timing. |
| ESP32-S3 and Wi-Fi | Compiled native-USB/BLE bridge firmware and CE client. Added Wi-Fi scan/join/off, paged networks, centered masked password keyboard and distinct radio/interface states. Built asynchronous CE PPP connection/off/reconnect handling, IP display, socket exchange, DNS and off-subnet routing tests. Tested the actual ESP-IDF NAT packet implementation separately. Added scoped network setup/removal tooling. | No board flashed, physical Wi-Fi/RF/USB/NAT forwarding or external internet acceptance. Full ESP32 forwarding composition and BLE/Wi-Fi coexistence remain open. The supported design uses ESP32-S3 native USB, not an assumption about every ESP32 board. |
| Radio and volume/mute | Integrated AM/FM1/FM2, tune, seek and preset control paths with observed state. Added asynchronous volume/mute controls, draft edits, Apply/Cancel, refresh, source/ownership checks and honest unknown outcomes after missing replies. Native tests used simulated tuner/amplifier peers. | Normal vehicle transport remains disabled. Physical tuning/reception, audible output, full source/call/camera arbitration, EQ, balance/fader and other fitted sound options remain unfinished. |
| Microphone settings and DSP | Added car/Android/iPhone source cards with selected/active states distinguished; explicit capture start/stop; 25–400% software gain; live level meter, stale clearing and clipping indication; source/page/shutdown cleanup. Real CE capture/driver/DSP ran with a synthetic ADC. Added common bounded phone PCM packet format and Android/iPhone capture implementations. | Analog gain is not implemented: the researched OEM volume API is a no-op. Phone-source transport into the CE worker, real phone source switching, iPhone capture runtime, speech routing and physical mic/call authority remain open; phone cards report unavailable. |
| PC filesystem foundation | Implemented native CE mounted-root/directory enumeration, pagination, chunked reads with 64-bit offsets, Unicode paths, staged sequential uploads, exact-size publication, existing-file refusal and cancellation/retained cleanup. Original-ROM file bytes were independently checked. | No paired PC transport/session, drag/drop client, remote CE desktop capture/control or demonstrated ordinary PC-to-car USB cable link. Actual external USB device-role/connector feasibility is unresolved. |
| CarPlay receiver components | Ported USB network framing/NCM, iAP2/session transport, SRP enrollment, pair verification, saved trust, encrypted RTSP/control, timing/events, H264 reception/native decoding, centered RGB565 presentation, encrypted touch reports and screen ownership/navigation handoff. Added negotiated PCM playback, native driver warmup gating, independent local audio authority and atomic screen/audio ownership. | These are real CE/ARM components exercised with a synthetic phone and authentication provider. Installed service is still a publisher; production USB/media worker installation and actual iPhone authentication/interop are unfinished. No production CarPlay acceptance claim. |
| Combined CarPlay lifecycle | Three-epoch native USB tests demonstrate enrollment/reconnect, video/touch/audio together, audio-only ownership loss with 3 and 2 native buffers pending, preserved screen/RECORD/local authority, and final detach with 3 genuinely pending buffers. Signed PCM and post-driver DMA are independently checked. | Real factory routing, compressed formats, jitter recovery/AV synchronization, native microphone uplink, sustained real-time performance and physical acceptance. |
| Visible CarPlay demo | Replaced the visible rainbow test video with a map/music/icon dashboard using the existing Aero assets. All displayed frames are checked through actual USB/crypto/H264/native window readback. The new preview is prominently labeled SIMULATED PHONE; diagnostic codec vectors remain available unchanged. | This is a test stream, not actual iPhone apps, live navigation or a completed CarPlay interface. Incoming real phone video is not replaced by this fixture. |
| Emulator/build/recovery infrastructure | Established coupled Android/CE and guarded iOS labs; corrected a private QEMU pause-induced false USB disconnect; built separate CE USB/audio hosts; derived the native audio clock/DMA-half model from original ARM evidence; preserved original hosts/firmware. Created the private GitHub repository and pushed sources, artwork, scripts and scoped evidence. | These engineering tools are not shipped car features. Physical-driver timing, startup takeover, rollback and a unified release package still need acceptance. SDKs, generated caches, proprietary firmware and private pairing keys are not in GitHub. |

Existing date/time/time-zone/12–24-hour preferences, brightness/dimmer and
system-information pages remain part of the maintained app and regression
coverage. Existing speech/voice reverse-engineering and lifecycle foundations
remain valuable, but recognized-command delivery, physical microphone authority
and complete hands-free voice functionality are not finished.

## Prioritized to-do list on resume

1. **Finish the separate disk audit/BAT.** Measure reclaimable generated files,
   preserve current validated inputs and active SDK/VM data, and dry-run the
   explicit deletion allow-list. Do not delete automatically. Preserve the
   completed `D:\AzeraEmulators\ios-tools\Xcode_27.1.xip` and `D:\iOS-research`.
2. **Production CarPlay receiver integration.** Move the tested USB/media
   orchestration out of fixture callbacks into a normal resident receiver,
   with real configuration, secure randomness, store ownership, startup,
   reconnect and shutdown. The manual-start package currently contains a
   publisher, not a production USB receiver. No new media-receiver module was
   added during this pause/report turn.
3. **Real iPhone authentication/interoperability.** Connect a legitimate
   authentication provider, validate actual phone capability/media negotiation,
   and establish whether the existing headunit hardware can support the chosen
   native path. Synthetic certificates, peers and VM lockdown TLS cannot prove
   a real Apple CarPlay session. This remains an important hardware unknown.
4. **Finish CarPlay audio/input.** Real factory source routing, mixing and
   camera/call/voice priority; actual mic capture/uplink; buffering/jitter and
   AV synchronization; supported compressed formats and sustained operation.
   Keep shipping audio capabilities disabled until implemented and verified.
5. **Connect phone microphone sources.** Implement authenticated USB/Wi-Fi
   PCM transport and CE source workers; verify Android/iPhone handover,
   permission/interruption/background cleanup and meter freshness. Run the new
   iPhone capture app. Resolve or explicitly separate Android injection failure
   from capture API/packet success; do not relabel it passed. Route appropriate
   PCM into speech recognition only under the real ownership policy.
6. **Finish phone integration.** Refresh combined Android companion tests for
   the current APK and validate both companions on physical phones. Android
   companion/file transfer is distinct from an Android Auto receiver; Android
   Auto projection remains unimplemented.
7. **Complete ESP32/network hardware composition.** Physical S3 USB attachment,
   firmware Wi-Fi/NAT/DNS forwarding to CE, external internet, BLE coexistence,
   reconnect/loss behavior and long-running resource use.
8. **Complete SSD/media behavior.** Physical volumes and bridge compatibility,
   large-directory/volume and disconnect/error behavior, supported filesystem
   scope, real selection/playback/metadata, and power-budget checks. Never
   format a user's storage automatically.
9. **Build PC maintenance access.** Determine the exposed USB role/port or
   choose an actual bridge/network transport; implement authenticated CE agent
   and PC companion, bidirectional drag/drop with progress/cancel/overwrite
   policy, desktop capture and remote keyboard/mouse. Validate direct keyboard
   and mouse hardware. Existing HID drivers alone do not prove the connection.
10. **Finish remaining factory replacement features.** Managed Bluetooth
    calls/music/contacts, voice recognition/TTS execution, camera/parking
    presentation and arbitration, ignition/power lifecycle, keys/knobs/steering
    wheel, remaining radio/HD/satellite/CD/AUX and fitted sound behavior.
    Earlier acceptance excludes factory navigation; the preview map is not a
    navigation implementation.
11. **Make one coherent release.** Refresh current source/build/evidence
    identities, rebuild all required pieces together, finish installation and
    recovery/rollback, then test long-run behavior and actual headunit resource
    limits. Older individually passed ZIPs are not a finished latest release.
12. **Hardware acceptance when available.** Actual car/iPhone/Android/ESP32/
    SSD/HID attachment, sound and microphone routing, startup/shutdown,
    disconnect/power-loss and recovery. No physical outcome is inferred from
    emulator success.

## Resume evidence and locations

- Project: `C:\Users\Matteo\Desktop\AzeraHeadunit`.
- Private repository: https://github.com/matteo101man/AzeraHeadunit.
- Main UI: `usb-sky-menu/source-replacement`; current coverage contract:
  `usb-sky-menu/GMarket-replacement-v1-candidate/COVERAGE.md`.
- Latest displayed preview:
  `integration-lab/carplay-phone-preview/native-page.png`.
- Latest combined audio-loss/detach evidence:
  `integration-lab/carplay-usb-audio-lifecycle/`.
- Full current native fixtures retained on D:
  `D:\AzeraEmulators\usb-audio-runs\usb-phone-preview-1794760587846107800`
  and `usb-audio-lifecycle-1794760888157926000`.
- Next code task before this pause: production receiver/worker integration.
  Inspection/design had begun; no feature implementation or test was started
  in this turn. All CE runs from the preceding feature turn reached terminal.
- Do not restart SDK downloads. Do not kill unrelated or user-operated Android/
  iOS emulators merely because this goal is paused.
- Cleanup chat: `01a1e026-0961-7142-a773-7a1083d9f8cc` on `local`, independently
  requested by the user. It owns its BAT/helper/audit files and was not asked
  to commit, push or perform deletion.

For source-specific boundaries, see `integration-lab/STATUS-file-transfer.md`,
`STATUS-network.md`, `STATUS-ios.md`, `STATUS-microphone.md`,
`STATUS-phone-microphone.md`, `STATUS-pc-access.md`,
`STATUS-carplay-usb-audio-lifecycle.md`, `STATUS-carplay-phone-preview.md`,
`phone-bridge/FILE-TRANSFER.md`, `pc-access/README.md`, and `carplay-ce/STARTUP.md`.
