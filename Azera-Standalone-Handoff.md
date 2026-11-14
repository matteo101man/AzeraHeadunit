# Standalone headunit handoff — 2026-10-09

## Update — 2026-10-09 evening: Parrot simulator reaches full module init

The original HGaPcomH/btNeoP now runs the complete CK5050P init sequence against the emulated COM4 module: 31 AT commands, ending in btNeo's "initialized" transition `0x721C8` and a `*PIND?` keepalive. The boot trigger is the module's `*PBDADDR:` indication (not `*PSTU`). Replies come from `analysis/prototypes/parrot-sim/gen-rules.py`, which derives them from btNeo's own tables, plus `rules-overrides.txt`. Details, wire-format rules and next steps (phone-connection indications, decoding UComH C9/D4 status frames) are in `analysis/prototypes/parrot-sim/README.md`. No production source, `protocol.h` or sealed package was touched.

## Update — 2026-10-09 night: USB car capture tool (`usb-car-capture/`)

`AzeraCarCapture.exe` runs from DiskB through the CE Desktop button, with the factory apps still running. It switches on the factory's own logging:
- `dbg_log.dll` `DBG1:` IOCTL 0x223C00 starts and 0x223C04 stops saving system debug output to `\DiskA3\debug_log`. HMA2Navi's factory menu uses the same control.
- btNeoP's hidden `CEngMode` window takes WM_COMMAND 0x408, "Log Output", which logs raw `[LDTX]`/`[LDRX]` module lines.
- Optional and untested: HGAMedia's LibComm table entry 0, "DEBUG ALL". The guard is an object at RVA 0x4084 whose vtable is at RVA 0x31D4.

It then walks through 32 guided steps and writes markers into the factory log. At the end it restores every switch and copies DiskA3 to USB, both before and after the session.

Emulator status: the Bluetooth scenario passed 11 checks with the earlier build. The media scenario was never run to completion. The later fixes (background brush, button order) have not been rerun. The package is `usb-car-capture/AzeraCarCapture-USB.zip`. UComH's MCU-frame logging needs `systemCfg.xml debug="true"` on DiskA and is deliberately not used.

## Update — 2026-10-09 afternoon session (supersedes "Immediate continuation" below)

1. The previous batch was sealed first. All three pending native regressions passed: brightness-settings mask3FF with setters [128,144,128], vehicle 26 steps mask1FFF, and maintenance. That ZIP (SHA 3a5c0045…) is preserved as `usb-sky-menu/GMarket-replacement-v1-development-3a5c0045-preserved.zip`; the older 5ad7fb66 ZIP is preserved alongside it.
2. **Radio coordinator integrated.** New `runtime/mode.c/.h` reimplements the original LibSystem source/mode coordinator; `validate-mode.py` matches it against the original ARM on 19,202 differential cases, and three planted mutations were caught. The radio module (`gm_radio_end`, band-source authority 71/81/82; 791 checks) is now compiled into the worker through `ce-runtime.c`. UI Seek/Tune use the radio capability, and the home page shows fresh frequency with an observation-only status. `validate-controller.py` now has 146 checks, including radio worker scenarios. See `source-replacement/MODE-NOTES.md` and `RADIO-NOTES.md`.
3. **Native radio proof.** An isolated CERF host is built from a private source copy (`analysis/emulator-tools/radio-source`, producer `build-radio-cerf.ps1`, output `radio-host/`). Its synthetic tuner peer answers 49/4A/24/25/27/28 and control events `RSOURCE n`/`RPOWEROFF`. `run-radio-ui-native.py` + `private/radio-ui-test.c` PASS mask7F with exact wire order E0 02 04 81 → 81 01 60 → 81 03 64 00 00 → 81 02 49 81 → 81 02 4A 81 → 81 01 27 → E0 02 05 70. The pinned cerf-source/vehicle/brightness hosts are untouched.
4. All native proofs were rerun on the new build. The main run needs `run-native.py --brightness-peer` (mask FF), and a new app needs `build.py --component manager` (embedded payload) before maintenance. **Sealed package:** `GMarket-replacement-v1-development.zip` SHA256 `956df4d190617aaf30b34c16da0b5fa3729628e6431d2995ebb33262a935640f`, 810 entries, independently verified. App `3258bd06…`, manager `ad02a5e4…`.
5. Private fixture query indices 110..119 expose radio state (indices 65..99 were already in use).

