# Homebrew v6: button sound requests restored

Current package: usb-sky-menu/AzeraSkyMenu-v6-USB.zip
ZIP SHA256: e49290ad1d7ece6f8438195f0d21446a4536629c10e781dcd40e16a2306f8ef3

v4/v5 suppress selection_sound when controller_ready; plugin with loaded OEM
controllers therefore makes no PlaySoundW calls on source taps. Standalone plays
those source tones, but old audio/control buttons were silent in both contexts.
The owner's earlier car test might have used v3: identify installed DLL before
assigning the physical silence solely to the later v4/v5 gate. Physical WAV1 /
SAF7730 / amplifier route remains unproved by PC WinMM mirroring.

v6 restores the five original 120ms chiptunes on source, audio/radio, Bluetooth
and Wi-Fi taps with or without OEM controller libraries. Keyboard selection,
activation and seek also request effects. Close/Return, blank touches and frame
timers stay silent. Uses existing PlaySoundW memory/async flag7; no routing,
volume, mute or persistent settings changes added. Failed PCM requests are
logged and controller actions still execute. Return USB Azera-menu-runtime-*.txt
logs if car still silent. Submitted PCM does not prove speaker audibility.

Actual ARM fixtures: 32 controller/UI cases including emitted WAV bytes with
OEM loaded, all five different waves, per-button emission and failure preserving
source/seek; 5 standalone; 23 installer. v5 Wi-Fi helper copied byte-for-byte with
its 14-fixture/original-driver validation retained. Old archives unchanged, exact
v5 removal installer included. CE desktop upgrade/uninstall instructions in ZIP.
Native preview prefers v6, v5, v4. App is displayed in original CE standalone
preview for menu inspection. Physical sound playback remains a car-test item.
