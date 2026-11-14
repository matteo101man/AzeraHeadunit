# Current Homebrew: v7

Package: `usb-sky-menu/AzeraSkyMenu-v7-USB.zip`.
SHA256: `3aa2cbfc91983ae6c517b1dc3056c19a656415503e6f479ad01da30ab1c8d68e`.
Plugin SHA256: `9cbc1e6d71a1cc433068085865310485dde0c641268b7bc34463434e931b52e9`.
Standalone SHA256: `3fc469620dcbce9db1c1bf3f010a3ccf9105222dbfcbc12a76e4b73f59365f10`.

The native scene now uses themed seek/track and volume icons without Seek captions. Bluetooth previous/next replaces seek only when the original LibTMU cached music-profile state confirms connection. Play, Audio off, Mute and Tune buttons are removed. Default audio activation respects known physical mute/off state. OEM source, station and volume changes refresh while the app is open.

Physical volume changes glow the matching icon for 400ms; repeated changes renew the glow. Verified OEM seek states 4/5 light both seek icons while seeking. Direction is unproven in those states; the resulting station frequency change lights the corresponding direction. Polling uses elapsed time rather than paint counts.

KK smoothly turns his head toward recognized controls and returns forward. A pastel expanding ring marks taps inside this app only. Button sounds are requested even when the OEM controller is ready; API failure does not block commands. Actual speaker routing remains to be tested in the car.

Final ARM validation passed for controller/UI callbacks, live cache changes, glow expiry, head interpolation/return, ring cleanup, sound failure, five standalone cases and 23 installer cases. Original controller synchronization has 42 passing ARM checks. Bluetooth fixtures execute the original builder/parser/getter connection path. Reports are in `usb-sky-menu/v7-*-validation.json` and `analysis/tests/v7-controller-sync-validation.json`.

The Wi-Fi helper is unchanged from v5 and saves reports to USB; physical WLAN availability remains untested. Song title/artist metadata is unresolved. The standalone firmware emulator has no real car controller or Bluetooth module; unavailable fields there are intentional. Physical playback, reception, phone transport, control synchronization and amplifier sound still require a car test.

Upgrade/removal instructions are in `AzeraSkyMenu-v7/README.txt` inside the ZIP. Exact old installers are included as removal tools; all prior packages and original firmware are preserved. Use the existing CE desktop entry method with the DLL unloaded, remove the matching old version, then install v7. Do not use the Hyundai updater.
