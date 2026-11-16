# Media mode: G Market in HGaMedia's PATH_Av seat

Media mode lets G Market replace `HGaMedia.exe` while the factory
`UComH_New.exe` keeps running. UComH keeps `MIM1:` and keeps launching and
supervising Bluetooth (HGaPcomH/btNeoP), voice, CDPCore and the XM/Sirius
handlers. G Market registers with UComH as the Media endpoint and sends every
car packet through it as `WM_COPYDATA`. It never opens `MIM1:` in this mode.

Standalone mode does not change. Mode 0 has no car link, and mode 1 still owns
`MIM1:` and refuses all factory owners.

## How Media mode is selected

* `collector.c` starts the runtime in mode 2 only when the process command
  line contains the token `/ucomh-media`. Upper or lower case is accepted, and
  the token must stand alone. Nothing else selects it: no marker file, and no
  automatic detection.
* **GMarketBoot.exe must pass `/ucomh-media` when it spawns GMarket.exe.**
  UComH launches PATH_Av with an empty command line (UComH `0x15C24` →
  `0x146DC`). The current `install/boot.c` forwards only its own command
  line, so it has to append the token.
* The Media preflight (`gm_factory_media_absent`, in `runtime/owners.c`)
  refuses only a running `HGAMedia.exe`, because two Media endpoints cannot
  coexist. UComH, HGaPcomH, btNeoP, HGAVoiceHandler, CDPCore, XMDataHandler,
  SUDataHandler and navigation are all expected. The standalone preflight
  `gm_factory_owners_absent` is unchanged.
* The window APIs (`FindWindowW`, `RegisterClassW`, `CreateWindowExW`,
  `PeekMessageW`, `MsgWaitForMultipleObjectsEx`, `SendMessageTimeout`,
  `GetCommandLineW` and others) are bound from coredll at run time. Only mode 2
  uses them. This means the existing ARM harnesses, which stub the runtime's 16
  static imports, still link unchanged.

## Recovered contract

All addresses refer to the original ARM images: UComH_New.exe SHA-256
`095aab6b…`, plus the factory LibComm.dll and LibSystem.dll.

| Step | Factory behaviour | Source |
|---|---|---|
| Find UComH | `FindWindowW("UComH", NULL)`, by class | HGAMedia `0x21C2C`, LibComm `0x101008` |
| Register | `WM_COPYDATA`, wParam 0, `dwData` = Media window, `cbData` 1, byte `70` | HGAMedia `0x21C2C` |
| UComH binds Media | `70` maps 71/81/82/AD/A9/A5/C0–C2/B1/A2/B8–BA/32/91–93/98–9C/39/42 to that window | UComH `0x17D70` |
| StandBy registration | "Complete register process -- … in CStateStandBy", then initOfAvApp | UComH `0x18A1C` → `0x17648` |
| initOfAvApp → Media | `E0 02 31 11` (only with `window=true`), `E0 01 12`, the saved `E0 05 14 b0..b3` or `E0 05 15 …` (STANDBY only) | UComH `0x17648`/`0x14B84` |
| initOfAvApp → MCU | `E0 01 85`, `D0 01 49`, `E0 01 0A` (UComH writes these itself) | UComH `0x17648`/`0x14C38` |
| Run-state re-registration | Binds the window, no init replay | UComH `0x18EBC` → `0x17CD8` |
| App packet framing | `[device, n+1, function, payload…]`, `dwData` 0, wParam 0 | LibComm `0x101008` |
| App → MCU | Forwarded by `0x21C0C`; E0 functions use the table at `0x44768` (initialised at `0x39744`) | UComH |
| `E0 02 04 <src>` / `E0 02 05 70` | `0x1CCD0`: records the current app at +0x13C, then writes to MICOM. In StandBy, E0 04/05 from an app also switches to SystemWinOn (`0x442D0`) | UComH `0x1CCD0`, `0x1632C` |
| `E0 02 01 70` | Clears Media's bit in the ACC-off ACK bitmap at +0x508 (bit 1 Media, bit 2 Navi; table `0x3D550`). No MICOM write | UComH `0x1C0A8` |
| `E0 02 02 70` | Sets +0x564. No MICOM write | UComH `0x1A084` |
| `E0 02 03 70` | Clears the readiness bit at +0x50A. When the bitmap is empty, writes `E0 01 03` | UComH `0x1C110` |
| `E0 06 0B …` | Display-change ACK. Updates the current app/mode, then writes the ACK to MICOM unchanged | UComH `0x1F9E8`/`0x1FA24` |
| MCU → Media | Radio/source devices go to the bound window. E0 has its own table (`0x44408`): `11`/`12` are rebuilt and broadcast as `E0 01 11`/`E0 01 12`, `14`/`15` are forwarded, `1A` becomes `E0 02 1B`, `95` is broadcast. D0 has a table at `0x44318` (`59` is broadcast); other D0 functions go to Media | UComH `0x215E0` |
| Media's replies | ACC-on `E0 12` → `E0 02 02 70`; `E0 03` → `E0 02 03 70`; `E0 1B <mode>` → `E0 06 0B <mode> 01 18 01 00` | LibSystem `0x1015F4`, `0x10328C`, `0x101740`+`0x101974` |
| ModeStart/End, ACC/power | Unchanged `mode.c` behaviour: `E0 02 04 <src>`, `E0 02 01 70` after ACC-off ModeEnd, `E0 02 05 70` after power-off | LibSystem (see `MODE-NOTES.md`) |

