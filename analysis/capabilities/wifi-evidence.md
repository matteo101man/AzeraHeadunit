# Wi-Fi evidence in the original head-unit firmware

Reviewed October 6, 2026. Read-only original application, ROM-module, registry and CE configuration inspection. The computer's network hardware/configuration was not used as evidence of anything in the vehicle.

## Answer

The head unit's Windows CE image includes generic networking and Wi-Fi configuration UI/plumbing. A fitted Wi-Fi radio, a loaded WLAN adapter driver, an SSID scan, and a working Wi-Fi connection are **not confirmed** by the supplied firmware evidence. Generic wireless dialogs are real OS components, but they do not make the unit Wi-Fi-capable by themselves.

No compatible USB Wi-Fi adapter path has been validated. Such an extension would require a matching Windows CE 6 ARM driver for the actual adapter and its USB hardware, plus integration with the unit's network stack. Do not recommend a dongle purchase or promise plug-and-play from USB-host support alone.

| Layer | Local evidence | Interpretation |
|---|---|---|
| TCP/IP/socket/DHCP | Original NDIS/AFD/WS2/TCP/IP/DHCP modules and registry | Generic CE networking is present. |
| Wireless configuration UI | `netui.dll` has wireless/SSID/WEP dialogs and WZC API strings; `connmc.exe` references WZC library | OS UI knows how to configure wireless when a supporting provider/adapter exists. |
| WLAN provider/service/miniport | No identified WLAN miniport or `wzcsapi.dll` module in supplied module/file inventory | Required functioning wireless path not established. |
| Physical WLAN adapter | No collected active WLAN driver or recognizable Wi-Fi adapter configuration | Radio hardware remains unconfirmed. |
| SDIO | Generic SDBus + SD memory support; SDIO client-class strings | A bus implementation, not proof of a Wi-Fi chip. |
| USB RNDIS | `rndisfn.dll` and USB FunctionDrivers/RNDIS configuration | USB networking function support; not Wi-Fi or a USB-host Wi-Fi driver. |
| Application Wi-Fi UI | Original system configuration starts AV/NAV/BT/voice/XM processes; no app-specific Wi-Fi settings identified | No owner-facing Wi-Fi implementation established. |

## Positive networking evidence

`analysis/firmware/rom-module-list.txt` lists `netmui.dll`, `ethman.dll`, `ppp.dll`, `asyncmac.dll`, `iphlpapi.dll`, `ws2.dll`, `afd.dll`, `ndis.dll`, `netui.dll`, `ndisuio.dll`, `ndispwr.dll`, `dhcp.dll`, `tcpstk.dll`, `dhcpsrv.dll`, `rndisfn.dll`, `sdbus.dll`, and `sdmemory.dll`. These establish generic CE networking, USB network-function and SD-bus components in the original ROM.

Physical `analysis/platform-registry-readable.txt` anchors:

* Lines 41–46: `HKLM/Drivers/BuiltIn/NDIS`, DLL `NDIS.Dll`, prefix `NDS`, index 0.
* Lines 55–64: NDISUIO (`ndisuio.dll`, `UIO`) and NdisPower (`NDISPWR.dll`, `NPW`).
* Lines 65 onward: Ethman (`ethman.dll`), AFD and Ws2Serv, followed by SDBusDriver (`SDBus.dll`, `SDC`).
* Lines 591/603/627/631/652: active NdisPower, NDISUIO, TCPIP TCP/IP devices and NDIS (`NDS0:`). These are generic driver/framework entries, not adapter enumeration or proof of usable external networking.

Both physically copied and ROM-extracted `Windows/ceconfig.h` define `CE_MODULES_NDIS`, `NDISUIO`, `NDISPWR`, `NETUI`, `DHCP`, `DHCPSRV`, `ETHMAN` and `RNDISFN`. Line 540 defines `CPLMAIN_NETWORK`. The later `// SYSGEN_*` section names NDIS/TCPIP/SDBUS/SD_MEMORY/USBFN_ETHERNET; these are comments in a generated configuration report, not directives to change.

`DrFish.exe` imports `WS2.dll` functions including socket/connect/send/recv/select/inet_addr. Socket APIs can serve local IPC or a network link; they do not prove Wi-Fi or an internet connection. Bluetooth/TMU/cellular presence likewise does not establish a WLAN radio.

## Actual wireless UI strings

All 268 entries in `analysis/firmware/os-extracted/fs/Windows` were surveyed using ASCII and UTF-16LE strings for Wi-Fi/WLAN/WZC/SSID/wireless/802.11 and selected recognizable adapter-family terms. Positive wireless-related files were the generic OS UI components:

