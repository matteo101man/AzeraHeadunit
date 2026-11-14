Azera Homebrew v10 - optional CE Desktop button

First restart after removing v7 and verify the normal OEM display and reversing camera. Do not reinstall Homebrew before that check. If v7 has already been removed, no additional removal is needed. If v7 is still installed, use the included RemovePrevious-v7.exe from CE with the plugin unloaded: select NO, then YES. To install v10 later, run AzeraMenuInstall.exe and select YES. USB is DiskB in the car. No Hyundai updater or ROM/map/driver/registry changes.

Install the separate AzeraCEAccess-v1/AzeraCEAccessInstall.exe with YES to enable a CE Desktop button beside Homebrew in the Hyundai Radio, Sound and Clock Setting header. This launches only DiskA3/CeAccess/AzeraDesktop.exe. Return to Hyundai restores the existing factory window. The optional button is hidden if the separate helper is absent, and duplicate live launcher processes are prevented. The CE helper installer preserves Homebrew. Both packages are required for this shortcut; the original CE button sequence remains available.

Microphone rhythm starts automatically inside Hyundai. Known idle voice/call status is required; this uses cabin microphone energy, not direct radio/Bluetooth song samples. Speech and road noise may move KK. USB runtime logs record format, readiness changes, exact waveIn error codes, ten-second completed-buffer/sample/peak-energy/onset summaries, and no-sample stalls. No raw audio is saved or transmitted.

Fuel: no data appears below Mic rhythm. Tap Fuel for diagnostic details in the USB runtime log. There is no verified native tank-level getter or linked OBD adapter. PID 2F support is untested; no vehicle PID requests are sent. An unavailable reading is never displayed as zero percent.

Voice detection remains unavailable: private Nuance initialization has not completed and no wake listener runs. Each opening records this. Tapping KK is only a bubble preview and records that explicitly. The isolated Nuance helper is not included here; its timeout must be proved before a car test.

Radio/Bluetooth controls, physical-control synchronization, automatic unmute, bubble hiding RADIO/station bar, and experimental button sound routing retain v8 behavior. Bluetooth source switching and song metadata remain unresolved. Button audibility and microphone coexistence still require in-car tests.

Testing: leave Homebrew open with music and quiet intervals for at least 30 seconds; try a normal OEM voice prompt/call transition when parked, then close/reopen. Tap Fuel and KK once. Preserve the NEW Azera-menu-runtime-*.txt on USB. New logs skip older names rather than replacing them.
