# Fuel-level access in the supplied headunit firmware

**No verified fuel-level, remaining-tank quantity, or distance-to-empty value is currently available to Homebrew through the decoded headunit interfaces.** This is a limit of the recovered interfaces, not a claim that the car lacks a fuel sensor or never transmits fuel information.

Read-only searches covered PE export names across the supplied application binaries, ASCII and UTF-16 strings in the original executable/configuration files, and the existing vehicle/Micom/GPS capability analysis. Searches for fuel level/tank/remaining quantity/range-to-empty and related `CR_*Fuel` fields yielded a hybrid fuel-economy field, not a fuel-gauge field. Fuel-station POI/navigation content was excluded from evidence of vehicle measurements.

| Evidence | What it establishes | Limit |
|---|---|---|
| `LibHev.dll` string `nRcvData.CR_Hcu_FuelEco_MPG` | Firmware support for a hybrid-controller fuel-economy measurement | MPG is consumption/economy, not fuel remaining. Hybrid equipment is not established on this Azera. |
| `lHevGetCurrentMileage`, VA 0x101054 | No-argument cached getter loading object+0x68 | Exact numeric units/scaling and live availability remain unverified. |
| `lHevGetAverageMileage`, VA 0x101064 | No-argument cached getter loading object+0x6C | Average economy does not determine tank level. |
| `lHevGetTimeMileage`, VA 0x101074 | Indexed getter loading object+0x9D0+index*4 | Caller must know valid index bounds and data format; no fuel-level interpretation established. |
| `lHevRequestMileageInfo`, VA 0x1010A4 | Mileage request wrapper exists | No request was sent during this investigation; it would not prove a tank-level API. |
| `DrFish.exe`, GPS1/COM2 and GPS sensor interfaces | GPS and navigation/dead-reckoning sensor access | No fuel getter or fuel packet was identified. GPS sensor access is not unrestricted CAN access. |
| Micom bridge MIM1/MIM2 and LibComm transport | Headunit exchanges supported messages with its controller | Does not prove the controller forwards the cluster's fuel signal or expose arbitrary ECU data. |

The app can show fuel only after proving an incoming field and its units, validity, update rate and relevance to this exact vehicle, or through a separately verified vehicle-data interface. It must not infer fuel percentage from hybrid MPG, mileage, a generic CAN reference, or navigation POIs. A future investigation can observe existing OEM traffic read-only and identify a genuine signal while preserving the original communication owner; no guessed polling packets or vehicle writes are justified by these findings.

This investigation changed no original binary, vehicle setting, communication owner or app code.

## Deeper local protocol tracing

`LibHev.dll` is a narrowly defined hybrid-data client, not a generic CAN request interface. Its public request `lHevRequestMileageInfo` branches to VA 0x1018B4. This calls four helpers (0x101764, 0x1017B8, 0x10180C, 0x101860), passing device ID **0x39**, functions **0x82/0x83/0x84/0x85**, length 1, and a zero payload to `lCommSendData`. The corresponding logical packets are `39 02 82 00` through `39 02 85 00`. These requests are documented here only as original-binary evidence; no packets were sent. They are not established fuel-gauge requests.

Receive handler **0x101950** examines packet byte 2 and accepts only functions **0x92, 0x93, 0x94, 0x95**. Their decoders receive the payload beginning at packet+3:

| Function | Original decoder | Actual fields relevant to fuel research |
|---|---|---|
| 0x92 | 0x1010C8 | Copies 3 payload bytes; bytes 1/2 form a little-endian unsigned number, converted through soft-float and multiplied by double 0.1, stored as single-precision float at object+0x6C (average mileage/economy). |
| 0x93 | 0x1011F0 | Copies 8 bytes; scales battery SOC/engine/drive fields and signed engine/battery values. No tank-level getter or remaining-fuel label is identified. |
| 0x94 | 0x101320 | Copies 9 bytes; payload byte 0 converts to float and multiplies 0x3E70F0F1 (~0.235294118), capped at 0x42480000 (50.0), stored object+0x68 (current economy). Payload byte 3 is converted/stored object+0x38 (battery state of charge). Logs explicitly identify `CR_Hcu_FuelEco_MPG`. Battery SOC must not be displayed as fuel percentage. |
| 0x95 | 0x101554 | Reads 2 payload bytes into object+0x14/+0x18; logs ETC on/off and operating status. No fuel quantity interpretation is established. |

