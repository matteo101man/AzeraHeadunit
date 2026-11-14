# Homebrew v5: Wi-Fi diagnostic and USB results

Current package: `usb-sky-menu/AzeraSkyMenu-v5-USB.zip`.
ZIP SHA256: `bd56b75d797355d28800b83dca3ed1b64d65f01fff84f96cd9a0f4a0ce5633a9`.
Plugin SHA256: `8c12fa774bf874af77a5ae4e8ec5a6c7cd4c83a74d42e24d061d478978117aed`.
Helper SHA256: `7f4a6d5663aa71082fd1b04d55b4c751b6a7642b2bd9f1c5c737f43dddd35f0a`.

Unzip the two package folders at USB root. Keep AzeraSkyMenu-v5 on DiskB.
Upgrade on CE desktop using matching old remover (NO then YES), then v5 installer
(YES). No updater/flash. Old packages are preserved byte-for-byte, with exact v4
remover now included. The app opens the helper from its Wi-Fi check button.
Alternatively run AzeraWifiCheck.exe directly on CE desktop with no plugin install.

The helper saves UTF-16LE reports to fresh
`\DiskB\Azera-wifi-results\RunXXXXXXXX\report.txt`, never overwriting runs.
It enumerates live NDIS bindings and limited allowlisted Comm/Drivers Active
registry evidence, identifies WLAN through wireless physical-medium/802.11 OIDs,
queries current SSID/RSSI, requests one active scan per confirmed WLAN adapter,
waits seven seconds after an accepted request, then reads the cached network list.
Driver scan acceptance does not prove completion or freshness. Unsupported,
malformed and incomplete cases are logged. No network join, credentials,
disconnect, registry writes, driver installation or port ownership changes.
The separate helper cannot block the Media UI during the scan wait.
USB missing/create/write/flush failures show failure; saved only after successful
flush/close. No physical USB connected or car/WLAN testing performed here.

Validation: 31 controller/UI ARM cases (including three new launch outcomes),
5 standalone, 23 installer, 14 Wi-Fi helper, plus original ndisuio ARM query ABI.
Original CE ROM native preview loads final v5 plugin, shows Wi-Fi missing-helper
because disposable emulator has no DiskB/helper, and confirms six original OEM
radio/sound command paths. Scheduled native mute touch was not observed in this
run; its identical callback/command passes v5 ARM fixtures and v4 native evidence.
See `desktop-emulator/radio-wifi-v5-native-validation.json` and `usb-sky-menu/v5-*validation.json`.

GPS: custom position display/map/navigation is feasible in principle, but no
verified shared position subscription implemented. Need decode DrFish/HMA2Navi
IPC without competing for COM2/GPS1. GPS is one-way position/time reception;
XM radio separate, neither provides general satellite internet. Map rendering,
map data and routing required separately. See
`analysis/capabilities/gps-custom-navigation.md`.
