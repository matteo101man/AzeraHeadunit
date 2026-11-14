Azera Homebrew v9 - microphone and fuel diagnostics

From the CE desktop with the old plugin unloaded, run the exact remover matching the installed version from PreviousVersionRemoval-v9. Select NO then YES. RemovePrevious-v7.exe also covers v7.1; RemovePrevious-v8.exe removes the original v8. Then run AzeraSkyMenu-v9/AzeraMenuInstall.exe and select YES. Restart normally. Keep old packages and both folder names. USB is DiskB in the car. No Hyundai updater or ROM/map/driver/registry changes.

Microphone rhythm starts automatically inside Hyundai. Known idle voice/call status is required; this uses cabin microphone energy, not direct radio/Bluetooth song samples. Speech and road noise may move KK. USB runtime logs record format, readiness changes, exact waveIn error codes, ten-second completed-buffer/sample/peak-energy/onset summaries, and no-sample stalls. No raw audio is saved or transmitted.

Fuel: no data appears below Mic rhythm. Tap Fuel for diagnostic details in the USB runtime log. There is no verified native tank-level getter or linked OBD adapter. PID 2F support is untested; no vehicle PID requests are sent. An unavailable reading is never displayed as zero percent.

Voice detection remains unavailable: private Nuance initialization has not completed and no wake listener runs. Each opening records this. Tapping KK is only a bubble preview and records that explicitly. The isolated Nuance helper is not included here; its timeout must be proved before a car test.

Radio/Bluetooth controls, physical-control synchronization, automatic unmute, bubble hiding RADIO/station bar, and experimental button sound routing retain v8 behavior. Bluetooth source switching and song metadata remain unresolved. Button audibility and microphone coexistence still require in-car tests.

Testing: leave Homebrew open with music and quiet intervals for at least 30 seconds; try a normal OEM voice prompt/call transition when parked, then close/reopen. Tap Fuel and KK once. Preserve the NEW Azera-menu-runtime-*.txt on USB. New logs skip older names rather than replacing them.
