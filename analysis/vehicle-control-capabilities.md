# Vehicle and head-unit access from the supplied firmware

Evidence review: October 6, 2026. Scope: the owner's US HG Azera application backup, physically collected registry/driver files, extracted original Windows CE ROM, and recorded native-emulator experiments. This inventories interfaces visible in the supplied files; it does not claim every platform feature is fitted, fully decoded, or tested in the car.

## Practical result

The strongest integration targets are radio, audio/amp settings, source selection, media playback, display and clock. The firmware also receives vehicle and climate state through its MCU interface. Optional surround-camera, parking-guidance, hybrid and regional broadcast libraries exist. Their presence does not establish that this Azera has those devices. Arbitrary ECU control, steering/brake/throttle control, door locking, lighting actuation and HVAC temperature/fan control are not established.

| Area | Supplied software capability | Integration status / priority |
|---|---|---|
| AM/FM radio | Band, tune, seek, scan, presets, HD/RDS status | Highest priority; export wrappers and command bytes decoded. Physical RF/audio result needs car test. |
| Audio/amp | Audio on/off, mute, volume, EQ/tone, balance/fader, ASL, surround/PowerBass | Highest priority; OEM exports in Media process. Gate amp-dependent options using status. |
| XM satellite | Source, channels/categories, presets, seek/scan, metadata/signal | Source-request ABI decoded; reception/subscription not tested here. |
| USB/CD/iPod/AUX | Source requests, playback, browsing/metadata | Good next targets; connection/disc state must come from OEM status. |
| Display/clock | Brightness/dimmer/LCD, rear-view routing; GPS/manual clock/format | OEM Radio/Sound/Clock screens observed in emulator; actual edited hour does not retain there. |
| Bluetooth/phone/voice | Pairing/calls/phonebook, AVRCP handling, recognition/TTS | Homebrew previous/next IPC decoded and ARM-tested; music source/play/pause, paired connection and song metadata remain unresolved. |
| GPS/navigation | GPS device, sensor/nav processes, maps/routes/POI | Missing lookup prevents full NAV startup; current -1015 initialization error. |
| Vehicle/CAN/MCU state | Ignition/power, illumination, drive/rear-view state, module diagnostics | Read/status and selected MCU events identified; arbitrary/raw CAN control not established. |
| Climate | Temperatures, blower/mode indicators, display/monitor state | Status/display only in inspected API; no proven HVAC actuator setters. |
| Cameras/PGS/AVM | Rear view; optional AVM views/guides/calibration and PGS options | APIs exist; fitted hardware/parameters require confirmation. |
| Telematics/HEV/regional extras | TMU services/status/eco; hybrid mileage/SOC; DMB/TDMB | Hardware/service/market conditional; no active cellular/hybrid claim. |

## Evidence and address convention

An API name proves an interface exists. A physically collected active-driver entry proves CE loaded its driver, not peripheral success. An emulator observation proves original ARM software processed emulated input/rendered a screen. None replaces physical tuner reception, car-speaker audio or measured bus/accessory operation.

Addresses below are original preferred VAs. Most AV DLLs have image base `0x00100000`; inventory RVA `0x11C0` means VA `0x001011C0`. Runtime relocation is expected: resolve loaded exports and use the already initialized OEM process. A separate process can create disconnected library state. Original DLL exports frequently bind global objects, and their getters read cached MCU status.

Primary evidence: `analysis/pe-inventory.json`, `platform-pe.json`, `platform-registry-readable.txt`, named disassemblies and per-binary `.strings.json`. New reproducible script `analysis/capabilities/collect_evidence.py` writes `api-evidence.json` (24 application binaries, hashes/imports/exports/string offsets) and six annotated disassemblies in that directory. It checks original hashes before disassembling. Literal pools can decode as instructions; isolated lines are not automatically reachable code.

## Native control path

`My Device/DiskA/application/systemCfg.xml` identifies project `HG`, region `USA`, and starts Media, NAV, Bluetooth controller, VoiceHandler, DrFish, CDPCore and XMDataHandler. `UComH_New.exe` is the native launcher/controller and references `MIM1:`. The physical registry configures `omap2430_micommgr_cdp.dll` as `MIM1:` and `MIM2:`, sharing UART base `0x4806A000`, IRQ 72. This is an application-to-MCU bridge; it does not establish direct access to every vehicle ECU.

`LibComm:lCommSendData` at `0x101B84` queues through internal `0x101790`; `lCommSendDataDirect` at `0x101BB0` calls `0x101008`. At `0x101078–0x1010A0`, the direct path builds `[device, payload_length+1, function, payload...]`; `0x1010A8–0x1010D0` submits it with `WM_COPYDATA` (`0x4A`). The four arguments are device, function, payload length and payload pointer. The queued path handles synchronization/worker delivery. Submission/return is not MCU acknowledgment or measured hardware success; prefer high-level OEM wrappers.

