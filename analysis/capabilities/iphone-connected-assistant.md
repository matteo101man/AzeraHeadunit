# iPhone connection investigation

**Latest correction:** The owner confirmed a real plain-cable test with an iPhone 13 returned “USB not recognized.” References below to a hypothetical or unperformed test are superseded. The owner now prefers direct USB/custom-driver research and does not want an ESP32 or another cable. The deeper [direct USB investigation](iphone-direct-usb/README.md) identifies usbmux as a concrete software-only candidate; neither the direct link nor physical enumeration has been proved on the Azera.

October 7, 2026. Owner clarified that the phone is an iPhone 13 (Lightning), would be connected with a plain USB cable, and AUX has never been tried. The earlier multiple-choice charging/nonrecognition answer is not treated as a confirmed physical USB playback test; the later wording is hypothetical. iOS version and exact cable remain unknown. This pass inspected local original binaries, decoded data tables and checked Apple/Microsoft/device-platform documentation. No connection to the phone or car was made by the assistant; no OEM binaries, release packages, registry or USB devices were changed.

## Result

No general-purpose iPhone-to-Homebrew data link is proved. The most useful no-added-hardware experiment is to characterize the existing USB/iPod accessory connection and determine whether it advertises an app-accessible Apple External Accessory protocol. The cleanest custom architecture if it does not is an iPhone BLE companion app plus a purpose-built USB bridge, but the CE side would require engineering and physical validation.

An audio briefing through normal phone music is a separate, simpler first feature. It can deliver useful spoken weather/calendar information without proving any data transfer to the head-unit UI.

## Model-specific cable finding after owner feedback

Hyundai TSB **13-BE-009**, December 2013, supersedes 12-BE-019. Its first-page table explicitly places **2012–2013 Azera (HG), AVN/navigation** in the Hyundai black iPod cable group. The second group places the **2014 Azera** with an Apple-provided cable. Therefore advice based on the later car must not be applied to this 2013 head unit.

The bulletin notes that then-new Apple devices may require an Apple 30-pin-to-Lightning converter with the Hyundai cable. This is historical compatibility guidance, not proof of support for a current iPhone/iOS version, USB-C phone, or arbitrary adapter chain. The described incompatible-cable symptom also does not exactly diagnose the owner's charge-only observation. It establishes a concrete compatibility condition to check before treating USB failure as evidence that no phone interface is possible. [Original Hyundai bulletin hosted by NHTSA](https://static.nhtsa.gov/odi/tsbs/2013/SB-10059643-2273.pdf).

The iPhone 13 and intended plain USB cable are now identified. Actual playback behavior and compatibility with the legacy adapter chain remain untested; do not recommend buying a cable or rebuilding the head-unit driver on the assumption that an ordinary modern USB cable implements the legacy interface. Even successful iPod music would still need a separate app-protocol investigation.

## Newly checked local evidence

Run `python analysis/capabilities/phone-link-audit.py` from the workspace. It writes `phone-link-audit.json`, including original-image hashes, 146 decoded module-command records, raw hex, import inventories, ARM instruction excerpts and numbered registry evidence. It opens only local files. Known command anchors and the examined HID stub are checked before producing a report.

### Bluetooth: external module rather than a discovered CE app-data stack

`btNeoP.exe` contains the CK5050P identifier and Parrot update-file strings. `HGaPcomH.exe` references COM4; existing registry evidence ties COM4 to the OEM serial controller. The two applications import no named Windows Bluetooth socket library. The recovered Windows ROM contains no obviously named BTH/Bluetooth host-stack module in the bounded filename inventory. These are evidence of the existing architecture, not proof that every possible radio capability is absent.

