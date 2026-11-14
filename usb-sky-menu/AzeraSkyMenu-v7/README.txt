AZERA HOMEBREW RADIO v7

This native ARM Windows CE plugin adds controls to the animated Homebrew app.
Open it from the Hyundai Radio, Sound or Clock Setup Homebrew header button.
It resolves the original firmware controller DLLs already loaded in that media
process. It does not load another controller, patch firmware, or issue guessed
vehicle commands.

Wi-Fi diagnostic and USB results
-------------------------------
Keep the AzeraSkyMenu-v7 folder at the root of the USB (\DiskB). Tap Wi-Fi check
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

Button sounds
-------------
Demo chiptunes are now requested when using the Hyundai plugin, as well as the
standalone app. Source, seek/track, volume and Wi-Fi buttons request the
short effects. Keyboard selection/activation/seek does too. Close/Return remains
silent; empty touches and animation timers do not play effects. A failed PCM
request does not block the controller command.
The prior v4/v5 plugin suppressed effects when controller libraries were ready.
This fixes that suppression; physical car speaker routing still needs testing.
These effects use the existing Windows CE WAV1 path. PC preview mirrors PCM on
the host; that does not prove headunit amplifier playback. The original car
test may have used an older version, so its silence cannot be assigned to this
suppression without identifying that installed DLL.
If still silent in the car, return USB Azera-menu-runtime-*.txt logs. They record
PCM selection submitted or Selection sound unavailable. Submission alone does
not prove that audio reached the speakers. Volume/mute/audio source can affect
physical audibility; no guessed audio routing commands are added.

Controls and live status
------------------------
AM/FM/SAT/MEDIA request the original sources. The highlight follows returned OEM
source state in the plugin; a request is not treated as an acknowledged change.
The two seek bubbles show themed arrow icons without text captions. When the original Bluetooth music
profile status confirms a connection they become previous/next track icons.
Disconnect or unknown status restores seek; click-time state is checked again.
Pairing alone is not a music-profile connection. Starting Phone music/pairing
still uses Hyundai. Song title/artist metadata is not decoded.
The two speaker bubbles adjust volume down/up. Matching icons glow on touch and
reported station/volume changes, extending while knob updates arrive. Both seek
icons glow while the OEM reports seek in progress because its two busy states
do not have a proved direction order. Completed frequency changes identify the
matching direction. Play, Audio off, Mute and Tune
buttons are removed. Opening requests audio-on once for verified radio/satellite/
media sources, preserving native mute/off because the cache cannot distinguish
those states. Polling never repeatedly forces audio-on or changes mute/volume.
Real reported source, station and volume update about every 240 ms as the normal
OEM MICOM handlers receive physical button/knob changes. Until status exists the
screen shows unavailable. The overlay is attached to the highest suitable window in the same Media
process so switching OEM source shots can retain it. It remains below other
applications and does not override phone/navigation windows.
Clicking buttons smoothly turns KK's head toward the button, holds briefly, then
returns forward. Volume/source/station changes also direct his gaze. A pastel
expanding tap ring marks touches only in the Homebrew window; it does not install
a global input hook or draw on Hyundai menus. Blank taps show the ring silently.
Return to Hyundai/Close exits. Arrow left/right use current seek/track controls;
up/down move source selection and Enter requests it. Escape closes.

Install / upgrade
-----------------
Keep the old package for removal. From the CE desktop use the matching exact
old removal tool in PreviousVersionRemoval-v7: choose NO, then YES. If the
installed DLL differs, it refuses to delete it; use the matching v1/v2/v3/v4-radio/v4/v5/v6 tool.
The DLL must not be loaded: use your existing CE desktop boot method.
Run AzeraSkyMenu-v7/AzeraMenuInstall.exe and choose YES after removal.
Restart normally and open Homebrew from Hyundai Radio or Sound.
To uninstall v7 later, run this v7 installer and choose NO, then YES.
The installer refuses to overwrite or remove a foreign/altered plugin.
Do not rename executables to install.exe or use the Hyundai updater.

Standalone / desktop preview
----------------------------
AzeraSkyMenu-v7/AzeraSkyMenu.exe opens the same native scene from CE desktop.
Vehicle controls are deliberately unavailable there: Hyundai's in-process
controller state is required. Standalone source selections play short earcons.
For real firmware integration preview, run desktop-emulator/Start-Azera-Workbench.bat
and open the Firmware page. The workbench selects v7 when available.

Validation
----------
Actual ARM execution verifies simplified controls, OEM cache synchronization,
connection-dependent track/seek switching, head interpolation/return, tap-ring
expiry/cleanup, sound failure, standalone and exact-byte installer checks.
The unchanged v5 Wi-Fi helper has separate ARM tests for its report and device-query paths.
Physical Wi-Fi support and nearby networks still require running it in the car.
See source-v7 and v7-*-validation.json in the project for evidence.
