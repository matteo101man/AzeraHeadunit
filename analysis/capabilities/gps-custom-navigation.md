# GPS, satellite radio, and an alternative navigation display

## Conclusion

A custom screen could, in principle, display the vehicle's existing GPS position and use it for a different map/navigation interface. The firmware contains a real GPS receiver path and an existing position/navigation stack. We have not yet recovered a verified, non-disruptive position subscription that the homebrew Media plugin can consume. This is feasible development work, rather than a feature already enabled by the current build.

GPS supplies position/time, not satellite imagery, roads, route calculations, or an Internet connection. An alternative map screen needs map data and a renderer; turn-by-turn directions additionally need a routing engine and road graph. Satellite imagery needs its own imagery dataset or a network source. Offline map/navigation is conceptually possible once suitable data and software are available, subject to this older Windows CE device's storage, CPU and API constraints. No specific modern navigation application has been validated on it.

GPS and XM satellite radio are separate firmware subsystems. Existing XM control and metadata evidence does not provide GPS coordinates, Internet access, or general access to satellites.

## Local evidence and boundaries

| Evidence | What it establishes | What it does not establish |
|---|---|---|
| `analysis/platform-registry-readable.txt`, BuiltIn GPS and Active28: `Dll=gps.dll`, `Prefix=GPS`, `Index=1`, active `GPS1:` | Installed/active OEM GPS stream driver in the collected vehicle registry | A normal serial NMEA feed or public coordinate API |
| Extracted `analysis/firmware/os-extracted/fs/Windows/gps.dll` exports `GPS_Init`, `GPS_Deinit`, `GPS_Open`, `GPS_Close`, `GPS_IOControl`, `GPS_PowerUp`, `GPS_PowerDown` | OEM driver lifecycle and IOCTL boundary | Microsoft's high-level `GPSGetPosition` API; no such export in this driver |
| `GPS_IOControl` preferred VA `0xC07E1EBC` has distinct branches including code `0x220C50`; that branch copies `0x34C` bytes from driver state | There is a structured proprietary device-control path worth decoding | A proved latitude/longitude structure, units, freshness, fix validity, or safe second-reader behavior; those remain undecoded |
| DrFish strings at file offsets `0x8E618` (`GPS1:`), `0x915E0` (`COM2:`), `0x91A00` (`navGetFix` failure), and `0x90B64` (`127.0.0.1`) | OEM GPS/DR processing, a serial path, a fix operation, and local networking are present | Exported functions callable from another process or a verified socket contract |
| DrFish imports `WS2` socket/connect/send/recv; HMA2Navi imports socket/bind/sendto/recvfrom | Existing local network IPC candidates exist | A decoded endpoint/port, subscription message, packet layout, or permission for multiple clients |
| HMA2Navi strings contain `Position`, `GPS Speed : %.1f km/h`, `GPS FIX : None/3D FIX/2D FIX`, `Current Position`, and `SHOT_GPS_DR` | Original navigation can display positioning and fix state | Those values are already available through Media/LibSystem getters |
| HMA2Navi GSAT/HBM messages, including `data_type` validation at preferred VA `0x1F1458`; WS2 bind thunk `0x1F49B0` and socket thunk `0x1F49D0` | A concrete navigation protocol/parser surface to investigate | That every GSAT message is a raw GPS position packet; GSAT includes other navigation state |
| `analysis/vehicle-control-capabilities.md` records missing `NA_LE.haftlt`, original `0x12648` returning `-1015` in NAV initialization | Full map startup remains blocked in current emulator evidence | A failure of the real vehicle GPS receiver or proof maps cannot be replaced |

Neither DrFish nor HMA2Navi exports a ready high-level position function in the supplied PE files. An internal `navGetFix` string is useful tracing evidence, not a DLL API the homebrew can safely call.

## Concrete next investigation

The preferred route is a read-only consumer of the existing GPS/DR fix stream: decode the DrFish-to-navigation socket/GSAT exchange, identify latitude/longitude, speed/heading, fix validity and timestamp, then verify stale/no-fix behavior and whether another consumer can coexist. A fallback is the OEM GPS1 IOCTL contract if its structure and multiple-reader behavior can be demonstrated. Opening COM2 directly and taking over receiver initialization is not established as a compatible integration.

Only after a reliable position feed is verified would a small coordinate/fix screen be a grounded first implementation. A map marker is the next separate layer; route planning, voice guidance, traffic and satellite imagery each require additional data/interfaces. Existing NAV or sensor-process pointers must not be treated as cross-process callable APIs.

Emulator fixtures can test drawing, packet parsing, motion, stale fixes and no-fix states. Genuine satellite reception requires the real receiver/hardware path or a separately implemented GPS backend. The current native radio proof does not validate GPS position or full navigation.

## Primary external references

- [GPS.gov: GPS](https://www.gps.gov/gps): receivers compute three-dimensional position and time from one-way satellite signals. This supports the distinction between positioning and the map/software built around it.
- [GPS.gov: FAQ](https://www.gps.gov/faq): satellites are one-way reference beacons; map/address/route issues are handled by map-data providers.
- [SiriusXM: radio types](https://listenercare.siriusxm.com/prweb/autoredirect/app/ExternalKM/help/SupportCenter/article/KC-2213/What-is-the-difference-between-Sirius%2C-XM%2C-and-SiriusXM-radios): Sirius/XM/SiriusXM identify radio platforms. This is separate from the collected OEM GPS/DR subsystem.

No navigation implementation, vehicle receiver reconfiguration, or emulator device changes were made for this research.