6. **Second batch sealed (current):** `GMarket-replacement-v1-development.zip` SHA256 `a76dc52cfe8778ad0b44eb767b27bcd2d473b22c28650f5bfad1a51596791153`, 841 entries, independently verified. App `8c38f201…`, manager `5d5caf43…`. The 956df4d1 ZIP is preserved. Contents:
   - **Event-driven radio grant.** Authority age no longer revokes.
   - **Local refresh policy.** 49 every 1 s, 4A every 2 s (`gm_radio_refresh`).
   - **Radio presets page** (gm_page 12, from the AM or FM/HD tile). Presets use a dedicated `gm_runtime_preset` slot in ce-runtime, **deliberately not** a new `protocol.h` op, because ~100 reports pin protocol.h.
   - **Proof counts.** radio 896, controller 153; native radio mask1FF (sustained 4.5 s, recall/store through taps).
   - **Full-screen standalone window.** x=0, WS_EX_TOPMOST, so there is no 16 px right strip or CE taskbar. The legacy build keeps -16.
7. **Byte-exact pitfall.** Python `read_text/write_text` on Windows rewrites LF files as CRLF. `protocol.h` is LF-only; restore it from a sealed ZIP if touched. Run `analysis`-wide pin checks before packaging.
8. **Bluetooth next.** The UComH↔PCom interface research is in `analysis/bluetooth-re/UCOM-PCOM-INTERFACE.md`: the replacement UComH window minimum, forwarding tables and open questions.

9. **Tooling (later session the same day).**
   - A pyghidra-mcp decompiler server is installed in `analysis/ghidra-mcp/venv`. It opens a copy of the Ghidra project with 17 binaries, and is registered in the workspace `.mcp.json` (approve on session start). It was smoke-tested with a decompile of PCom 0x12538.
   - The Parrot CK5050P emulator simulator foundation is in `analysis/prototypes/parrot-sim/README.md`: the module boots on the GPIO 92 reset, `*PSTU` is accepted by the original PCom/btNeo, and a scripted UComH stand-in is in place. A COM4 receive-interrupt gap in the emulator was fixed (private build). Next: trace btNeo's first module command.
   - Module identified as Parrot **CK5050P**. 109 AT commands are recovered from btNeo.
   - The user will do the car steps later: factory debug-log session, link capture, and a standalone smoke test.

Earlier plan (now done): radio usable beyond 3 s: make the radio grant event-driven, ended by coordinator ModeEnd/source change/power-off/transport loss rather than the 3000ms authority timestamp; a fresh source event is still required to begin. Add an explicit local refresh policy re-querying 49/4A while radio mode is active, preset recall/store UI and op, and extend the peer and native probe. Then continue with managed Bluetooth.

## Start here

The user asked to stop at a clear boundary and leave context for another model. Development is intentionally stopped; do not interpret this as feature completion. The requested product is standalone HGA headunit feature parity **excluding navigation**. The user wants easiest-to-hardest execution, bulk/parallel work where useful, and emulated drivers/connections to verify behavior. Latest priority: reuse the already decompiled Bluetooth implementation, and research existing radio/audio routing implementations to save time.

Workspace: `C:\Users\Matteo\Desktop\AzeraHeadunit`, Windows PowerShell. This workspace root is not a Git checkout. “Bluetooth branch” refers to existing source/candidate folders, not a known Git branch. Do not discard or reset them. All paths below are relative to this workspace unless absolute.

No CERF emulator is running at this stopping point. The last in-flight test finished successfully. No further regression runs or packaging were started after the stop request. No approval is pending. The goal tool currently returns `goal: null`; the product remains unfinished regardless of tool state. Do not invent a completed goal or resume automatically against the user's stop request.

