# Azera headunit network lab bundle

This local experimental bundle contains the standalone headunit app, phone
companions, ESP32-S3 firmware variant and explicit network-driver setup tool.
It is not the finished factory replacement or a flashable car OS image. No
physical car, USB attachment or Wi-Fi radio acceptance has been completed.

## Files

- `headunit/GMarket.exe`: standalone touchscreen app, including phone file
  transfer, USB/SSD browsing, Wi-Fi controls, centered radio controls and a
  Sound page with local volume drafts, explicit Apply and observed mute state.
- `headunit/AzeraBridgeNet.dll`: combined BLE/Wi-Fi/network USB client.
- `headunit/AzeraNetwork.dll` and `AzeraNetStream.dll`: asynchronous CE network
  lifecycle and private PPP serial provider.
- `headunit/AzeraNetworkSetup.exe` and `.dll`: explicit touchscreen installer
  and scoped driver-hosted registration helper.
- `phones/AzeraBridgeLab.apk` and `.ipa`: built companion apps. The IPA is a
  development artifact tested in the user's iPhone VM; physical iPhone signing
  and Bluetooth support remain unverified.
- `firmware/`: separate ESP32-S3 network variant. These are ESP32 binaries,
  not car firmware. The packager never invokes flashing.
- `manifest.json`: exact byte counts and SHA-256 hashes for every payload file.

Keep all files in `headunit/` together. The app and helper derive sibling DLL
paths from their own location; a registration therefore refers to that folder.
Do not move the folder while its registration is installed.

## Setup behavior

Nothing in this bundle runs automatically or registers a driver on launch.
`AzeraNetworkSetup.exe` presents centered 72-pixel Install, Remove and Close
buttons. Work runs on a joined worker thread; Close waits for an active operation.
For the bench setup flow, disconnect the ESP32 bridge and close the headunit app
before choosing Install or Remove. These operations have only been exercised
on the recovered ROM in a disposable emulator.

Install validates the sibling client DLL and registers only USB VID `CAFE`, PID
`40A3`, revision `0100`, device class/subclass/protocol `255/65/1`. It refuses an
existing competing registration. It records its own path and transaction phase;
an incomplete operation can be removed only when that ownership record matches.
The helper derives the DLL path internally and accepts no arbitrary registry path.

Remove checks ownership and unregisters that specific lab ID/settings. It does
not delete another driver's registration, replace a factory driver, flash the
car, configure automatic startup or take over the factory media process. Restart
after removal to unload any driver code that remains pinned from earlier use.

Error 170 means the bridge or headunit network service is active. Error 183 means
a conflicting registration/path/record exists; the tool preserves it. Error 2
means required files are missing. Error 13 means setup state is incomplete or
invalid. Do not treat a successful registration as a physical USB communication
test.

## Evidence and remaining work

The original ROM passes install, repeated install, removal, repeated removal,
wrong-owner and competitor refusal, missing-client refusal, active-bridge refusal,
malformed ownership-record refusal, and helper cleanup. Actual touch tests cover
passive launch, rejected orphan releases/gaps/drags, explicit operations and
clean exit. Factory HID/storage registrations remain present in those tests.

Other checkpoints cover original CE network sockets, DNS/off-subnet routing,
Wi-Fi fault/retry, coupled Android virtual BLE file transfer and iPhone VM app
launch. Host tests execute the firmware's exact SDK NAT packet translator.
These are separate proofs; complete ESP32 PPP-to-Wi-Fi forwarding, physical RF,
Bluetooth/Wi-Fi coexistence, physical iPhone Bluetooth, sustained performance and
the full factory feature inventory remain unfinished. See the included network
notes for test boundaries, including the SDK's UDP endpoint reuse limitation.

The radio page has AM/FM1/FM2, tune/seek and preset navigation. The normal app
still starts with vehicle MIM transport disabled. An isolated original-ROM run
with a private tuner peer proves exact touch-triggered packets and matching
readback; it does not establish physical tuner reception or audible routing.

Sound controls require fresh observations and radio ownership. The private
original-ROM test verifies volume/mute packets, draft cancellation and a lost
reply with no automatic retry. Refresh reads the current state without declaring
the earlier request successful. Physical amplifier behavior, complete call/camera
arbitration, EQ, balance/fader and ASL remain unfinished. See `docs/sound-controls.md`.

This bundle contains no phone pairing keys, Xcode archive, factory OS dump or
automatic flashing script.

The updated interface uses matching outlined pastel icons and puffy buttons,
with short bounce feedback and animated status badges. Tap a status symbol for
its diagnostic details. Storage browsing now crosses 64-entry batch boundaries;
empty, removed and failed paths are handled explicitly. `artwork/` contains the
seven source PNGs and generation prompts. The native app uses prepacked alpha
resources instead of decoding those PNG files at runtime. See
`docs/storage-and-icons.md` for behavior and test boundaries.
