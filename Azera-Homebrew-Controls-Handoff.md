Current revision: v5 Wi-Fi/USB diagnostic. See Azera-Wifi-v5-Handoff.md.
Earlier v4 evidence follows.

# Homebrew radio and Bluetooth controls

October 6, 2026. This revision was requested by the owner; it supersedes the
earlier instruction to keep the highlight-only app as the current candidate.

## Package

`usb-sky-menu/AzeraSkyMenu-v4-USB.zip` contains the current native ARM CE app,
optional Media-process plugin, exact matching installer, instructions and exact
previous-version removal tools. Original `AzeraSkyMenu-USB.zip` remains unchanged.
The intermediate radio-only v4 package is preserved separately, with its exact
removal tool included in the final package.

Current plugin SHA256:
`3f754f9010f564b8d71d1089ad4a24dfca5ae22fa33404c7170754701f58d908`.
Current ZIP SHA256:
`8122e386771ef68dd5c218d87308af36c6163f3eaa0d24fa96faaccd74a20c45`.

## Implemented controls

AM/FM and satellite/USB source requests, audio on/off, mute, volume, seek and tune
call existing loaded Hyundai libraries inside HGAMedia. Source requests do not
pretend to be acknowledged changes. Seek/tune use Hyundai's actual cached band
and audio authority. Queued command return registers are not Boolean results;
the app separately checks for the existing UComH controller window.

Bluetooth Previous/Next uses the verified existing `PComh` WM_COPYDATA packet
`C9 02 52 00/01`. btNeoP retains its native connection/streaming gates. Pairing
and starting Phone music still require Hyundai's interface. The Play button
enables audio; it does not send Bluetooth play/resume. Confirmed phone connection,
Bluetooth source selection, play/pause and title/artist display remain unresolved.
The app explicitly shows unavailable status rather than fabricated music data.

OEM settings returns to an actual Sound/Clock parent when opened there; no
separate Navigation Setup route is claimed. Return restores the original screen.
Standalone launch deliberately has no vehicle controller connection.

## Evidence

`analysis/vehicle-control-capabilities.md` maps the broader firmware surface,
including status-only climate and optional camera/parking/telematics features.
Reproducible evidence covers 24 binaries and six hash-checked disassemblies.

Current app tests: 28 controller/UI cases, five standalone cases, 23 installer
cases, plus ten original Bluetooth routing/state ARM cases. Full native proof is
in `desktop-emulator/radio-bluetooth-v4-native-validation.json`: the final
bounded run passed, with boot logs and screenshots under analysis/emulator-tools.
The final native UI displayed Bluetooth controller unavailable when its buttons
were touched in this preview (no PComh owner/real phone). Its screenshot is
`desktop-emulator/azera-homebrew-v4-bluetooth-controls-screen.png`; Return visibly
restored original Radio in `analysis/emulator-tools/azera-radio-bluetooth-v4-screen.png`.
The earlier radio-only proof is `desktop-emulator/radio-v4-final-native-validation.json`.
It observed FM request, audio on/off, seek/tune, volume and mute at the actual UART,
and Return visibly restored Radio. Its original tested DLL is retained separately.

CERF's explicit simulated MCU reports radio power/source with cached AM band.
It does not acknowledge FM band selection or emulate broadcast reception, a
paired phone, Bluetooth streaming audio or the vehicle amplifier. Actual car
audio/reception/phone behavior still requires physical testing.

## Preview and follow-up

The next workbench server load selects `AzeraSkyMenu-v4` for native previews.
`test_azera_boot.py --homebrew-folder` and `build_menu_preview.py --dll` stage
the exact chosen candidate in fresh emulator RAM with matching size/CRC checks.
Original ROM, map backups and current physical installation are preserved.

The unresolved Bluetooth boundary and paired-phone trace requirements are in
`analysis/capabilities/bluetooth-homebrew-boundary.md` and `bluetooth-metadata.md`.
Do not register a replacement Media notification window or infer phone connection
from `lSystemGetBTModlStatus`; that field identifies module state only.

## PC Bluetooth and Wi-Fi follow-up

`analysis/capabilities/emulator-bluetooth-testing.md` documents the theoretical
PC bridge: Windows phone-audio backend, Parrot protocol translation and external
COM4/quart device emulation. Current CERF does not provide that bridge. A PC
adapter alone cannot exercise genuine phone pairing in this firmware, and a
replacement bridge would not validate the car's original Bluetooth module.

`analysis/capabilities/wifi-evidence.md` records generic CE wireless dialogs and
network plumbing, but no identified WLAN miniport/provider or confirmed fitted
radio. The live Comm registry subtree was not collected. USB Wi-Fi compatibility
is unvalidated and requires a matching CE 6 ARM driver.