## Build/package boundary — important

The last sealed development ZIP is preserved:

`usb-sky-menu/GMarket-replacement-v1-development.zip`

- 711 entries; SHA256 `5ad7fb665b4a7bd7aac74e264325a80381a5e7416711845c17075b3f8d11ca26`.
- Internal readback and independent unique-entry/manifest/hash/CRC verification passed.
- This ZIP predates the newest Phone UI, Bluetooth foundation, and original LibSystem research. It is NOT a package of the current candidate.
- Only GMarket and GMarketManage executables belong in the package; private test executables must stay excluded.

Current newer, **unsealed** candidate:

`usb-sky-menu/GMarket-replacement-v1-candidate/`

- `GMarket.exe`: 397824 bytes, 87 original-ROM-verified imports; SHA256 `1ebfd8c702ea6347451bf46bd484191c3b0e55e2b9ae246b15da6a2c8be319dd`.
- `GMarketManage.exe`: 621568 bytes, 31 imports; SHA256 `71e9a7c3c74a547a692f304993b6d032a6141d56e262a8e243790193ef68093c`.
- Private vehicle build: `usb-sky-menu/source-replacement/build/vehicle-ui-app/GMarket.exe`, 405504 bytes, 87 imports.
- `package-validation.json` still describes the older ZIP. Do not use its green result to claim the newer candidate is packaged.
- Normal app transport remains disabled, managed Bluetooth readiness remains false, startup takeover remains disabled, and no physical car/phone/audio acceptance is established.

## Main locations

| Location | What it contains |
|---|---|
| `usb-sky-menu/source-replacement/README.md` | Standalone architecture and status; read first after this handoff |
| `usb-sky-menu/source-replacement/collector.c` | Actual compiled app entry point, diagnostics, close/drain lifecycle |
| `usb-sky-menu/source-replacement/ui/scene.c` | Actual compiled scene, inline reused Bluetooth client/menu, worker handling |
| `usb-sky-menu/source-replacement/ui/pages.c` | Standalone pages, Phone hub routing, settings and footer routing |
| `usb-sky-menu/source-replacement/runtime/` | Maintained controller, protocol, MIM, brightness, speech, radio and BT foundations |
| `usb-sky-menu/source-replacement/manager.c`, `maintenance/` | Recovery/maintenance manager |
| `usb-sky-menu/source-replacement/*-NOTES.md` | Feature-specific contracts and fixture limitations |
| `usb-sky-menu/GMarket-replacement-v1-candidate/*validation.json` | Current and historical proof reports, hashes and scopes |
| Candidate `COVERAGE.md`, `replacement-contract.json` | Full remaining feature inventory; generated by inventory.py and not yet refreshed for latest batch |
| `usb-sky-menu/source-local/`, `usb-sky-menu/GMarket-v2-candidate/` | Previous integrated GMarket implementation to reuse |
| `analysis/bluetooth-re/` | Existing recovered corpus, contracts, inventories and speech research |
| `analysis/radio-re/` | Original radio/Sound/System ARM evidence and public reuse research |
| `analysis/prototypes/bt-owner-bridge/` | Existing derived Bluetooth service/ABH bridge and typed protocol |
| `analysis/prototypes/usb-startup/` | Private CE probe shares and staged test inputs |
| `analysis/emulator-tools/` | CERF hosts, original-ROM boot logs and timestamped screenshots |
| `My Device/` | Preserved original factory binaries/resources; do not modify |
| `Azera-wifi-results/Run00000001/report.txt` | Collected device registry/driver mappings |

`ui/collector.c` is an old unused scene. Do not assess or implement the live app against that file. The live graph is root `collector.c` → `ui/scene.c` → included pages/runtime modules. `ui/bluetooth-owner-client.c` and `ui/bluetooth-menu.c` retain counterparts, but the current scene already inlines these; avoid duplicate definitions.

## Immediate continuation: seal the current batch first

Production sources and native producers were frozen for these final builds. The following proofs are current to this build:

| Proof | Status and scope |
|---|---|
| `phone-ui-arm-validation.json` | PASS, 8 grouped suites against actual collector translation unit and CE boundary fixtures |
| `phone-ui-native-validation.json` | PASS, 11 scenarios, mask07FF; actual normal app, read-only IPC, blocked mutations, in-flight worker close |
| `native-validation.json` | PASS, main original-ROM run maskFF, clock/timezone/format/system info/IPC/shutdown/manual brightness |
| `verify-speech-ui.py` | PASS after final main run; live speech backend remains unbound |
| `maintenance-arm-validation.json` | PASS, 29 checks on final manager |
| `dimmer-ui-native-validation.json` | PASS, 16 scenarios, maskFFFF; last running session46319 ended with runner exit0 |
| `bluetooth-host-arm-validation.json` | PASS, 289 production ARM checks + 7 original registration checks; unused foundation |
| `analysis/radio-re/original-system-arm-validation.json` | PASS, 92 original LibSystem ARM checks, imported subsystem fixtures |

Still required before packaging this new candidate:

1. Run `python usb-sky-menu/source-replacement/run-brightness-settings-native.py` against the final app. Expected mask3FF, setters `[128,144,128]`.
2. Run `python usb-sky-menu/source-replacement/run-vehicle-ui-native.py` against final private app. Expected mask1FFF, 26 steps.
3. Run `python usb-sky-menu/source-replacement/run-maintenance-native.py` against final app and manager.
4. Review fresh dimmer/saved-brightness/vehicle screenshots and refresh packaged review captures as appropriate. Phone screenshots are already reviewed/current: candidate `phone-ui-native-frame.png` and `phone-ui-unmanaged-native-frame.png`.
5. Refresh inventory: `python usb-sky-menu/source-replacement/inventory.py`.
6. Run strict packaging: `python usb-sky-menu/source-replacement/package.py`. Preserve the old ZIP separately before overwriting it. Resolve stale pins by rerunning the relevant proof, not weakening gates.
7. Independently read back ZIP entries, check duplicate names, manifest payload hashes and CRC, and ensure private EXEs are excluded.

The existing saved-brightness/vehicle/maintenance native reports are green **for older builds**. In particular maintenance native reports app hash `df82ff6912a08e33743efbb17d0edb55716b6ec13915d0832acb558a40ea6507`, not the final app above. Their reruns are deliberately left pending at this stop.

Latest frame folders:

- Phone: `analysis/emulator-tools/azera-gmarket-phone-ui-frames-1791572788566061900` (17 frames).
- Main: `analysis/emulator-tools/azera-gmarket-replacement-standalone-frames-1791572885031190900`.
- Dimmer: `analysis/emulator-tools/azera-gmarket-dimmer-ui-frames-1791572963830993000`.

The package producer already has strict new gates for Phone ARM/native, Bluetooth289+7, and System92 plus source-only private probe inclusion. Its current prepared changes have not undergone a full final package run. The README was updated for those foundations; generated inventory needs refreshing.

## Bluetooth: reuse, do not start over

Read `analysis/bluetooth-re/STANDALONE-REUSE.md`, then `source-replacement/PHONE-UI-NOTES.md`. The reuse report describes the pre-routing state; the routing changes below supersede its statement that Phone tiles are unavailable.

Current Phone hub opens existing Phones, Music, Saved Contacts and Calls screens. Home/Sources Bluetooth routes to reused music. Draft dial entry works. All mutations remain disabled through `gm_ui_bt_control_ready()` returning false until a real managed backend is integrated. Call guards are independent of reverse-camera display state. Contacts use a bounded private SQLite snapshot, identity/address recheck, and no factory DB modification. This is saved data, not proven live synchronization.

Owner IPC and contacts-file workers publish only after actual exit, Wait0 and successful CloseHandle. Close failures retain ownership. Shutdown denies new jobs and drains workers before destroying the app; collector also drains after the message loop.

Important bug already fixed: scene's global `FindWindowW` macro deliberately hides factory endpoints. It also hid the typed AB endpoint. `bluetooth_owner_find()` now resolves the real coredll FindWindowW narrowly for the typed AB class. Keep the broader factory guard intact.

