AZERA HOMEBREW RADIO v4

This native ARM Windows CE plugin adds controls to the animated Homebrew app.
Open it from the Hyundai Radio, Sound or Clock Setup Homebrew header button.
It resolves the original firmware controller DLLs already loaded in that media
process. It does not load another controller, patch firmware, or issue guessed
vehicle commands.

Controls
--------
AM and FM request their original Hyundai sources. SAT requests satellite radio;
MEDIA requests USB media. The original controller handles availability, source
transition, and any attached device or subscription requirements.
Play enables audio. Audio off disables audio. Mute toggles the original mute.
Seek -/+ finds the previous/next station. Tune -/+ steps the tuner. Vol -/+
changes volume one OEM step. Tuning is enabled only when Hyundai reports a
radio source and an AM/FM band; UI selection alone does not enable it.
OEM settings returns to Hyundai Sound or Clock Setup when launched there.
From Radio, it tells you to use Hyundai settings; navigation Setup is separate.
BT Previous / BT Next request previous/next track through the original Media
-> PComh -> Bluetooth route. Select Phone music in Hyundai first. The original
Bluetooth process keeps its connection and AVRCP capability checks. A submitted
request does not prove a track change. Play enables audio; it does not issue an
unverified Bluetooth play/pause command.
Bluetooth connection/song labels currently show unavailable. The MCU Bluetooth
module flag does not prove that a phone is connected. Current-song metadata
requires decoding the separate Bluetooth process's original status interface.
Return to Hyundai closes the app. Arrow left/right seek; Enter activates the
selected source. Up/down changes the highlight. Escape returns to Hyundai.

Status says requested, unavailable, or waiting. A submitted request is not proof
of reception, playback or controller acknowledgement. No made-up station or
frequency is displayed. Real tuner/amplifier playback still requires car testing.

Install / upgrade
-----------------
Keep the old package for removal. From the CE desktop use the matching exact
old removal tool in PreviousVersionRemoval-v4: choose NO, then YES. If the
installed DLL differs, it refuses to delete it; use the matching v1/v2/v3/v4-radio tool.
The DLL must not be loaded: use your existing CE desktop boot method.
Run AzeraSkyMenu-v4/AzeraMenuInstall.exe and choose YES after removal.
Restart normally and open Homebrew from Hyundai Radio or Sound.
To uninstall v4 later, run this v4 installer and choose NO, then YES.
The installer refuses to overwrite or remove a foreign/altered plugin.
Do not rename executables to install.exe or use the Hyundai updater.

Standalone / desktop preview
----------------------------
AzeraSkyMenu-v4/AzeraSkyMenu.exe opens the same native scene from CE desktop.
Vehicle controls are deliberately unavailable there: Hyundai's in-process
controller state is required. Standalone source selections play short earcons.
For real firmware integration preview, run desktop-emulator/Start-Azera-Workbench.bat
and open the Firmware page. The workbench selects v4 when available.

Validation
----------
The original OEM ARM radio/sound export code was executed under Unicorn to
verify exact command bytes and no-argument request ABI. The actual v4 ARM UI callbacks
passed source, play/off/mute/seek/tune/volume, absent-library and absent-controller
cases; radio-source/status guards prevent stale-band tuning. Standalone ARM
message-loop, relocation, class/window/timer failure, and cleanup tests passed.
The original Bluetooth dispatcher and connected/streaming gates also passed
10 ARM cases verifying previous/next use the same native press/release events
as the original UI, with disconnected states rejected by the Bluetooth owner.
The matching installer passed install/removal and all established failure cases.
Full original-firmware CERF integration evidence is maintained separately in
this project's desktop-emulator and analysis folders. The emulator has no RF
receiver or physical amplifier. Physical car operation is unverified.
The old AzeraSkyMenu-USB.zip and old exact removal binaries remain unchanged.