## Implementation

* `runtime/ucomh-media.c/.h` is pure, OS-free logic:
  * framing (`gm_um_frame`);
  * bounded admission of inbound COPYDATA (`gm_um_admit`: packets with tag 0
    and an exact length, plus UComH's one-byte `60` navigation introduction);
  * the endpoint state machine: DETACHED → REGISTERING → REGISTERED → READY,
    or UNKNOWN/FAILED;
  * Media's own LibSystem replies, queued with 8 slots and a drop count;
  * `gm_um_gates`, which expresses UComH-owned startup through the existing
    bootstrap and status-init gates (see below).
* `runtime/ucomh-media-ce.c` is the CE glue:
  * A dedicated thread owns a hidden `GMarketMedia-v1` window and pumps with
    `MsgWaitForMultipleObjectsEx` + `PeekMessageW`, so UComH's sent messages
    are dispatched there.
  * The window procedure copies each COPYDATA into a 64-entry ring under its
    own mutex, never `gm_lock`, and wakes the worker. Ring overflow is a link
    fault.
  * Writes use `SendMessageTimeout(UComH, WM_COPYDATA, 0, {0, n, p}, 0, 1000)`
    outside every runtime mutex. Registration uses a 5000 ms timeout.
  * Each send first re-checks `FindWindowW("UComH")` against the bound window.
* `runtime/ce-runtime.c` (worker):
  * mode 2 runs the Media preflight and opens the endpoint; it never runs
    `gm_mim_open`;
  * the worker registers once, after the UI's media-ready event (as HGaMedia
    does from its CBase init);
  * every received packet goes to `gm_um_receive` and the gate update first,
    then to the unchanged parsers: core, VUI, tone, radio, sound and the mode
    coordinator;
  * Media replies go out first among the post-boot writes;
  * all writes, including radio, the `ui/car-source.c` source requests, tone
    lease `D0 02 FD 02/03`, sound and VUI, go through `gm_link_write`, which in
    mode 2 means UComH;
  * there is no own bootstrap (`E0 01 03`/`02`) and no status-init queries.
    UComH does both.
  * In mode 2 the standalone `E0 02 04 C9` Bluetooth ACK is suppressed: the
    real btNeoP sends it (`0x78B04`).
