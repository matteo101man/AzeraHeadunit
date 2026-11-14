# CarPlay feasibility on the original Azera CE headunit

October 6, 2026. No CarPlay receiver or usable external network link has been demonstrated. The current Homebrew remains a native CE app, not an Android runtime.

## What the networking finding means

The owner's actual car Wi-Fi report contains configured networking components and active NDIS/NDISUIO infrastructure, but its binding query found zero active network adapters and zero confirmed WLAN adapters. RNDIS, USB function, Ethernet and virtual networking registry entries are software configuration; they do not establish an accessible physical port, matching external device, working driver or internet route.

With a demonstrated compatible interface, sockets could carry telemetry, downloaded map/weather data or communication with a separate computer. Those features require their own app protocols. Bluetooth audio/phone support has not established a general data socket.

## CarPlay requirements and possible approaches

Apple describes wired CarPlay's USB role switch/NCM/iAP2 communication and wireless CarPlay's Bluetooth discovery plus Wi-Fi media transport. The existing OEM iPod/music connection is not evidence that this receiver stack is installed. Apple's receiver-system specifications and components are part of MFi, distinct from the public iPhone CarPlay app framework. [Apple wireless system presentation](https://developer.apple.com/videos/play/wwdc2017/717/), [Apple MFi technologies](https://mfi.apple.com/en/how-it-works).

| Approach | Potential role | Evidence needed on this Azera |
|---|---|---|
| CE-compatible USB CarPlay dongle plus native client | Dongle handles phone-facing CarPlay/wireless functions; CE client presents media and forwards input | Exact native ARM CE client, dongle protocol/driver, main-processor USB access, supported video decoder, working audio and microphone routing |
| External CarPlay computer plus headunit display/input client | External hardware handles phone connection; CE forwards controls and displays incoming video | Verified data link, sustained low-latency video decoding/display, touch forwarding and compatible audio/call routing |
| Add network adapter for Homebrew data | Networked companion apps and data transfer | Exact CE6 ARM driver or proven compatible built-in USB networking path; successful enumeration/binding/IP communication |

The third option alone does not implement CarPlay. A generic USB Wi-Fi adapter or connecting an iPhone to the existing USB socket cannot be assumed to satisfy the first two.

Carlinkit's older official FAQ explicitly lists WinCE6 under conditions involving video decoding and USB connection to the main processor. This is a useful vendor lead, but it does not identify or validate this Hyundai platform. The currently listed AutoKit app/products use Android4.4+ and an APK; that APK is not a CE app. The FAQ's cached search text was available; a direct fetch returned403. No installer, dongle firmware or third-party CE package was downloaded or executed. [Vendor FAQ](https://www.carlinkit.com/products_support/9240178.html), [current AutoKit software](https://www.carlinkit.com/autokit.html), [current ACA Pro compatibility](https://www.autokit.com/en/products/38).

## Useful next evidence

First establish whether a vendor can supply a genuine compatible CE6 ARM client and precise supported USB/video requirements. Independently trace the headunit's USB host path and codec/display capabilities using existing files and read-only diagnostics. This can determine whether a dongle integration is plausible before any purchase. Hardware adapter enumeration and actual media performance then require an attached exact device and an in-car test. No claim of Wi-Fi absence in all hardware revisions, guaranteed CarPlay compatibility, or working direct phone connection follows from the current report.
