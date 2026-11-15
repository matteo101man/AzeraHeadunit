# Azera phone bridge — bench prototype

**Built locally, not proven on physical hardware.** This prototype provides a custom USB device that the Azera can load through a new CE driver, with iPhone and Android BLE companions. Current coupled emulator evidence is in [the integration checkpoint](../integration-lab/STATUS-file-transfer.md).

`iPhone app ⇄ authenticated BLE ⇄ ESP32-S3 ⇄ USB ⇄ AzeraBridge.dll ⇄ screen test app`

The iPhone does not plug into the factory USB port in this design. The ESP32-S3 does. This avoids depending on the old head unit's Apple USB/iPod implementation. The iPhone can eventually supply weather, calendar summaries, and destination results; this version transports text and ping/pong only. It does not add CarPlay, audio streaming, or internet tethering to CE.

## Contents and validation

- `dist/AzeraBridge.dll`: ARM Windows CE USB client. Imports checked against the recovered original CoreDLL. Exact USB identity and a protocol fingerprint are checked before normal communication.
- `dist/AzeraBridgeTest.exe`: independent screen diagnostic. NO refreshes and processes received messages; YES queues a ping; CANCEL exits. It is deliberately not integrated into Homebrew yet.
- `dist/AzeraBridgeRegister.exe`: explicit registration/removal utility. It registers only the lab VID/PID/revision and device class tuple. It never runs automatically.
- `firmware/`: ESP-IDF/TinyUSB/NimBLE source, targeting ESP32-S3-DevKitC-1 N8. Compiled with PlatformIO espressif32 6.10.0 / ESP-IDF 5.4.0.
- `iphone/`: SwiftUI/CoreBluetooth source, XcodeGen and SwiftPM build specifications. The full app now compiles in WSL with Swift 6.4.1, xtool 1.24.0 and Apple's iPhoneOS 27.1 SDK; the unsigned IPA and source hashes are in `iphone/build-validation.json`. Physical signing/Bluetooth remain unverified. See [Linux build instructions](iphone/BUILD-LINUX.md).
- Optional ESP32 Wi-Fi firmware, CE driver service, native touch controls and their test scopes are described in [WIFI-LAB.md](WIFI-LAB.md). Network application services and a CE IP adapter remain unfinished.
- `tests/`: protocol tests and Unicorn execution of the actual ARM DLL with simulated CE and USB calls. `dist/arm-test-results.json` identifies the tested DLL hash.

Tests cover corruption, duplicate retries, sequence wrap/gaps, queue backpressure, message size limits, rejected device identities/API tables, normal receive/ACK, malformed handshakes, short transfers, USB failures, cancellation and thread-creation failure. Simulated APIs cannot establish the real head unit's USB timing or driver lifetime behavior.

## Hardware and build

For the Hosyond ESP32-S3 N16R8 dual-USB-C board (Amazon B0F5QCK6X5), see
[the N16R8 compatibility and bring-up notes](HARDWARE-N16R8.md). Named N16R8
build targets use the existing 8 MB flash layout with PSRAM disabled; physical
USB, phone and car acceptance are still pending.

Use an ESP32-S3 board with **native USB OTG and BLE**, such as the configured ESP32-S3-DevKitC-1 N8. The board's USB-to-UART connector is for programming/logging; the **native USB connector** is the bridge data connection. Check the board's power-source requirements before connecting separate USB hosts; avoid backfeeding host power. No hardware has been purchased or flashed by this work.

From the repository root, build CE with `python phone-bridge/ce/build-ce.py`. This reuses the local Zig toolchain and PE packer already in the workspace. Run `python phone-bridge/tests/driver_arm_test.py`. The protocol test is a standalone C program, compilable with the local Zig compiler.

For firmware, activate `phone-bridge/.venv`, change to `phone-bridge/firmware`, and run `python -m platformio run`. PlatformIO 6.1.18 is installed in that local environment. `platformio run --target upload --upload-port <confirmed-board-port>` flashes the selected board; it has not been run. Use the UART monitor at 115200 for the pairing PIN. Build dependencies and generated files are excluded from the source package.