* **Gates.** READY means that UComH completed its own ALIVE/ACC handshake and
  initOfAvApp delivered ACC-on. initOfAvApp submits the three media-ready
  queries in the same call. While READY, `gm_core.boot` reads as a HANDOFF
  (seen ready/ACC, nothing pending) and `gm_status_init` reads as SUBMITTED
  with 3 submissions, both under the endpoint's epoch. Otherwise both are
  detached. Radio, sound, tone, VUI and source requests keep their existing
  checks.
  * A packet from UComH also proves registration when the registering send
    timed out, because UComH addresses only registered windows.
  * After a Run-state re-registration there is no init replay, so the first
    full `E0 14`/`E0 15` power event marks the endpoint READY instead.
* **UI.**
  * `ui/car-source.c` shows "Waiting for the car's controller" while Media
    mode is not yet ready.
  * `collector.c` exposes read-only scalars 130–137 on the controller window
    (`0x8401`): endpoint phase, ready reason, ACC-on count, display ACKs,
    power events, the selected source, the radio phase and the number of
    packets received.

## Evidence

* **`validate-ucomh-media.py` (ARM, Unicorn): 207 checks.**
  * **52 module checks:** framing bounds, admission and rejection with the
    output preserved, epochs, the timeout rule (UNKNOWN, not FAILED),
    promotion by traffic, the queue bound, gates and detach.
  * **89 checks against original code:**
    * production framing matches LibComm `0x101008` byte for byte on 8 packet
      shapes, with class `UComH`, `dwData` 0 and wParam 0;
    * Media's replies match LibSystem `0x1015F4` (ACC-on), `0x10328C`
      (readiness, ACC-off) and `0x101740`+`0x101974` for display modes
      2/3/4/5/7/8/10;
    * UComH `0x17648` was run for both window flags and three power states. In
      each case it addresses only the Media window and writes the three queries
      itself. Feeding its packets into the endpoint reaches READY with the
      gates open;
    * UComH `0x21C0C` was run with its recovered E0 table on 23 packet kinds
      that G Market sends (mode ACKs, display ACKs, radio, the 5 source
      requests, tone, volume/mute and voice). It forwards each one to
      `WriteMicomPacket` unchanged and also routes `E0 02 01/02/03 70` as
      tabled. Unrelated UComH helpers and OS calls are stubbed (listed in the
      report).
  * **66 integrated worker checks** run the production `ce-runtime.c` in
    mode 2 against simulated CE APIs and a scripted UComH. The checks cover:
    * the full ordered session: registration, `E0 02 02 70`, `E0 02 04 81`,
      radio start, seek, CD source, tone lease, display ACK, `E0 02 03 70`,
      power-off and ACC-off ModeEnds;
    * MIM is never opened or written;
    * HGaMedia present, UComH missing, registration timeout, the UI window not
      yet up, and send failures at three points;
    * the Bluetooth C9 ACK is suppressed;
    * Run-state re-registration;
    * command-line selection and the two owner preflights.

  The UComH model in these checks is a script, not UComH.
