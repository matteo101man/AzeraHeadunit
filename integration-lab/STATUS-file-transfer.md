# Current continuation: coupled Android, BLE and original CE

Newer iPhone evidence is in [the iOS checkpoint](STATUS-ios.md): stable guarded
runtime and actual ARM driver → live iOS virtual USBmux/lockdown QueryType now
pass. Native-host and coordinated ARM mutual TLS also pass. The full iPhone
companion now compiles, installs and launches in the VM, with rendered UI.
CoreBluetooth reports unsupported in that VM; original-ROM CE TLS and physical
Bluetooth remain unfinished.

The combined path now passes: the actual Android APK sends a binary file over
authenticated encrypted virtual BLE, through a bounded USB-frame relay into the
real production inbox worker on the original CE ROM. The exact saved CE file is
hashed and the application joins its workers on exit. The relay does not contain
a file receiver or generate a success response. See `combined-validation.json`
and `checkpoint-validation.json` for current executable/APK/source pins.

Static pages now paint at most every 200 ms instead of every 40 ms; component
polls still run every 40 ms, animated home remains at 40 ms, and taps/status
notifications paint immediately. Actual ARM routing checks verify these rules.
For the same 512-byte file, APK and relay, one preserved coupled run fell from
99.282 seconds to 12.802 seconds after this change. `redraw-comparison.json`
records the comparison and its limits: emulator scheduling/load can vary, and
this is not measured physical-car throughput, CPU usage or FPS.

The native touchscreen now tracks complete captured contacts. Orphan releases,
drags, off-screen coordinates, interrupted/stale presses and page changes cancel;
small release wobble keeps the original target. Seventeen ARM routing groups and
the original CE capture/settings/storage regression pass. Read
[the pen-input notes](../usb-sky-menu/source-replacement/PEN-INPUT-NOTES.md) for
the exact jitter/timeout rules and unverified physical-panel limits.

The ESP32 Wi-Fi continuation now reaches the native headunit. Settings → Wi-Fi
has a paged network list, explicit Scan/Off, and a centered masked password
keyboard. The optional CE USB driver service preserves the original BLE mailbox
ABI and handles Wi-Fi independently of a paired phone. Fourteen actual ARM DLL
scenarios cover validation, generation changes, cancelled transfers, retained DMA
and a failed USB-handle close. The latter now reports fault 0x1007 and refuses
further traffic instead of leaving apparent readiness behind.

The original CE ROM passes real touch navigation/password entry, exact queued
Scan/Join/Off packets, status updates and joined shutdown, with a synthetic driver
mailbox peer. The corrected screens are under `wifi-ui/`; no address/status text
overlaps and the QWERTY rows are centered. The current 448,000-byte app has 102
original-ROM-resolved imports. Its settings/storage/touch regression, real CE
file inbox and coupled Android BLE → original-CE saved-file proof were refreshed
against that exact executable. `wifi-native-refresh.json` records the serial runs.

The [network service continuation](STATUS-network.md) now integrates a CE PPP
interface with these controls. The actual app, lifecycle service, CE socket
stack and combined USB driver pass together on the original ROM using an
emulated radio/controller/device. The screen reports the negotiated headunit
address and distinguishes it from radio association. The separate service test
covers Off/reconnect and private profile/provider cleanup. External internet,
physical RF, BLE/Wi-Fi coexistence and original-ROM physical USB attachment
remain unverified. A scoped touchscreen installer and local experimental bundle
now pass original-ROM setup checks; production installation acceptance and the
finished factory replacement release remain pending.

The radio continuation now adds a centered AM/FM1/FM2, tune and seek page with
preset navigation. Seven actual ARM page/queue groups and the original-ROM
private tuner-peer run pass, including exact band/tune packets and matching
readback. The normal deployment build shares those sources but still starts
with vehicle transport disabled. Physical reception and audible routing are
unverified. `radio-controls-checkpoint.json` pins this evidence. File transfer,
network controls and coupled Android/CE regression were refreshed against this
same 448,000-byte executable.

The previous goal turn made implementation progress. This turn adds an actual
streaming file path, both phone sender cores, a native Android app and a live
Android Bluetooth integration test. The goal remains active. The whole factory
replacement is not complete; preserve its full feature inventory.

## Implemented

