# Direct iPhone USB laboratory implementation

November 13 emulator continuation: the actual ARM DLL negotiates USBmux v2 and
confirms lockdown QueryType against the owner's live iOS research VM through its
virtual USB device controller. CE USB/OS boundaries are fixtures in this new test;
it does not prove physical TLS or original-ROM CE integration. See
[the current emulator evidence](../integration-lab/STATUS-ios.md).

For the owner's **iPhone 13 / iOS 18.7.8 / existing USB cable / original 2013 Azera CE head unit**. This implementation uses a CE USB client and usbmux transport. No external bridge board is required by this design.

**Physical USBmux version 2 negotiation succeeded with no USB errors.** The new custom-app socket exchange is implemented but needs a physical test. The Expo companion exports its iOS JavaScript bundle and is linked to EAS; native compilation/signing is waiting for interactive Apple credential setup. See `evidence/car-mux-v2-confirmed/README.md` for returned hardware evidence.

## ClientHello, ACK handling and independent TLS validation (2026-10-13)

ClientHello now uses one mux write. TLS receives consume the base mux/TCP header before reading its payload, and handle ACK-only packets with a bounded empty-ACK count. New diagnostics record outgoing TLS bytes, write outcomes, mux flags/lengths and port resets. Independent OpenSSL tests exposed and verified fixes to RSA carry handling, P-256 arithmetic/aliasing and PRF seed sizing. TLS private randomness now comes from CE CryptoAPI with explicit failure reporting.

All four offered cipher suites complete mutual authentication in native tests; the actual ARM DLL also completes c02f with simulated mux transport and ACK-only packets. A tampered server signature is rejected. The 156 ARM regression cases pass. Hardware receive/detach behavior and video remain unverified. See [research and limitations](evidence/car-tls-header-detach-20261013/TLS-RESEARCH.md) and [installation](dist/usb-mirror-probe/CLIENTHELLO-ACK-FIX.md).

## TLS receive framing and handshake diagnostics (2026-10-13)

The car validated QueryType and accepted StartSession with TLS required. TLS now uses demand-based mux/record receives instead of a 512-byte receive. The screen and mirror decoder identify the handshake stopping stage, record type/length, cipher, alert and validation code. ServerHello cipher parsing also uses the correct offset. The 151 ARM cases plus core/TLS-record suites passed; physical TLS validation remains pending. See `dist/usb-mirror-probe/TLS-FRAMING-FIX.md` for scope, installation and limits.

## Receive framing and detach recovery (2026-10-13)

Mode 4 now sizes lockdown reads from plist/mux framing, records pending status and incomplete bytes, distinguishes detach from timeout, and performs bounded checks for late transfer completion before releasing ownership. Full generic mirror export preserves diagnostics. A current-visit manifest plus `tools/read_visit.py` identifies stale numbered archives. The 141 ARM cases and core suite passed; physical validation of receive sizing remains pending. See `dist/usb-mirror-probe/RECEIVE-DETACH-FIX.md` for installation and limits.

## QueryType response ACK investigation (2026-10-12)

The car now connects and sends QueryType, but fails to submit the response ACK with a null handle and error zero. The staged build adds before/after native-call state, handle ownership, immediate error, detach timing, transfer/pipe cleanup outcomes, and full received mux data inside numbered mirror archives. Read `usb_investigation` and `mux_reads` with `tools/read_mirror.py`. See `dist/usb-mirror-probe/QUERY-ACK-INVESTIGATION.md` for the evidence and installation procedure. ARM/core checks pass; hardware validation remains pending.

## Incoming phone mux marker (2026-10-12)

The new car archives show successful 36-byte SYN-ACK reads, rejected only because incoming mux magic is `0xFACEFACE` rather than the parser's `0xFEEDFACE`. Receive parsing now accepts both markers; outgoing headers and TCP validation remain unchanged. All four captured SYN replies pass actual ARM replay and lead to host ACK and QueryType in the simulated exchange. The 122 ARM cases and core suite passed; live lockdown/TLS validation remains pending. See `evidence/car-syn-reply-validation-20261012/README.md`.

## Per-attempt archives and mux failure diagnostics (2026-10-12)