* **`run-ucomh-media-native.py` (CERF, original ROM).** The ORIGINAL
  `UComH_New.exe` is the only MIM owner, with the radio-source Micom peer. A
  PATH_Av probe launches G Market with `/ucomh-media`. Only the disposable
  emulator `systemCfg.xml` is changed (`PATH_Av` and `debug="true"`, so
  UComH's `[SysMag]` log is visible), and it is restored afterwards. The
  result is in `ucomh-media-native-validation.json`; see "CERF result" below.
* The 14 existing validators pass on this code. `validate-controller.py` now
  checks that start mode 3 is refused, because 2 is Media mode.

## CERF result

The first complete run on 2026-11-16 (radio-host CERF, original ROM, the
probe reporting `PASS … 00000009 0000017F`) passed all 12 functional checks:

* **Processes.** UComH_New.exe, GMarket.exe, the probe, CDPCore.exe and
  DrFish.exe were running, all started by UComH. **No HGaMedia.exe.**
* **UComH's own log, in order:**
  * "Complete register process -- PATH_Av in CStateStandBy";
  * "CIsWin32App::initOfAvApp --- STANDBY";
  * "CStateStandBy:: From App -- DeviceID: 0xe0, FunID: 0x2, [0]: 0x70",
    which is G Market's ACC-on reply;
  * "!!!! Change current APP 0x71";
  * "CStateSystemWinOn::onEntry", meaning that **StandBy finished**;
  * later, "HandleChangeDisplay ACK from APP".
* **Guest → MICOM frames:**
  * UComH's own `e00103 e00102 …`;
  * then, after registration, `e00185 d00149 e0010a`;
  * then G Market's `e0020471` and radio `710160 7103640000 71024971
    71024a71 …`, plus the tone lease `d002fd02/03` and the display ACK
    `e0060b…` relayed by UComH.
* **Probe scalars.** The endpoint was READY (reason ACC-on, 1 ACC-on) and
  reached radio READY with selected source 0x71 through UComH. The first
  display ACK counted; the host's NAVI input produced no second ACK, which is
  an optional step.
* `systemCfg.xml` and every original binary were unchanged or restored.
* The run's `passed` flag came out false only because a "ddi stub not
  injected" check had been copied from the USB-only runners. Application-mode
  guest additions always inject that stub, so it is now recorded and not
  required.

Some reruns were cut short. Another session's `phys-host` CERF started a few
seconds after this runner each time, and that runner does not take the
native-host lease. The final uninterrupted run passed (`passed: true`, 12/12,
probe PASS). It is saved as `ucomh-media-native-validation.json` and
`ucomh-media-native-boot.log`.

UComH logged "!!!! Error Don't set current system mode from AV --- 0x0" when it
handled G Market's ACK for display mode 3 while its current app was Navi
(0x60). That is a display-policy point to check on the car.

## Proven vs. needs the car

Proven offline or in the emulator (the Micom peer is synthetic):
* the registration wire format and UComH's handling of it, including
  initOfAvApp and the three queries it writes;
* that G Market's outgoing packets are forwarded unchanged by the original
  dispatch code;
* Media's reply bytes;
* the gate and worker behaviour;
* the absence of HGaMedia while UComH runs.

Needs the car:
* That the real MCU accepts G Market's ACK timing and sequence. The source
  ModeStart ACK, the display ACK and the power/ACC ModeEnds have no
  transaction IDs.
* That UComH's other startup states (`window=true`, `E0 31`; TDMB/ISV paths)
  behave the same with G Market as Media.
* ACC-off and shutdown in the car. UComH only records Media's ACC-off ACK; no
  reader of that bitmap was found, and G Market keeps running.
* Reverse camera, calls, steering keys and CD/XM front-ends, which are Phase 2
  steps B–E.
* Bluetooth start-up order with a real btNeoP. UComH sends Media
  `E0 04 50 01 02 00` until BT completes (`0x1DBD4`); G Market ignores it.

## Known gaps and local policy

* LibSystem's ACC-on handler also requests iPod, radio, USB, XM and TMU status
  when no source is selected (`0x1015F4`, `+8 < 0`). G Market sends only the
  ACK. The radio module queries for itself once radio mode starts; nothing
  queries the other sources.
* Display ACK policy: every `E0 1B <mode>` is acknowledged with the MAIN form,
  echoing the mode. HGaMedia's application-level choice (including the SUB
  `…AA` form seen in factory traffic) is not reproduced.
* A registration that times out stays UNKNOWN and is not retried, unless
  UComH traffic arrives. Inbound COPYDATA cannot be authenticated, because
  UComH sends wParam 0. Only packets with tag 0 and an exact length are
  admitted, and outbound sends re-check the bound UComH window.
* The navigation introduction (`60` with the Navi window) is recorded as an
  opaque value and never used as a send target.