| Original ROM-extracted file | File offset | String |
|---|---|---|
| `netui.dll` | `0x18D0` | `wzcsapi.dll` |
| `netui.dll` | `0x17A8` | `WZCQueryInterfaceEx` |
| `netui.dll` | `0x17D0` | `WZCSetInterfaceEx` |
| `netui.dll` | `0x17F4` | `WZCRefreshInterfaceEx` |
| `netui.dll` | `0x1600` | `WzcEventLoggingQueue` |
| `netui.dll` | `0x334EE` | `Wireless Network Properties` |
| `netui.dll` | `0x3353E` | `Network &name (SSID):` |
| `netui.dll` | `0x33996` | `Wireless network key (WEP)` |
| `netui.dll` | `0x33D96` | `Advanced Wireless Settings` |
| `netui.dll` | `0x33DE2` | `Use Windows to configure my wireless settings` |
| `connmc.exe` | `0xC80` | `wzcsapi.dll` |
| `netmui.dll` | `0xB78` | A combined localized string containing Cisco 802.11 miniport and Microsoft null Ethernet Miniport Driver |

The Cisco name is a generic localized description in `netmui`; no matching fitted Cisco device or active Cisco miniport was found. A WZC library filename referenced by UI is not proof that its implementation is installed/loaded: no `wzcsapi.dll` or identified WLAN-service/miniport module was found in the supplied extracted file/module list.

The reconstructed ROM PE containers did not expose useful ordinary PE import/export tables for these modules in this inspection. Therefore these are **string references**, not claimed resolved imports or proven successful calls. No wireless UI was opened, no adapter scan was run, and no network connection was attempted.

## RNDIS and SDIO are separate clues

Collected registry line 849 sets `HKLM/Drivers/USB/FunctionDrivers/DefaultClientDriver = Serial_Class`. Lines 850–857 configure RNDIS with `rndisfn.dll` and prototype generic manufacturer/product strings. The active COM3 device belongs to USB `Serial_Class`. The presence of USB *function* networking does not establish a usable PC cable link or USB-*host* WLAN support; its current default is serial rather than RNDIS.

`AVNSysInit.exe` contains `rndisfn.dll` at ROM-container file offset `0x147C`; this is another USB-function-networking reference, not a Wi-Fi setup path.

Original `sdbus.dll` strings at `0x3B0` and `0x480` name `WakeOnSDIOInterrupts` and `\\Drivers\\SDCARD\\ClientDrivers\\Class\\SDIO_Class`. SDIO is a peripheral bus that can host multiple device types. Existing `moviDisk.dll` strings `SDIO_InitDMA` occur in storage/transfer code and do not identify a Wi-Fi adapter.

## Registry coverage and absence limits

The physical collector's `usb-collector/source/collector.c` explicitly enumerates only HKLM `Drivers`, `Init`, and `System/StorageManager`. It **did not enumerate the live HKLM Comm subtree**, so absence of a Comm adapter record in `platform-registry-readable.txt` is not a complete live-network inventory.

To tighten that limitation, both supplied physical and ROM-extracted `boot.hv`, `default.hv`, and `user.hv` were searched for ASCII/UTF-16 Wi-Fi/WLAN/WZC/SSID/wireless/802.11 and selected adapter terms. None matched. The physical and extracted hive pairs have identical SHA256 values:

* boot: `e138aa6d3cc9b521a83caf10f68a4001238a082ba12a0d660d6567af39ab1271`
* default: `fa0fa372f28d6a35bcc02b439e8b5c355f1fbe8ba182bb59d30c8d75097b038e`
* user: `a4a68f772a368471eb19ba3c1b9ff2d11b018e4a1f8edadcd7358e7a872ca076`

The hives contain generic NDIS/RndisFn configuration strings, including default-hive `RndisFn1`/`ImagePathrndisfn.dll` near offsets `0x214D8/0x214FE`. These raw-string scans are not a complete semantic hive parse and cannot exclude proprietary identifiers, non-readable records or hardware without a supplied driver. They provide no positive WLAN hardware evidence.

## Useful next evidence

The next narrow, read-only physical probe would enumerate actual network adapters and their NDIS bindings/capabilities, and collect HKLM Comm plus any SD-card/USB client adapter registration. Distinguish loopback/USB/RNDIS from 802.11 interfaces; a generic Network Connections dialog without an adapter is insufficient. Record driver names and module availability before considering an external adapter. No additional probe or install was performed as part of this review.