The driver now saves numbered transfer logs after every attempt, before another attach can reset the shared trace. Mode 4 also saves numbered mirror diagnostics for enabling attempts that disconnect before the UI notices. Export includes generations beyond eight. The screen and mirror decoder identify the exact usbmux connection step and USB error. The 118 ARM simulation checks passed; physical validation remains pending. See `dist/usb-mirror-probe/ATTEMPT-LOG-FIX.md` for installation and diagnostic details.

## Latest correction: lockdown SYN receive (2026-10-12)

Car run 4 stalled on the first 512-byte read after a successful mux v2 hello and SYN. HostID acceptance, TLS and video were never reached. The new driver reads the base SYN reply size (v2 36 / v1 28 bytes), logs a skipped SET_MODE separately, and safely recovers after detach only if the retained transfer has completed and closed. An unresolved transfer still requires reboot. ARM regression checks pass; physical validation remains pending. See `evidence/car-mirror-probe-4/README.md` for evidence, limits and next-run instructions.

## Screen-capture probe (mode 4, 2026-10-12)

`AzeraIPhone.mode` = `4` runs the iPhone hidden screen-capture (QuickTime) test instead of usbmux. Setup keeps mux configuration policy 3 so the driver can log into lockdown as the already-trusted PC (`StartSession` with the decimal HostID/SystemBUID, then TLS 1.2 if `AzeraIPhone.pair` is present) and send SET_MODE on that live session. After capture configuration 5 appears, the UI retargets. The iPhone 13 pairing files are already on `E:\IPhoneLab`. Decode captures with `tools/read_mirror.py`. Car procedure: `analysis/capabilities/iphone-mirroring/README.md`.

## Built pieces

| File | Purpose |
|---|---|
| `dist/AzeraIPhone.dll` | ARM CE client; collects descriptors, selects an already-active mux interface, negotiates usbmux v1/v2, and optionally performs one app ping/reply |
| `dist/AzeraIPhoneTest.exe` | G Market screen; automatic binding/configuration policy, app reply display and report export |
| `dist/AzeraIPhoneRegister.exe` | Explicit installation/removal of one observed Apple product ID; no automatic registration |
| `iphone/AzeraUsbLab.swift` | Foreground phone TCP listener, matching nonce reply, editable text returned to the CE screen |
| `tools/read_report.py` | Offline report decoder and raw configuration extraction |
| `tools/prepare_pid.ps1` | Reads Windows PnP identity or accepts an explicitly observed PID, then writes the lab PID file |
| `tools/host_ping.py` | Companion baseline test through an existing USB `iproxy` tunnel |