The PE export names/addresses above were independently rechecked during integration. Queued implementation `0x101790` exits at `0x10185C` without assigning an intentional BOOL success result; its incidental returned `r0` is not a reliable success flag. The direct implementation explicitly returns 0/1 according to target-handle presence, but even its 1 means submission, not tuner/audio hardware acknowledgment. Native wire-packet observation and returned MCU state are the meaningful validation.

CERF's opt-in MCU preview supplies selected response/input packets through virtual UART. It does not prove real RF lock, radio audio, CAN accessory operation or every controller response.

## Radio and satellite

Owner context records factory FM/AM, HD Radio/XM and integrated CD. `LibRadio.dll` imports communication, sound arbitration and backup functions. `lRadioInit` at `0x101000` is a no-op, not initialization of the whole stack. Wrappers bind their own object at preferred `0x10708C`.

| Operation | Export VA → implementation | Inspected request |
|---|---|---|
| Radio source | `lRadioRequestModeStart` `0x101020` → `0x101804` | device `0x8F`, function 1, no payload |
| Band | `lRadioSetBand` `0x101198` → `0x1024E0` | Accepts AM `0x71`, FM variants `0x81/0x82`; retain OEM rules. |
| Tune up/down | `0x1011A8/0x1011B4` → `0x102E98/0x102EE4` | Cached band device, functions `0x24/0x25`, one zero byte |
| Seek up/down | `0x1011C0/0x1011CC` → `0x102F30/0x102F5C` | Cached band device, functions `0x27/0x28`, no payload |
| Preset up/down | `0x1011D8/0x1011E4` → `0x102F88/0x102FB4` | Cached band device, functions `0x22/0x23`, no payload |
| Preset store/read | `lRadioPresetWrite/Read` `0x1011F0/0x101200` | Parameterized; decode index/range before exposing store. |
| Scan/preset scan/BSM | `0x10127C/0x101288/0x101228` | Implementations present; status/ack behavior needs tests. |

HD subchannel selection, HD module/acquisition/channel status, title/artist/album/genre/comment/SIS and RDS PS/RT/PTY/traffic/list APIs exist. Some are regional/conditional; their inclusion does not establish USA availability of every RDS feature.

`LibXM`, `XMDataHandler.exe` and `XMDataViewer.exe` expose channels/categories/presets/direct-channel/seek/scan, signal, Radio ID, diagnostic and artist/title data. `lXMRequestModeStart` `0x10107C` is a no-argument wrapper → `0x102268`, sending function 1/no payload using cached device at object+`0x50`. `lXMModeStart` `0x101020` takes an argument and is a different function. Actual satellite reception/subscription/data services remain untested here.

## Audio/amp/DSP

`LibSound` provides authority arbitration (`lSoundSetSoundAuthority` `0x101004`), response parsing (`0x101048`), volume/mute, tone/EQ, balance/fader, ASL, surround, PowerBass and beeps. Key exports: AudioOn `0x10124C`, AudioOff `0x10125C`, mute toggle `0x10127C`, direct volume `0x1012FC`, volume up/down `0x10130C/0x10131C`, EQ/direct EQ `0x10119C/0x1011AC`, fader/balance `0x101158/0x101168`. `ISoundGetAmpType` `0x1013D8` and surround-exists/status getters permit option gating.

Physical registry configures active `WAV1:` using `saf7730wav.dll` and `DSP1:` using `dsp_bridge.dll`. The latter is an ARM/DSP bridge, not automatically a decoded tuner DSP or amplifier interface. Decoder libraries (`LibMMCodec`, `xcoder`) and native wave/voice paths are separate from externally tuned radio audio. Owner photographs recorded Dimension branding and amp version `V1.31.06 (05.24)`.

`desktop-emulator/native-selection-sound-validation.json` establishes original CE `PlaySoundW` submissions and PC WinMM mirroring of short Homebrew WAV effects. It does not establish broadcast audio in CERF or car-speaker playback. Original Sound rendering has separate evidence in `original-sound-validation.json`.

## Media sources