Private native probe: `private/phone-ui-test.c` and `run-phone-ui-native.py`. It creates an **unmanaged synthetic** AB window advertising idle/incoming/active states, counts actual read queries, and proves zero mutations while readiness stays zero. It delays one actual IPC request to verify real worker join/app exit. It does not emulate a Parrot connection, run a managed backend or prove call audio. Failed initial endpoint-lookup run is preserved under `analysis/prototypes/usb-startup/gmarket-phone-ui-test/failed-hidden-endpoint/`.

Existing backend reuse:

- `analysis/prototypes/bt-owner-bridge/owner.c`, `protocol.h`, `candidate/ABH.dll`, derived `btNeoP.exe`.
- Derived Neo changes its HMI import name to ABH (three-byte patch). ABH forwards 21 functions to original HMI, verifies original signatures through real ReadProcessMemory, and exposes a primary-thread endpoint.
- Actual original controller/parser/queue/module/call dependencies must exist. An empty fake UComH window in older native tests was a startup fixture, not a working backend.
- HGaPcomH owns **COM4**, while standalone MIM is separate. Never open COM4 twice.
- Neo registers byte30/tagNeoWindow; PCom emits3031; Neo emits3032; PCom emitsC9/tagPComWindow toward standalone.
- Critical recovered mismatch: original PCom12580 expects second byte31 for handshake1→2, while Neo90338 emits3032. The foundation records real registration traffic; do not pretend this establishes stage2 completion.
- Original PCom timer12428/9999 periodically hard-resets GPIO while context+20 is zero. Foundation no-retry behavior does not contain this original autonomous retry; future managed-host integration must account for it.

New `runtime/bluetooth-host.c/.h` and `validate-bluetooth-host.py` are pure, unused admission/epoch/message models. They separate verified exact PID/thread/endpoint pairs, actual dependency bitsets, bounded copied24/64-byte AB messages, sequence/replay refusal, unknown timeout and stop/drain. Caller-provided launch facts are NOT a real CE process/hash/COM4 verifier. Next work is the CE adapter and managed original-derived services with genuine dependency observations.

AB operations: 0 ping;1..5 music;6 state;7 saved-connect;8 discoverable;9 cancel;10 answer;11 hangup;12 DTMF;13 mic;14 transfer;15 dial. Ordinary ABI1 requests are24 bytes, tag41425431. Dial is64 bytes, tag41425432, with40-byte zero-padded ASCII number,3..32 digits and optional leading+. Short speed-dial numbers are refused. Timeout means unknown, never automatic retry. Queue acceptance, OEM submission, device ACK and observed phone completion are distinct.

Missing BT work: real COM4/Parrot initialization and profiles, managed process lifecycle, independent UCom compatibility/MCU forwarding, source/call audio arbitration, disconnect/delete, held-call switching, caller names/recent calls, metadata, live contacts sync and physical phone/duplex audio tests.

### Existing emulation foothold for COM4

`analysis/emulator-tools/cerf-source/cerf/socs/omap3530/omap3530_uart.cpp` around572..636 already models external16550 UARTs under CERF_AZERA_OAT. COM4/5/6 map to18000000/18200000/18400000, two-byte register stride, IRQ GPIO28/29/41; COM4 is AzeraUart4/base18000000/pin28. It delegates TX to UartEndpoint and supports LCRBF/EFR banking. No Parrot peer is attached yet. SC16IS740 is COM8, not Bluetooth (collected registry report194..196).

Recovered PCom:1127C opens COM4 exclusive read/write;1132C sets115200/8N1 (28-byte DCB, flagslow83);11380 sets4000-byte queues, MAXDWORD read interval and PurgeCommF;114D0 starts serial workers. Use this to build an isolated private UART4 peer with real serial/parser/queue flow. Do not inject app module-ready fields to claim backend readiness.

## Radio and audio routing

Read `analysis/radio-re/PUBLIC-REUSE-RESEARCH.md`, `RADIO-ADAPTER-EVIDENCE.md`, and `source-replacement/RADIO-NOTES.md`.