- **Headunit:** Phone → File transfers. Large centered controls select Internal
  or USB / SSD inbox, explicitly enable receiving, and stop/cancel. Destination
  is locked during a worker. CRC32/length-verified files publish with flush,
  close and same-directory rename; existing files stay intact. Capacity reserve,
  timeout/disconnect cleanup, bounded queues and joined shutdown are enforced.
- **Shared wire:** ASCII `AZF1` messages within the existing bridge's AB_TEXT
  envelope. No firmware/USB frame-version change. Disk snapshots on the senders
  avoid holding whole files in RAM. Explicit retries are idempotent.
- **iPhone:** SwiftUI picker/retry/cancel integration and Foundation sender.
  The Foundation implementation is compiled/executed against the production C
  receiver. The full UIKit/CoreBluetooth app is now compiled against Apple's
  SDK and installed/signed/launched inside the iOS VM. CoreBluetooth reports
  unsupported there, so no iPhone GATT/file transfer is proven by that launch.
  This is not an installed physical iPhone app.
- **Android:** Native document picker, BLE scan/GATT, PIN entry, transfer state,
  retry/cancel and runtime permissions. APK is built and signed locally with
  the task debug key. Android API 26 minimum / 35 target, no Gradle dependency.
- **Emulation:** Android 15 AOSP ATD, 1536 MiB RAM / two CPUs, WHPX verified.
  Actual Android app and Bluetooth stack connect over netsim to the authenticated
  Bumble virtual ESP32 service, with real SMP encryption/PIN pairing. Saved-bond
  reconnect and binary file receipt passed. Earlier standalone radio tests used
  a production C receiver DLL with memory storage. The newest combined test uses
  the original CE app and actual CE file APIs instead.

## Evidence

Current hashes and exact source pins are in these reports; validate them before
reusing an older green result:

| Report | What it proves |
| --- | --- |
| `usb-sky-menu/GMarket-replacement-v1-candidate/build-validation.json` | Current native ARM executable and original-ROM-resolved imports |
| Candidate `native-validation.json` | Original-ROM clock/settings/brightness/IPC/lifecycle and USB browser regression |
| Candidate `phone-files-native-validation.json` | Actual CE worker, mailbox, create/write/CRC/flush/close/rename, exact 130-byte readback and joined exit; synthetic phone peer |
| `source-replacement/build/phone-files-tests/validation.json` | Integrated production ARM worker/UI; simulated filesystem/scheduler/bridge failure cases |
| `phone-bridge/tests/build-file-transfer/validation.json` | Same receiver executes 23 host and 23 ARM cases, including original bridge framing |
| `D:\AzeraEmulators\swift-tests\interop.json` | Actual iPhone Foundation sender: 64 KiB binary, empty, duplicate ACK and corruption interop |
| `phone-bridge/iphone/build-validation.json` and `integration-lab/ios-companion-validation.json` | Full packaged SwiftUI/CoreBluetooth app, installed bundle and verified VM foreground; radio unsupported |
| `D:\AzeraEmulators\java-tests\interop.json` | Actual Java sender plus 20-byte BridgeWire framing interop |
| `phone-bridge/android/dist/build-validation.json` | APK build/signature verification and current source hashes |
| `D:\AzeraEmulators\android-build\ble-integration.json` | Actual APK/Android BLE stack, authenticated encrypted virtual radio/GATT and exact binary receiver hash |
| `integration-lab/combined-validation.json` | Coupled APK/radio/USB-frame relay/original-ROM production worker, exact CE saved file and joined exit |
| `source-replacement/build/redraw-tests/ui-validation.json` | Actual ARM app timer/tap/status routing and worker polling cadence |
| `source-replacement/build/pen-tests/ui-validation.json` | Actual ARM complete-contact, capture, cancellation and jitter rules |

The current pen-enabled build also passed the coupled Android/CE transfer. Its
native settings regression completes `checks 000003FF`; the real inbox regression
completes its 130-byte readback and joined exit. The redraw timing comparison
deliberately uses preserved pre-pen snapshots, so later changes cannot silently
become part of that comparison.

See [the protocol specification](../phone-bridge/FILE-TRANSFER.md) for invariants,
limits and commands. Source mirrors are generated by `sync-phone-wire.py` and
checked against canonical bridge headers by the standalone build.