Apple's Core Bluetooth supports GATT over both BLE and Classic BR/EDR. Consequently, saying that all Classic Bluetooth is inaccessible to iPhone apps would be incorrect. But the accessory must implement the relevant GATT services. None has been established on the Azera's module. Generic serial/SPP support on a related module would also not, by itself, supply the required Apple app interface. [Apple Core Bluetooth presentation](https://developer.apple.com/videos/play/wwdc2019/901/), [Apple Bluetooth developer overview](https://developer.apple.com/bluetooth/).

The older CK5050 family datasheet is only a family-level research lead; the local CK5050P string does not prove the precise board, module firmware or enabled profiles. Do not flash another Parrot firmware to add a service.

`obexsrvr.dll` is present and contains Bluetooth-related names, but that does not establish a working Bluetooth transport provider, a suitable iPhone app protocol, or a route through the OEM module. An active OBEX service is not enough to conclude that an iPhone can transfer arbitrary files to Homebrew.

### USB/iPod: a real media interface, not a discovered network socket

`LibIPOD.dll` imports WS2, but **the only two WS2 imports are `htonl` and `ntohl`**. They convert integer byte order. They do not create, connect or receive from sockets.

`lIPODRequestModeStart` at preferred VA 0x1044CC branches to 0x101DC8. That code resolves `LibComm:lCommSendData` and submits device 0xA5, function 1, payload length 0. It is an OEM source request, not a request to open an iPhone app session.

The library exposes media status and indexed title/artist/album requests. No app-session read/write export or reverse-DNS accessory protocol was identified in this bounded inspection. The underlying controller may hide functionality outside this library, so the actual phone's advertised protocols remain worth checking.

Apple requires explicit accessory support for an app communication protocol. An app can use `EAAccessoryManager` and `EAAccessory.protocolStrings` to inspect accessories available to it, then use `EASession` for a supported protocol. Music compatibility alone is insufficient. A positive protocol listing is useful evidence; an empty list can also reflect app declarations, authorization, connection state, cable compatibility or OS behavior and is not universal proof that the hardware lacks iAP. [Apple External Accessory guide](https://developer.apple.com/library/archive/featuredarticles/ExternalAccessoryPT/Introduction/Introduction.html), [protocolStrings](https://developer.apple.com/documentation/externalaccessory/eaaccessory/protocolstrings).

### USB internet sharing: wrong driver direction

The registry configures `rndisfn.dll` under USB FunctionDrivers, with Serial_Class as the default function. This describes CE acting as a USB peripheral. It does not implement an iPhone-network adapter on the CE USB-host side. Active COM3 is likewise a USB-function configuration, not a discovered spare socket at the console.

Apple's USB Personal Hotspot instructions require Apple Devices or iTunes on desktop Windows. That is not a CE6 ARM driver. No matching Apple USB-network host driver has been established in this image. Bluetooth PAN and Wi-Fi hotspot also need corresponding functioning host interfaces; the actual Wi-Fi diagnostic completed with zero active bindings and zero confirmed WLAN adapters. [Apple Personal Hotspot instructions](https://support.apple.com/en-nz/111785).

### USB HID bridge: possible engineering path, not plug-and-play

The registry registers the generic USB HID class driver, with keyboard, mouse and consumer-control clients. The extracted ROM contains `usbhid.dll`, `hidparse.dll`, `kbdhid.dll`, `MouHid.dll`, and `conshid.dll`.

However, the stock `HID_IOControl` wrapper at 0xC0641D64 calls 0xC0643420. That body is exactly:

```text
32 00 a0 e3    mov r0, #0x32
1e ff 2f e1    bx lr
```

It returns a constant without reading or writing a report. A nonzero return must not be mistaken for successful data transfer. The inspected stream interface is not a usable generic app-level HID report pipe.

The CE HID model instead has client drivers attached through `HIDDeviceAttach` with a HID function table. A vendor-specific HID bridge would likely need such a matching CE client, its exact local ABI verified first. Desktop `HidD_*` recipes should not be assumed applicable. Encoding messages as keyboard input is unsuitable as the main design because focus changes could turn data into actions in another UI. [Microsoft HIDDeviceAttach](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms897317(v=msdn.10)), [HID driver settings](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms899883(v=msdn.10)).

An ESP32-S3 is a candidate platform because its documented stack supports BLE and USB device functions, including HID and MSC. This establishes the bridge-side building blocks, not compatibility with this car. Do not buy a generic Bluetooth or Wi-Fi dongle assuming this firmware exists. A normal shared FAT file rewritten simultaneously by CE and the bridge is also not a reliable live messaging design; caching, ownership and interrupted writes must be addressed. [Espressif USB-device stack](https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32s3/api-reference/peripherals/usb_device.html), [Espressif BLE](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/ble/index.html).

## Connection options ranked for this iPhone

| Option | Present status | Useful next evidence |
|---|---|---|
| Factory audio + iPhone briefing | Existing supported-media architecture; briefing not built/tested | Play a spoken briefing over the factory Phone music source; verify phone audio route |
| USB/iPod app protocol | iPhone 13 with proposed plain USB cable; actual USB playback unverified; no reusable app session found locally | Identify phone/cable against the 2012–2013 Hyundai requirement before testing app-visible protocols |
| Factory Classic GATT / Apple app protocol | No compatible service established | Actual service/capability inventory; do not equate pairing or audio with app data |
| BLE-to-USB bridge | Plausible custom architecture | Exact CE client ABI and one isolated USB request/reply, then BLE pairing |
| iPhone USB hotspot direct to CE | No matching host driver established | A genuine CE ARM host implementation, not the existing RNDIS-function entries |
| AVRCP/iPod media metadata as a briefing display | Constrained experiment, not general data link | Actual changing titles from the iPhone's playing media; BT metadata remains unresolved |

For a real spoken-news/briefing player, title metadata might label the current segment and next/previous could navigate segments. That uses legitimate media semantics. It would own the phone's Now Playing session and would not be a transparent channel alongside Spotify or Apple Music. No implementation should pretend track metadata supplies acknowledged arbitrary JSON or reliable command delivery.

## Concrete first physical check

First identify the owner's iPhone model/iOS and cable/adapter, accounting for the bulletin above. If a compatible existing connection is available, use the ordinary factory interface with the car parked. Compare Bluetooth-only playback with USB/iPod playback, noting whether the car recognizes a source, plays sound, displays changing titles for two known tracks, and responds to next/previous. The latest owner clarification does not establish that this test has actually been performed. A first observed result would therefore be new evidence. Charging alone does not prove a working data cable or supported accessory mode.

If USB media works, the next software probe is a small **read-only iPhone accessory inventory**. It should enumerate app-visible accessories and supported protocol strings, without opening sessions or transmitting arbitrary commands. This needs a native signed iOS app on a real phone; no compiled iPhone diagnostic has been produced on this Windows host. A positive supported protocol would then need corresponding CE/controller tracing before use.

If there is no usable built-in app channel, the custom architecture is:

```text
iPhone companion app -- BLE GATT --> USB bridge -- verified CE driver --> Homebrew
                    <--          <--                            <--
```

The first target is a versioned hello/request/reply with a sequence number, bounded message length and explicit disconnect status. Only after that works should weather/calendar/destination records and intentional home-automation requests be added. An iPhone companion needs explicit calendar/location permissions where applicable; locked-phone/background behavior must be tested separately from foreground success. Existing factory Bluetooth could continue carrying audio, with coexistence measured rather than assumed.

An iPhone Shortcut triggered by connecting to the car could fetch and speak a briefing sooner; Apple's documentation supports Bluetooth automation triggers. That is an audio feature and does not put structured data on the CE display. [Apple Shortcuts automation guide](https://support.apple.com/guide/shortcuts/add-automations-apdfbdbd7123/ios).

## Additional correction from the audit

The original module-command table has a separate id 0x17 for `*PLPD=?`, followed by 0x18 for `*PPDE=` and 0x19 for `*PSBD=`. The older phone-management report grouped the first incorrectly and shifted the latter two. That table is now corrected against the raw bytes. No runtime implementation was changed and no command was issued.