Public research found no matching HGA MIM/SoundAuthority implementation. Official TI OMAP35x WinCE SDK source has access/license restrictions; no download/license acceptance was performed. Linux TWL4030/OMAP McBSP code is register/audio reference material, not a proven match for this car codec or radio adapter. Best exact reuse is recovered original LibRadio/LibSound/LibSystem behavior, already locally available.

`runtime/radio.c/.h` is unused and passes592 production ARM plus87 original LibRadio/LibSound checks. It handles bounded AM/FM/basic/preset parsing, six presets, typed band/tune/seek/store/recall, actual bootstrap/status prerequisites, source freshness, staged60/64/49/4A submission and distinct observed/unknown outcomes. Integration, sustained refresh, real mode priority, native tuner and audible routing are pending. Current conservative timeouts:2sec command result,5sec acquisition,3sec source observation.

New original coordinator proof: `analysis/radio-re/verify-original-system.py`,92 checks. Important recovered behavior:

- LibSystem source dispatch10328C/function14 →10302C. Radio sources71/81/82 usemode1.
- Different positive ModeStart: old ModeEnd(handoff1), new ModeStart, store source, ACK E0:02:04. Initprevious−1 thenSound/basic+Video/off after ACK.
- Failed ModeStart0/−1 suppresses ACK/source update but power flags already changed; no invented rollback.
- Same source without restart: no ModeStart, one ACK, return−1. Same source with restart clears flag first; positive emits two ACKs, failed emits one.
- ACK send return is ignored by original code, so send does not establish MCU acceptance.
- ACC-off/power-off ends mode before E0:01/05 source70. C9 speciallocalmode20 has no ACK.
- Reverse handling101C9C only updates rearview/video status; it does NOT ModeEnd or revoke SoundAuthority. Do not invent reverse-based audio revocation.
- VUI has separate LibSound flags/stop acknowledgment; touch stop is not proof of ModeEnd. TMU source42/mode21 handoff ends oldmode.

Next radio work: integrate an event-driven mode coordinator derived from this evidence; separate fresh source/frequency observations from persistent local SoundAuthority; then bind radio to actual MIM worker/queue. Do not fake source heartbeat or treat E0:0A as an assumed source event.

## Existing implemented foundations and wider remaining work

Settings: explicit clock Apply/readback, timezone presets/custom-rule preservation,12/24-hour preference, CE version/RAM, asynchronous manual brightness and saved registry brightness. Dimmer Day/Night/Auto has156 policy ARM checks (66 originalLibVideo comparisons),52 controller ARM checks and final16-scenario native proof. Auto only follows attached valid illumination <=3000ms, suppresses same-target writes, requires matching worker/readback revisions, disables on failure/manual editing/close, and never writes fallback on expiry. Mode/level are process-local. Physical panel/LCD power/power-loss retention are pending.

Vehicle page exposes bounded reverse/illumination observations, not a camera. Private actual-MIM UART peer tests real read/assembly/freshness/reset/stop; normal transport remains disabled. Production ARM vehicle UI578 checks and original/native fixture evidence exist. Full vehicle inputs, keys/knobs/steering-wheel controls and camera/parking presentation remain pending.

Speech has extensive maintained SpeechPAK ownership, PCM, dialogue, CNC/QDC, prompt, result, history and worker modules plus original-ROM constructor/listen/cancel/cleanup evidence. Start with `SPEECH-UI-NOTES.md`, `SPEECH-CONTROLLER-NOTES.md`, `SPEECH-WORKER-NOTES.md`, `VUI-USE-NOTES.md`, candidate coverage and relevant reports. Synthetic zero microphone frames and synthetic audio grants are explicitly scoped. Live main-app speech backend remains unbound; recognized non-navigation commands, populated slots, actual authority/routing and physical mic/TTS remain pending. Preserve navigation-resource refusal; do not add navigation back to acceptance.

