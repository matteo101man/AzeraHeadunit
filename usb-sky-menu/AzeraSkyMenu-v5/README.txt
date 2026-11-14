AZERA HOMEBREW RADIO v5

This native ARM Windows CE plugin adds controls to the animated Homebrew app.
Open it from the Hyundai Radio, Sound or Clock Setup Homebrew header button.
It resolves the original firmware controller DLLs already loaded in that media
process. It does not load another controller, patch firmware, or issue guessed
vehicle commands.

Wi-Fi diagnostic and USB results
-------------------------------
Keep the AzeraSkyMenu-v5 folder at the root of the USB (\DiskB). Tap Wi-Fi check
in the app. A separate diagnostic opens and saves each run into a fresh
\DiskB\Azera-wifi-results\RunXXXXXXXX\report.txt folder. Its result window
reports whether the file was saved. You can also run AzeraWifiCheck.exe directly
from the CE desktop without installing the plugin. Return the results folder for
analysis. Existing reports are retained. This is a hardware/driver diagnostic;
installed generic networking components alone do not prove a Wi-Fi radio.
The report records live NDIS bindings, selected driver registry values, WLAN
identification, current SSID/RSSI where supported, and nearby network results.
A scan is requested only for an adapter with confirmed WLAN support. It waits
briefly, then reads the driver list; acceptance does not prove scan completion.
Unsupported scans and potentially stale cached results are identified in the
report. The helper does not join networks, change passwords or install drivers.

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
old removal tool in PreviousVersionRemoval-v5: choose NO, then YES. If the
installed DLL differs, it refuses to delete it; use the matching v1/v2/v3/v4-radio/v4 tool.
The DLL must not be loaded: use your existing CE desktop boot method.
Run AzeraSkyMenu-v5/AzeraMenuInstall.exe and choose YES after removal.
Restart normally and open Homebrew from Hyundai Radio or Sound.
To uninstall v5 later, run this v5 installer and choose NO, then YES.
The installer refuses to overwrite or remove a foreign/altered plugin.
Do not rename executables to install.exe or use the Hyundai updater.

Standalone / desktop preview
----------------------------
AzeraSkyMenu-v5/AzeraSkyMenu.exe opens the same native scene from CE desktop.
Vehicle controls are deliberately unavailable there: Hyundai's in-process
controller state is required. Standalone source selections play short earcons.
For real firmware integration preview, run desktop-emulator/Start-Azera-Workbench.bat
and open the Firmware page. The workbench selects v5 when available.

Validation
----------
Actual ARM execution verifies the radio/Bluetooth controls, new helper launch
success/failure paths, standalone behavior, and exact-byte installer checks.
The Wi-Fi helper has separate ARM tests for its report and device-query paths.
Physical Wi-Fi support and nearby networks still require running it in the car.
See source-v5 and v5-*-validation.json in the project for evidence.