This resolves the earlier numeric-format uncertainty for the hybrid economy getters: they return 32-bit single-precision float bits in ARM r0 through the original soft-float ABI. Their existence still does not establish messages are delivered on this non-hybrid vehicle. Supplied USA `HGAMedia.exe` has no LibHev import and no LibHev/HEV/hybrid strings identified. It does contain fuel-type/price navigation POI logging, which remains unrelated to tank level.

The original `omap2430_micommgr_cdp.dll` exports stream-driver MIM_Init/Open/Read/Write/IOControl/Close operations. Its original diagnostics describe serial-port ownership, framed transmit/receive, ACK/RST frames, buffer handling and MicomMgr registration. No fuel-specific or generic raw CAN API/export was identified. This controller-facing serial interface cannot establish which vehicle CAN messages the separate MCU receives or filters. Taking over MIM1/MIM2 or using undocumented IOCTLs would not close that knowledge gap safely.

## Concrete passive validation plan

A first headunit-only validation can observe messages that the original controller already receives, without sending requests. The observation point matters: the existing Media observer is not an unrestricted view of gateway input.

1. For a cheap first check, reuse the already attached **existing Media main window** observer, but label its scope as messages delivered to Media. For a fuller gateway check, instrument the original UComH incoming dispatch point **0x215E0** inside that already-running owner, before its routing decisions, while preserving all original flow. This needs a separate verified attachment/observer implementation; it is not available simply by opening another serial handle. Do not register another communication owner, open MIM/COM ports, replace LibComm handles, or drain receive queues. UComH 0x1B844 sends `WM_COPYDATA` (0x4A) with wParam 0 and `{dwData=0, cbData=length, lpData=packet}` to registered processes. Observe before forwarding every message unchanged to the original window procedure.
2. Keep only the narrowly understood vehicle family: device **0x39**, functions **0x92–0x95**. Reject null, malformed, truncated, mismatched declared-length or excessive-length packets before copying. These decoders require payload lengths 3/8/9/2 respectively; do not extend reads past the validated message. Do not record Bluetooth, phone, contacts, GPS, navigation positions, voice or arbitrary unknown packet payloads.
3. Use a bounded in-memory sample/counter capture with a short explicit run and a hard count cap. Log accepted type/count/timestamp and only the allowed short hybrid payloads; a zero-message run is a valid result. Optional saved diagnostics must be fresh files, and must contain no raw unrestricted traffic.
4. Account for gateway routing: UComH 0x21620/0x2162C reads the device ID; the default branch **0x21ADC–0x21AE8** forwards to destination equal to that device ID. There is no identified special 0x39 → Media 0x70 branch in this supplied US binary. Therefore an incoming 0x39 packet may target a separately registered 0x39 owner, and a Media-only capture can miss it. Absence from Media does not establish absence at Micom or on vehicle CAN.
5. Compare any observed economy fields against the OEM display where available. A hybrid economy/SOC match validates only that decoded field. It does not validate a fuel gauge. No traffic, stale values, or zero-initialized getters must be presented as an empty tank.
6. If the allowed family is absent at a verified UComH inbound observation point, a deeper controller investigation would need a separately proved fuel-specific field/message before expanding the whitelist. Do not broaden to phone/GPS traffic or start guessed requests simply to produce a result. The supplied MCU firmware/CAN signal database is not available here, so its fuel forwarding/filter policy cannot currently be established.

A verified UComH inbound observer can determine whether the MCU sends this already-understood hybrid family; the existing Media observer can determine only whether Media receives it. It cannot promise to discover tank level from a limited whitelist, and this research has not implemented or run the observer. A directly verified fuel field or an independently supported vehicle-data adapter remains necessary for a real fuel display.