The transport is an original bounded implementation based on protocol layouts checked against [usbmuxd source](https://github.com/libimobiledevice/usbmuxd), rather than a compiled desktop driver. It handles one logical connection and one request/reply per USB attachment. It is a proof harness, not a complete usbmux daemon or continuous connected assistant.

## Current car test: companion reply

### Current v2 screen: automatic test and reports

The owner's phone was observed on this PC as **VID 05AC / PID 12A8**, with working USB data enumeration. The supplied `AzeraIPhone.pid` on the owner's flash drive contains that measured ID. This does not establish car compatibility.

The current `AzeraIPhoneTest.exe` replaces the modal dialogs with G Market's pastel palette, Comic Sans font, rounded cards and large 174x70 controls. Its 800x480 window starts at **(-16, 0)** and reapplies that offset on activation, matching `GMarket-v2-candidate`'s Homebrew scene. It has no animated character or Homebrew menu integration.

1. Install the signed Expo companion before another car trip. Disconnect the phone and reboot before replacing the previous lab DLL. Copy the three binaries, `AzeraIPhone.pid`, and `AzeraIPhone.mode` from `DiskB\IPhoneLab` into `DiskA3\IPhoneLab`. The flash drive's mode file selects app mode 2.
2. Open **`DiskA3\IPhoneLab\AzeraIPhoneTest.exe`**. It automatically validates the PID, loads the lab DLL, checks its attach export, and writes and reads back the exact Apple binding using ordinary registry APIs. It does not load the original `usbd.dll`. It refuses automatic registration when launched from the flash drive. Setup stage/error appears on screen; there are no Yes/No dialogs.
3. Open the installed phone app, tap Start USB listener, and wait for Listening. After car setup is ready, swap the flash drive for the unlocked phone, keeping the phone app in the foreground. The car diagnostic automatically runs one app connection and ping/reply per ready attachment. Pause affects scheduling, not a test already in progress.
4. Wait for the terminal result, allowing up to 45 seconds. Success displays the returned text. Disconnect the phone, reinsert the flash drive and leave the screen open for at least three seconds. It automatically copies reports into `DiskB\IPhoneLab`. Close after copying is confirmed, then return the flash drive to the PC.

`AzeraIPhone-session.txt` exists even when the driver never attaches. It records setup stage/error, callback count, rejection reason, API size and whether CE supplied an interface driver. `AzeraIPhone-report.bin` is saved once a useful snapshot exists, and its last result is preserved across unplugging. Export retries every three seconds only while a report needs copying; writing is triggered by state/callback changes, not every refresh.

Setup stages: 1 internal path, 2 PID file, 5 lab DLL load, 6 attach export, 7 driver-ID registry key, 8 binding write/readback, 9 removal, 10 configuration policy; zero means the operation succeeded. Stages 3/4 belonged to the removed usbd load/API path. Registry errors now come directly from registry return values; invalid files/locations use error 87. Attach reasons: 1 settings/identity, 2 API table size, 3 interface binding instead of whole device, 4 missing USB function (detail=index), 5 device-info validation, 6 active/abandoned worker, 7 initialization failure, 10 accepted. Callback count zero cannot distinguish driver-load failure from enumeration/binding issues or a different PID; it does not prove the phone is absent. Microsoft's [USBDeviceAttach contract](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms923216(v=msdn.10)) identifies this callback as the registry-match entry point.

### Version receive diagnostic and physical result

An earlier physical run selected configuration 3, opened IN 85 / OUT 04 and completed the 20-byte hello write. Its first 16384-byte IN request timed out at 1.5 seconds; no version response was parsed. That report did not record status/bytes after cancellation, so it could not distinguish an empty receive from a partially received transfer waiting for completion.

The subsequent actual car report received a valid 20-byte version 2 reply immediately and completed the 17-byte setup write. No fallbacks were needed, and all 13 captured transfers completed without errors. This proves two-way USB exchange, but does not isolate the previous timeout cause.

The current build sends **one** version hello and tries an exact 20-byte receive first, waiting up to eight seconds. Only after a completed cancellation with zero returned bytes does it continue with 512-byte and 16384-byte reads, also bounded at eight seconds. It stops on partial cancelled data, USB errors, detach, or unresolved cancellation. It does not resend the hello, change configuration mid-session, or negotiate a new protocol variant. Normal mux framing still handles successful fragmented replies. Worst-case negotiation is roughly 25 seconds plus descriptor collection; wait for the screen's completion message.

`AzeraIPhone-transfers.bin` records up to 64 operations with type, start/elapsed time, flags, requested/returned bytes, raw status error, outcome and first 64 data bytes. Cancelled data is evidence only, never treated as a successful reply. Decode it with `python iphone-usb/tools/read_transfers.py <report>`. Counts beyond requested bounds are recorded without reading past the buffer. Trace resources have the same bounded retained lifetime as the lab driver.

Completed attempts are also saved as `AzeraIPhone-run-00000001-report.bin`, `-session.txt` and `-transfers.bin`, for each attachment generation per driver lifetime. The same UI stays open between reconnects and automatically exports both attempts when the flash drive returns. These generation names reset after reboot; they are not global unique IDs. The current request/reply app is still source-only, and normal host pairing remains unimplemented.

For one visit: install the signed phone app before leaving the PC, copy the five payload files after restarting, open the internal diagnostic, start the phone listener, and connect the unlocked phone. Wait for the result, allowing up to 45 seconds. If it fails, keep the app open, disconnect the phone, leave it unlocked for a few seconds, reconnect once and wait again. If it succeeds, no second attempt is needed. Reinsert the flash drive and wait for export confirmation. There are no Yes/No prompts during these tests.

### Configuration selection details

The returned car report proved successful registration, one accepted attachment and four collected configurations. Active value 1 contained the still-image interface only. Values 3 and 4 contained mux interface 1 (FF/FE/02), OUT 04 and IN 85, both 512-byte bulk endpoints. No mux packets had been sent.

Setup now writes and verifies **REG_DWORD `bConfigurationValue=3`** in `HKLM\Drivers\USB\LoadClients\1452_4776\Default\Default`. This is the device-specific parent tuple, not the lab driver leaf. Original `HcdSelectConfiguration` at C06312C4 reads that value and matches configuration descriptor values. Recovered MUSBHCD contains the dynamic lookup name `HcdSelectConfiguration`. The original-selector ARM test executes the actual recovered USBD function with the measured four-configuration descriptors and simulated registry calls: value 3 selects descriptor index 2, value 4 selects index 3, missing/unknown values are not accepted. No live kernel function is called by the GUI.

This selection applies during the **next USB enumeration**. Open the internal app before connecting the phone; if already connected under config 1, unplug/reconnect once. The screen displays `Config: active/3`. The driver continues to validate the host's native active-config/interface cache before opening pipes. It does not send a raw SET_CONFIGURATION that could leave CE's cached state inconsistent.

Stage **10** identifies policy open/write/readback errors. A conflicting existing policy is preserved and setup stops. A newly created policy is marked with `MuxConfigOwned.v1=1` in the lab identity key before the write. Removal deletes a lab-owned value only if it still equals 3; preexisting matching values and externally changed values are preserved, along with shared parent keys. The existing two-tap removal control handles this automatically.

Current checks include 36 actual-ARM UI cases, 37 driver cases, 10 registrar cases and five original-selector cases. Configuration selection and version negotiation succeeded on the actual car; custom-app and built-in-service exchanges still need physical tests. Run `python iphone-usb/tests/original_selector_test.py` in the full workspace, which supplies the recovered ROM and measured report fixture.

### Physical setup failure and correction

The owner's returned session recorded **stage 3 / C1**, PID 12A8, and zero callbacks. In that build stage 3 was precisely `LoadLibraryW("usbd.dll")`; the app never reached registration. C1 is error 193, `ERROR_BAD_EXE_FORMAT`. The report proves that load failed, but does not establish the loader's underlying reason or USB compatibility.

The correction avoids that library load. Recovered original `usbd.dll` code at C0631824 creates `HKLM\Drivers\USB\ClientDrivers\<ID>`. C0631B48 builds the LoadClients hierarchy and writes its leaf's `DLL` as REG_SZ. C0633ED0 formats vendor/product in decimal (`%u_%u`) and all-unspecified class tuples as `Default`. The equivalent exact lab key for measured 05AC:12A8 is `HKLM\Drivers\USB\LoadClients\1452_4776\Default\Default\AzeraIPhoneLab.v1`. The app verifies the DLL path by registry readback and refuses an existing foreign/malformed DLL value. Removal deletes the lab leaf and lab identity only; shared/OEM parent keys are preserved. A successful write/readback still does not prove CE loaded the client or enumerated the phone. Both UI and fallback registrar use the corrected path.

Removal uses two large taps on **Remove driver**, with the phone unplugged, followed by reboot. This is separate from routine testing and has no modal prompt. The old registration utility remains an optional fallback.

The earlier ARM UI suite covered 26 automation, registry write/readback failures, ownership checks, export, offset, painting and touch cases. The driver suite also checks rejection tracing. These checks use simulated CE/USB calls; later physical reports confirmed setup and the version handshake.

### Historical v1 dialog workflow (superseded by v2 above)

1. Connect the unlocked phone to the Windows PC with the existing cable. From this workspace run:

   ```powershell
   powershell -File iphone-usb/tools/prepare_pid.ps1
   ```

   This creates `dist/AzeraIPhone.pid` only if one matching Apple parent device is present. It does not change drivers. If several devices are present, use the read-only inventory from `analysis/capabilities/iphone-direct-usb/Collect-IPhoneUsb.ps1`, then pass the verified four-digit product ID using `-ObservedPID`. Do not guess a PID from a web example. Supported lab range is `1290–12AF`. The PID file is ASCII with no BOM; it is not included in the generic package because the actual phone identity is still unknown.

2. Using the existing CE file-copy/launcher workflow, place the PID file and all three CE binaries together in a dedicated writable directory on the head unit, such as `\DiskA3\IPhoneLab\`. Retain the existing head-unit backup and recovery access. Launch `AzeraIPhoneRegister.exe` explicitly and choose YES. The utility derives the DLL path from its own directory and registers Apple VID `05AC` plus **that exact observed PID**. Other settings are wildcarded so the descriptor collector can claim the whole matched device.

3. Connect the unlocked phone to the factory USB port. Open `AzeraIPhoneTest.exe`. Attachment automatically performs only standard GET_DESCRIPTOR and GET_CONFIGURATION reads. It records up to eight configurations, 4096 bytes each, without fetching serial strings. No configuration or alternate setting is changed.

4. Choose NO in the main diagnostic to save `AzeraIPhone-report.bin` beside the executable and refresh the display. Before trying a handshake, confirm **Descriptors collected** and nonzero mux IN/OUT endpoints. Interface 256 with endpoints zero means no usable mux interface was selected from the active configuration. A report can still identify mux candidates in other configurations.

5. Choose YES in the main diagnostic, then YES in the test selector for **usbmux version only**. A valid response produces **Mux version response confirmed**. This needs no companion app and does not establish pairing, media support, internet access or application delivery. The version-2 setup message is also sent if version 2 was negotiated.

6. Unplug/reconnect to repeat a test or recover after a protocol failure. If a transfer cannot be cancelled or closed, the lab driver refuses further attachment until reboot. Record the report before rebooting.

If the diagnostic never sees attachment, the factory port may not enumerate the phone through this CE USB host, the device identity may differ, or driver loading may have failed. That result needs investigation; it is not a signal to register every USB class. The model's historical iPod cable requirements apply to the factory media protocol; this direct computer-host experiment is a separate unproved path.

## Companion request/reply

On a Mac, create an iOS 16+ SwiftUI app in Xcode and replace the app source with `iphone/AzeraUsbLab.swift`, or generate a project using the included XcodeGen specification. Select a signing team and run it on the iPhone. Xcode compilation, provisioning and real iOS behavior remain unverified here.

The app binds a TCP listener to `127.0.0.1:32413` on the phone, replies to one bounded ping and waits for the host to close. It stops on leaving the foreground. The editable text is limited to 192 UTF-8 bytes. A successful local listener startup does not prove USB reachability.

First isolate phone-app behavior on a computer with working Apple/usbmux support and `iproxy`:

```text
iproxy --local 32414:32413
python iphone-usb/tools/host_ping.py
```

`--local` selects the USB device in the checked upstream implementation. Use its own `--help` if your installed version differs. The script connects only to the local forwarded port and requires a matching nonce response. No tools were installed globally and no PC-to-phone tunnel has been opened by this work.

The current UI automatically schedules **command 2**, a full companion request/reply. It paints the returned UTF-8 text and archives completed attempts. Put an exactly one-byte `AzeraIPhone.mode` file beside the internal EXE to select `1` (version only), `2` (companion app), or `3` (built-in phone service). Missing or invalid mode files use mode 2. Connect only after opening the diagnostic and starting the phone listener.

An [Expo / EAS companion](iphone/expo/README.md) is included for a Windows development workflow. Expo Go can preview the UI; the native socket listener requires the signed EAS build. The preview build contains JavaScript and runs without Metro in the car.

Mode 3 connects to the built-in lockdown service on port 62078 and sends only an XML plist `QueryType`, framed by a four-byte big-endian length. It validates an exact `com.apple.mobile.lockdown` string reply, without device-value queries or pairing. The narrow parser accepts string dictionaries and rejects error replies, wrong types, duplicate required keys, oversized data and unsupported representations. This isolates socket transport from app installation; it does not establish trust or custom-app access.

The latest physical report confirms USBmux version 2 with no USB error. The new application/service code remains untested on the head unit. Connected receive requests use one endpoint maximum packet (512 bytes on the measured phone) with short transfers allowed. The version receive retains the successful exact 20-byte path and prior timeout fallbacks. Mux receive-sequence echo follows the checked upstream implementation's offset 14; TCP sequence validation remains separate.

**Host trust remains an integration gap.** This build does not implement lockdown pairing, certificates, pair-record storage, or privileged Apple services. It also does not implement MFi/iAP. Whether an unlocked foreground custom listener is reachable without additional host pairing on this exact iOS release must be established by the computer baseline and real CE test. A PC trust record is not automatically the head unit's trust record. If pairing is required, it needs a normal pairing implementation; this driver supplies no bypass.

## Report, errors and removal

Decode a returned report on this PC:

```powershell
python iphone-usb/tools/read_report.py AzeraIPhone-report.bin --extract-to decoded-configurations
```

The snapshot includes descriptors, selected interface, counters, stage, errors, nonce and returned test text. It does not contain serial strings, pair records, calendar contents or credentials. Transfer logs are archived for each attachment generation per boot; mode 4 also archives its mirror diagnostic in the driver. Generation names reset on reboot; retain PC copies between visits.

| Hex error | Meaning |
|---|---|
| `2004` | Descriptor read/parse failed, or CE's active-interface/configuration cache disagreed |
| `2101` | No mux interface selected in the active configuration |
| `2102` | Bulk pipe opening failed |
| `2103` | Version send/read/validation failed |
| `2110` | The selected phone port reset/refused the socket connection; in app mode check that the companion listener is open |
| `2111` | The phone advertised insufficient receive window for the bounded request |
| `2112` | Built-in-service reply exceeds the length limit or framing is invalid |
| `2113` | Built-in-service reply is unsupported or does not confirm the expected service |
| `2104` | Version-2 setup write failed |
| `2105` | App SYN/connect reply rejected or unavailable |
| `2106–210A` | ACK, ping, packet receive, size or subsequent write failure |
| `210B–210C` | Invalid application size, header or nonce |
| `210D` | No complete matching reply within the bounded attempt |
| USB detail `2001/2002/2003` | Cancellation stuck / transfer timed out / transfer close failed |

To remove the binding: unplug the phone, run registration utility with the **same PID file**, choose NO, then reboot to unload the retained lab DLL reference. Preserve that PID file until removal is complete. Delete the dedicated lab directory afterward if desired. The program does not persist the registry itself; CE persistence across reboot has not been measured.

## Implementation and checks

The client validates the device and required API pointers before claiming it. Raw descriptor parsing requires the exact mux class/subclass/protocol `FF/FE/02`, alternate zero, exactly two bulk endpoints with opposite directions, and valid packet sizes. It checks CE's cached active configuration and interface before opening pipes. Ambiguous/malformed candidates are rejected. Configuration switching is intentionally not implemented: arbitrary control SET_CONFIGURATION could leave CE's cached state inconsistent.

USB receive framing supports fragmented/coalesced mux packets, bounded at 65536 bytes. Input uses the short-transfer flag corroborated by the original `USBHID.dll` interrupt read at `C0642064` (`0x280` = IN + short permitted). Version 2 carries magic and sequence fields; the TCP-shaped connection validates ports, SYN/ACK, ACK range and receive sequence. The application format is `AZP1`, kind, reserved byte, big-endian length, big-endian nonce, then up to 192 payload bytes. The nonce detects a mismatched response; it is not cryptographic authentication.

The driver has one worker and static transfer buffers. It pins its own DLL so a detach cannot unload active worker code. Cancellation is bounded; if ownership cannot be resolved, memory and handles are retained. After detach, reconnect checks for late completion and successful closure; unresolved ownership still requires reboot. The pinned reference and shared mapping are deliberately retained for this lab driver's lifetime. This is not a general hot-unload driver.

Builds/checks in the workspace:

```powershell
python iphone-usb/ce/build-ce.py
& analysis/collector-tools/ziglang/zig.exe cc iphone-usb/tests/core_test.c -o iphone-usb/tests/core_test.exe
& iphone-usb/tests/core_test.exe
python iphone-usb/tests/arm_test.py
python iphone-usb/tests/register_arm_test.py
python iphone-usb/tests/host_ping_test.py
```

The CE build reuses the existing workspace's Zig toolchain and PE packer. Every named import resolves against the recovered original CoreDLL; ARM PE relocations and exports are checked. Test results in `dist/` identify the tested binary hashes. Actual ARM tests exercise normal v1/v2 replies, USB/application fragmentation, coalescing, incorrect identities, malformed descriptors, cache mismatch, short transfers, timeouts/cancellation, invalid version, refused connection, mismatched nonce, thread failure, actual detach callback and reconnect. Registration tests use simulated APIs and verify rejection of missing/malformed PID files, cancellation, exact binding and removal. Host-client tests use loopback fixtures. **None of these tests establishes physical USB compatibility or validates the Swift app.**

The next evidence needed is the actual descriptor report and version-test result with the owner's existing cable. Features and Homebrew integration should follow that result.
