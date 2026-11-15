# Hosyond ESP32-S3 N16R8 purchase and bring-up check

Board listing: https://www.amazon.com/dp/B0F5QCK6X5 (three-pack).
The seller specifies an ESP32-S3, 16 MB flash, 8 MB PSRAM, and separate
native-USB and USB-to-UART USB-C connections. This is a software compatibility
assessment of that specification, not certification of the delivered boards.
No physical board has been flashed or tested in the car.

## Configuration

The named N16R8 targets intentionally retain the existing **8 MB flash layout**
and **disabled PSRAM**. A 16 MB flash chip can hold this image; the remaining
flash and the 8 MB PSRAM are unused. No feature currently requires them.
These targets inherit the existing ESP-IDF configuration rather than enabling
Arduino USB settings or changing the wire protocol, partitions, or NVS.

Source review found:

- TinyUSB uses the ESP32-S3 internal USB PHY (`external_phy=false`). The board's
  native USB connector must route to GPIO19 (D-) and GPIO20 (D+).
- The pairing button uses GPIO0 (BOOT), with an internal pull-up.
- The UART console remains the place to read the pairing PIN (115200 baud).
- Application code does not use the PSRAM-reserved GPIO35/36/37 or require
  the board's RGB LED pin. Wi-Fi and BLE use the chip's radio.
- The network image includes the same bridge source and keeps its existing
  factory partition at 0x10000, length 0x200000, within the first 8 MB.

Manufacturer reference for the S3 DevKit family, native USB and reserved pins:
https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html
The Hosyond listing is not a complete schematic; actual routing and component
quality still require inspection and testing on receipt.

## Build (PowerShell, from repository root)

```powershell
Push-Location phone-bridge/firmware
& ../.venv/Scripts/python.exe -m platformio run -e azera_bridge_n16r8 -e azera_bridge_wifi_n16r8
Pop-Location
Push-Location phone-bridge/network/firmware
& ../../.venv/Scripts/python.exe -m platformio run -e azera_network_n16r8
Pop-Location
```

Choose one image to flash: the base phone bridge, the bridge with Wi-Fi control,
or the network lab image (which includes the bridge and Wi-Fi control).
They are alternatives, not three images to install simultaneously.

## Local verification, 2026-11-15

All three targets compiled and linked successfully with the pinned
espressif32 6.10.0 toolchain. PlatformIO reported:

| Target | Static RAM used | Application size / partition |
| --- | ---: | ---: |
| azera_bridge_n16r8 | 28,868 bytes | 556,132 / 1,048,576 bytes |
| azera_bridge_wifi_n16r8 | 46,436 bytes | 960,516 / 1,048,576 bytes |
| azera_network_n16r8 | 59,892 bytes | 994,848 / 2,097,152 bytes |

Generated SDK configurations confirm ESP32-S3, DIO flash at 80 MHz,
8 MB flash addressing, and PSRAM disabled. The flash/RAM figures are build-time
measurements; they do not measure runtime heap, RF performance, or USB timing.
Build logs are `firmware/n16r8-build.log` and
`network/firmware/n16r8-build.log` (local generated files).

## Physical acceptance still required

1. Inspect module markings for ESP32-S3 / N16R8 and identify native USB vs UART.
2. Connect only the UART port to the PC initially; use esptool `chip_id` and
   `flash_id` to confirm the chip and actual flash capacity before flashing.
3. Flash the chosen N16R8 target to the confirmed UART port and check normal
   startup logs; hold BOOT and tap RESET if download mode needs manual entry.
4. Use a USB-A to USB-C **data cable** on the native USB port; verify AZBR
   enumeration with the existing USB probe on a PC before testing CE.
5. Check BLE pairing and a matching phone round trip, then Wi-Fi scan/join and
   network traffic for the chosen image. Test the CE link directly first,
   then through the powered hub. Record disconnect/reconnect behavior.

The ESP32 remains a programmable prototype requiring our CE driver and app;
this assessment does not establish stock-headunit Wi-Fi, physical hub support,
real CarPlay/Android Auto, or production readiness.