On a Mac, either run XcodeGen against `iphone/project.yml`, or create an iOS 16+ SwiftUI application in Xcode and replace its default app source with all three Swift files from `iphone/`. Add `NSBluetoothAlwaysUsageDescription` with a purpose string. Select your signing team and iPhone, then build/run. Keep the app foregrounded for this prototype. No background delivery claim is made.

## Bench sequence

1. Flash the board and confirm its UART log. It opens a 60-second pairing/advertising window at startup. Press and release BOOT while running to reopen it. Enter the displayed six-digit PIN on the iPhone. Bond keys persist; firmware does not erase NVS automatically.
2. Open the iPhone app, scan, pair, and wait for secure BLE transport readiness. This proves only phone-to-bridge access.
3. Before a head-unit test, verify native USB enumeration and the `AZBR` fingerprint on a development computer. `tools/usb_probe.py` performs that check with PyUSB and a suitable USB backend. It does not modify drivers or registry. Windows may require a lab-device-only WinUSB association; never change a hub or unrelated device's driver.
4. On a backed-up bench CE unit, place the three CE binaries together in a dedicated writable directory. Run `AzeraBridgeRegister.exe` explicitly, choose YES to register, then connect the board's native USB to the host port. The tool derives the DLL path from its own directory.
5. Run `AzeraBridgeTest.exe`. Pair the phone if needed, then press NO to refresh. Send text from the phone and refresh again. Send the phone's round-trip ping and refresh the CE diagnostic to process it; only a matching PONG confirms that round trip.
6. Disconnect/reconnect the phone and bridge, test rejection with no authenticated phone, and record any CE fault code. Confirm factory USB/audio behavior afterward. Stop on a fault rather than repeatedly installing drivers.
7. To remove the lab binding, unplug the board, run registration utility and choose NO, then reboot to unload its retained DLL reference. Remove the dedicated files afterward. No generic USB binding or OEM DLL replacement is used.

## Protocol and limits

The shared header is the wire-format authority. Frames are 20 bytes: `AZ`, version, kind, 16-bit little-endian sequence, length (0–8), START/END flags, eight payload bytes with zero padding, and CRC32 over the first 16 bytes. Complete messages are limited to 192 UTF-8 bytes. Each direction has 32 queued frames. PEEK is nondestructive; explicit ACK removes the head. Exact retries of the most recently accepted frame are idempotent. A BLE session change clears both bridge queues and advances an epoch observed by CE. Delivery is not durable across disconnect or reboot.

USB vendor requests: IN `0x40` INFO (16 bytes), IN `0x41` PEEK (20), OUT `0x42` ACK (sequence in wValue, no body), OUT `0x43` PUT (20). BLE service UUID ends `6A10`, TX `6A11`, RX `6A12`, ACK `6A13`; full UUIDs are in the source. Characteristics require encrypted, authenticated access. CRC detects corruption; BLE pairing provides link authentication.

VID `CAFE`, PID `40A3`, revision `0100` are **lab example identifiers, not an assigned product identity**. A production device needs an appropriate assigned identity and a review of pairing, logging, recovery and deployment.

The CE ABI is reconstructed using the original `usbd.dll` function table at `C06360D0` and Microsoft CE documentation. Some platform behavior still requires bench verification, including detach notification handling and asynchronous cancellation. The driver retains one self-reference and bounded shared-memory handles until reboot. If an outstanding transfer cannot be cancelled, its buffer remains allocated and further attachment is refused until reboot. This prevents deliberate buffer reuse while USB could still own it; it is not a proof against OEM stack bugs.

Microsoft references: [USB_FUNCS](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms923262(v=msdn.10)), [USBDeviceAttach](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms923216(v=msdn.10)), [USB_DEVICE](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms923207(v=msdn.10)), and [device notification callback](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms902162(v=msdn.10)).

The next acceptance milestone is a physical **iPhone → bridge → CE screen → matching reply**. Weather/calendar integration should follow that result.