* **USB:** `LibUSB` exposes files/folders, play/pause/stop/next/prev/FF/rewind, repeat/random/scan, positions/metadata and codec calls. `lUSBRequestModeStart` `0x106E20` is a no-argument wrapper → `0x10D824`; if object+`0x30` has a notification handle it calls internal `0x10BBE8` with event 9, otherwise sends device `0xAD`, function 1, one zero byte. It returns zero unconditionally, so zero is not a failed BOOL. Read readiness/playback separately.
* **CD:** `LibCDP`/`CDPCore` expose loaded-disc status, audio/data-CD initialization, tracks/folders, play/pause/resume/seek, rotation and eject (`lCDPEjectCD` `0x107950`). Active `omap2430_atapicd.dll`/`DSK3:` and `CD Disk` corroborate the device interface. Eject/rotation control physical mechanisms.
* **iPod:** `LibIPOD` contains connect/name/track/position, play/next/prev/FF/rewind, categories/search/shuffle/repeat and source requests. This is legacy iPod integration, not CarPlay evidence.
* **AUX:** `LibAUX` exposes mode request/start/end, connection/status and sound/video authority, importing `lSetAuxSignalStatus`. Cabling/connection are physical conditions.

Source APIs belong to Media's OEM controller ecosystem. Homebrew can request a source without showing its stock page, but must respect phone/NAV/rear-view priorities and wait for returned status.

## Bluetooth/phone/voice

The follow-up implementation traced Media's `PComh` IPC envelope and Bluetooth's
original previous/next handlers. Homebrew now sends `C9 02 52 00/01`; the original
Bluetooth app retains its connection/streaming gates. Ten original ARM dispatcher
and state cases passed. This is request routing, not physical phone playback.
Pairing and starting Phone music still use Hyundai's interface. Connection status,
source selection, play/pause and now-playing title/artist are not implemented.
See `analysis/capabilities/bluetooth-homebrew-boundary.md`,
`bluetooth-metadata.md` and `usb-sky-menu/v4-bluetooth-arm-validation.json`.

`systemCfg.xml` starts `HGaPcomH.exe`, whose strings identify `COM4:`; the physical registry has active COM4 backed by `quart.dll`. `btNeoP.exe` contains pairing/connect/delete-phone/call/dial UI and error handling, `Start AVRCP Service`, AVRCP errors and phonebook/recent-call integration via `BTDB`. This supports an OEM phone/media stack; stable high-level control exports comparable to Radio are not yet decoded. Do not infer exact additional profiles/codecs from general Bluetooth presence.

Nuance SpeechPAK, `HGAVoiceHandler`, `speechpak_hyundai_api`, recognition/TTS/voice DLLs and audio input/output modules establish speech software. Microphone capture and sound-authority behavior need runtime tracing before Homebrew voice/call integration. This inventory made no call or service request.

## GPS/navigation/clock

Active `GPS1:` (`gps.dll`) is physical collector evidence. `DrFish.exe` references `GPS1:` and `COM2:`; the earlier physical log records GPS I2C startup. These channels do not establish raw CAN sockets or wheel/steering command interfaces. NAV software/maps/routes/POI and original Caution/Agree rendering are available, but missing `NA_LE.haftlt` returns `-1015` at original `0x12648` before later map startup. Full NAV menus/routes remain unverified in CERF.

`LibClock` supports GPS/manual time, user/system/local clock, timezone/DST, formats and multigauge requests/sends. Original Clock screen was tested through emulated input `E0:75:02`: `LibSystem` `0x103460` → parser `0x10297C` → event `0x7D` → Media `0x2A4C4` → `ShowClockSetup` `0x25E50`. `original-clock-validation.json` records GPS Time off, hour increment, 24h, Done and reopen. 24h persisted there; edited hour did not. Physical clock/multigauge behavior is untested.

## Vehicle state/climate/CAN limits

`LibSystem` reads power/IGN/alternator/illumination/drive/rear-view state, current display/device, hard-key errors and module status; requests CAN/monitor version/car info and controls head-unit mode/display/language/tilt. Getters include rear-view `0x101158`, drive `0x1010FC`, ignition `0x101138`, illumination `0x101148`, CAN version `0x101238`; CAN-version request `0x10121C`. Media strings label H-CAN/L-CAN diagnostics. This establishes MCU-mediated vehicle information, not a raw CAN transmit API, ECU address map or arbitrary write permissions.

`LibDATC` provides blower, driver/passenger/outside temperature/unit, dual/auto/AC/intake/off indicators, filter/AQS/auto-defog, monitor and air-suspension display/version. Its two inspected `lCommSendData` call sites are device `0x31`, function `0x01`, no payload at `0x1010EC`, and device `0x31`, function `0x8A`, one byte `0x01` at `0x1017D8` (status request). Its strings describe received temperature/height/speed/settings/status/monitor events and `SndReqStatus`; exports are mode/status/getters, with no inspected fan/temperature/AC actuator setters. Climate display/status requests are supported; Homebrew cabin-temperature/blower/suspension/defog actuation is not established. Shared-platform display names do not prove air suspension is fitted.