The current manager still embeds the older application. Sealed ZIPs also describe
earlier builds. A manager rebuild, affected full regression and strict package
seal remain required before a new installable release. Existing factory backups,
physical car captures and old sealed packages remain preserved.

## Running test environments

- Android: `integration-lab/Start-Android.ps1`; dedicated serial `emulator-5556`.
  Session metadata `D:\AzeraEmulators\android-session.json`. Always target this
  serial explicitly; do not restart the global adb server or touch other devices.
  SDK, AVDs, build outputs, test keys and dependencies live under
  `D:\AzeraEmulators`. Android CLI package IDs use slashes in the new CLI.
- The AOSP ATD image intentionally defaults to
  `debug.hwui.drawing_enabled=0`. For visual checks set that property to `true`
  through adb, then relaunch the task app. First screenshots were black until
  this was corrected. Wait for UI idle before interpreting an entry-animation
  screenshot. A rendered app screen is in `android-build/azera-main.png` on D:.
- AOSP ATD omits Settings/SystemUI pairing and DocumentsUI. The app now provides
  a manual six-digit PIN dialog for the selected bridge and handles absent file
  pickers without crashing. The instrumentation uses only its private 512-byte
  fixture; it does not claim to test a real document provider on this slim image.
- Virtual BLE server: `D:\AzeraEmulators\ble-venv\Scripts\python.exe
  integration-lab/virtual-ble-bridge.py`. Bumble 0.0.235 plus its Android extra.
  `run-combined.py` now owns and terminates its virtual BLE service. Revalidate
  process ownership before polling or restarting. State and test-only pairing
  material are under `ble-lab` on D:.
  Use random identity addressing to match its advertised static random address.
  The first virtual profile used a conflicting identity; the corrected profile
  is `F0:F1:F2:F3:A3:02` with `keys-v2.json`. Its prior profile is preserved.
- `python integration-lab/test-android-ble.py` runs the actual APK instrumentation,
  optionally handles that virtual peripheral's fresh PIN, and checks the exact
  receiver checksum and authenticated/encrypted state at commit. Windows adb
  shell stdin truncated raw fixture bytes at Ctrl-Z; the harness now sends
  base64 and verifies the private file hash before testing.
- Earlier file-transfer tests used only the WSL Swift toolchain. The newer iOS
  checkpoint above separately records a live full VM and ARM USB service test;
  it does not turn those Linux sender tests into an installed UIKit-app proof.

## Scope still required

1. Extend the coupled streamed scenario with cancellation, collisions and
   disconnect cases. Preserve the now-passing joined path and timing evidence.
2. Build on the iOS VM, installed companion and now-passing ARM USB pairing/TLS:
   verify original-ROM CE integration and an actual companion transport. Keep Apple Account
   work separate; no account/authentication-service changes are part of this task.
3. Continue ESP32 Wi-Fi network application services and RF validation. The
   firmware's USB scan/join/status/off service now has CE driver and native UI
   controls, a centered masked password keyboard, ARM worker/driver tests and
   an original-ROM UI/mailbox scenario. The later network checkpoint adds an
   asynchronous CE PPP service, original-ROM sockets, DNS/off-subnet routing and
   a scoped setup tool. See `STATUS-network.md` for current evidence and the
   remaining complete ESP32 forwarding, physical USB and RF work.
4. The browser now crosses fixed 64-entry batches, with 1,025-file ARM checks
   and original-ROM enumeration/preview/empty/removal/recovery evidence. Continue
   actual media selection/playback and physical SSD/USB/filesystem acceptance.
5. Continue native touch cancel/activation and further performance improvements,
   within the car's actual panel/memory constraints, with measured evidence.
6. Complete the original standalone feature inventory, including managed factory
   Bluetooth/calls/audio, voice, radio, camera, ignition/power, physical controls,
   media and diagnostics. Navigation remains excluded by the earlier contract.
7. Refresh all affected release proofs, rebuild the manager and seal the package.
   Physical BLE/USB/SSD/power-loss and full car acceptance remain deferred.

Useful primary references checked:

- [Android GATT write APIs](https://developer.android.com/reference/android/bluetooth/BluetoothGatt)
- [Android device PIN API](https://developer.android.com/reference/android/bluetooth/BluetoothDevice)
- [Android virtual radios](https://developer.android.com/studio/run/emulator-networking-advanced)
- [Bumble Android netsim transport](https://google.github.io/bumble/platforms/android.html)