The inventory has28 required broad feature groups, still not fully accepted. Beyond BT/radio, gaps include ignition/power lifecycle integration, physical controls, complete audio/display priority, camera, HD/RDS, satellite/data, USB media, CD, legacy iPod, AUX, mic/call duplex, real speech, remaining settings/diagnostics, and final recovery/installation/car acceptance. A green foundational test is not whole-feature completion. `ce-runtime.c` still returns encoded GM_UNAVAILABLE for live adapters. Startup takeover is intentionally disabled until actual acceptance.

## Test/build workflow and invariants

Build from workspace root:

```powershell
python usb-sky-menu/source-replacement/build.py --component app
python usb-sky-menu/source-replacement/build.py --component manager
python usb-sky-menu/source-replacement/build-vehicle-ui-app.py
```

Build uses local Zig plus Python ELF/PE tools; inspect build.py for exact tool paths. It packages ARM code as CE PE and verifies imports against original ROM. Report/source hashes are authoritative; after changing a producer/source, rerun affected proofs. Tests named validate-* often execute production ARM in Unicorn with declared API boundaries; native run-* executes original Windows CE ROM in CERF. Keep those evidence scopes distinct.

**Serialize all native CERF runs.** `native_host.py` holds a lease. Follow one running session until terminal; a timeout/poll with no output does not mean the emulator stopped. Do not rebuild pinned source/producers mid-run. Parallelize independent source research or pure tests only when safe. Do not rebuild/overwrite these verified host binaries casually:

| Host | SHA256 |
|---|---|
| `analysis/emulator-tools/cerf-source/build/Release/Win32/cerf.exe` | `a1d0e3bc24c40864f86f0c5b3b9290f09c28407f601b7020650d49fa51b884b7` |
| `analysis/emulator-tools/brightness-host/cerf.exe` | `87aabc37d0949fd58c9121882b6b95f1387ea65821a5f45428c5c29d8d18798f` |
| `analysis/emulator-tools/vehicle-host/cerf.exe` | `fae794423389dba7a9fa15b9a0baa7f7c7c26913748fb99f11ddd87947d902cc` |

ROM SHA256 `3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c`. Original DDI SHA256 `b200e847bb93afa147e78748de043b2e6e56243ac269d6143126c0384bf0f241`. Private brightness bootstrap SHA256 `9aade0b120521dc05c2c71fd15892db8f3df21f99410f64550bf53ee95ea56e5` at `source-replacement/build/brightness-bootstrap/brightness-bootstrap.exe`.

Brightness fixture keeps original31-entry DDI dispatch with declared8-byte initialization wrapper; actual ExtEscape setter18A94/getter18A95 run through privateSPIch3, IRQ65 andGPIO118. No stub setter/getter. Missing reply yields original signed−1/error1460 timeout; nonpositive results are rejected. Exact final dimmer setters: `[128,105,30,105,30,105,30,105,121,128]`. LCDoff18A96 remains unsupported; do not alias unknown18A98 to LCD power.

Private vehicle enablement needs both private compiled flag and exact `GM-VEHICLE-PRIVATE.OK` marker contents `GM-VEHICLE-PRIVATE-V1`; normal startup cannot enable transport via a file. Brightness marker is `\DiskB\AZERA-BRIGHTNESS-PRIVATE.OK`, contents `AZERA-BRIGHTNESS-PRIVATE-V1`. Keep fixtures out of product activation.

## Prior collaboration context

Existing agents were `/root/clock_ui` (Phone scene/pages/ARM test/notes), `/root/system_info` (BT foundation and package/inventory/README), `/root/brightness_peer` (original System92 research). Root owned collector close/diagnostics and Phone private native probe/runner. Their latest work is already in shared files; do not reapply blindly. At stop, package agent was told not to inventory/package or edit further. Another model need not depend on their continued availability; files and this handoff contain the continuation plan.

Resume only when the user asks. First finish the three current-build native regressions and strict seal, then pursue managed Bluetooth CE/COM4/UCom integration and radio coordinator integration, reusing existing recovered work. Keep physical verification and full feature acceptance separate from synthetic/native foundation proofs.