Hardware/steering-wheel keys enter the head-unit event system; hard-key state/cancel/error and track/tuner/phone APIs exist. Every steering-wheel packet and arbitrary injection are not decoded. `LibAVM:lAVMSendWheelCmd` concerns AVM wheel display/menu commands, not steering actuation. Registry identifier `EPS1:` remains unexpanded here and is not evidence of controllable electric power steering.

## Display/cameras/parking

`LibVideo` supports brightness/tint/color/contrast, video size, dimming/illumination, LCD/screen-off, overlays, AUX signal, rear view and AVM. `lVideoShowRearView` `0x101084`, `ShowAVM` `0x101094`, LCD on/off `0x1011C4`. DirectDraw/codec imports identify rendering. Active `CAM1:`/`VID1:` with `camera.dll`/`VideoDev.dll` establish configured peripherals, not a particular connected feed or camera resolution.

Optional `LibAVM` exposes view/type/version/status, guides/front/rear/back-warning, selected-menu/wheel-display and calibration commands/position. Examples: calibration `0x1017A8`, guide `0x1017D8`, front/rear modes `0x1017F8/0x101808`. Fitted surround cameras, parameter meanings and persistent calibration effects are unproven and untested.

`LibPGS` exposes guide/option/status and command input `0x10109C`/option change `0x1010D0`. Logs select guide/view state and voice option. Treat it as optional parking guidance pending hardware/parameter confirmation. Autonomous parking/steering actuation is not established.

## Telematics/hybrid/market options

`LibTMU` exposes connection/version/antenna/call/service/diagnostic/eco/history, NAV POI/song-tag integration, incoming-call and update routines. Service `0x101118`, diagnostic `0x101148`, eco `0x101128`, history `0x101134`, antenna `0x101294`, call cancel `0x1010FC`. These are head-unit-to-TMU interfaces, not proof of active cellular service/account/network compatibility, remote lock/start or universal vehicle diagnosis. No service/emergency/call/update request was sent.

`LibHev` exposes energy/system-mode/SOC/economy/mileage information; request mileage `0x1010A4`, clear mileage `0x101088`. Strings request engine/battery/driving/ETC state, not traction commands. Hybrid hardware is not established on this US Azera. DMB/TDMB and Sirius paths also exist despite USA configuration; included market variants are not fitted services.

## Platform access and exclusions

CE desktop/File Explorer and native ARM collector execution are confirmed on physical Windows CE 6.0. eMMC/moviNAND, removable USB DiskB, CD, registry, display/touch, serial/I2C, GPS/audio/video/DSP and application files are exposed. Physical I2CPROXY1/2/3 buses are `48070000/48072000/48060000`; COM1/2/4/5/6, SC16IS740-backed COM8 and TPG entries exist. COM3 belongs to `Drivers/USB/FunctionDrivers/Serial_Class`; it is a configured USB serial function, not the external SC16 UART. OTG/USB host/function drivers are configured, but port role/cabling and a usable PC diagnostic link remain untested. McBSP audio transport (`mcbsp.dll`, MCP devices) and a PowerVR kernel driver also appear in the collected registry. Enumeration does not establish decoded peripheral ABI or safe concurrent ownership.

Storage/update/boot/firmware-reading details remain in `platform-backup-findings.md`, `USB-update-research.md` and `firmware/successful-dump-findings.md`. Head-unit storage access does not imply access to every connected controller's firmware. This inventory preserves originals and sends no physical vehicle command.

Unproven: CarPlay/Android Auto or generic adapters, usable Wi-Fi/internet for Homebrew, arbitrary ECU flashing/diagnostics, doors/windows/seats/lights, propulsion/braking/steering, HVAC actuation and universal raw CAN access. Their omission is not proof of electrical impossibility; additional protocol/hardware evidence is required.

## Integration order

1. Wire radio/audio to loaded OEM exports, read returned status, distinguish submission from real tuner/audio success; test CERF and then reception/audio in the parked car.
2. Add metadata/presets/HD/XM and USB/CD/iPod/AUX using OEM availability/arbitration and actual media/devices.
3. Add sound/display/clock and read-only vehicle/climate views while retaining OEM reverse/phone/NAV priority.
4. Decode BT/voice IPC, collect missing NAV lookup and confirm camera/PGS/TMU hardware before adding these interfaces. Calibration/update/service routines require decoded effects before routine UI use.

The concurrent app/package validation report determines which buttons were actually compiled, exercised and packaged in this task; this report inventories the wider firmware surface independently.
