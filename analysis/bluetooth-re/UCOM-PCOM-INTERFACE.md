# UComH ↔ HGaPcomH (PCom) interface: research summary (2026-10-09)

This summary was compiled read-only from the recovered corpora, `bt-owner-bridge` and `validate-bluetooth-host.py`. Most routing comes from reading Ghidra decompiles. Only the items marked **[ARM]** were executed against original code. Function addresses refer to `corpus/<binary>/functions/`.

Every transport below is a synchronous `SendMessageW(hwnd, WM_COPYDATA, 0, {dwData, cbData, lpData})`.

## Discovery and registration

- **Finding UComH.** PCom `11F68` calls `FindWindowW("UComH")` and stores the handle at ctx+8. Only then does `11E68` launch `./DiskA/application/BT/btNeoP.exe`. Without UComH it logs "can not find micom handler" and returns -1.
- **PCom's window.** PCom registers class `PComH` (`11BF8`/`11B6C`). Its window procedure `1198C` sends WM_COPYDATA to `126EC`.
- **Finding PCom.** Neo `30FB8` calls `FindWindowW("PComH")`.
- **Who starts PCom originally.** UComH `15DB4` launches PATH_Bt (device C9) after the navigation-agree step.
- **Registration (Neo → PCom).** Neo `60E24` sends one byte `30` with dwData = Neo's window.
- **PCom stage 0→1 (`12538`).** On that `30`, PCom:
  - stores the peer handle (ctx+0x14);
  - sends `30 31` to Neo **[ARM]**;
  - sends the 4-byte D4/05 cache **[ARM]**;
  - sends `C9` to UComH with dwData = PCom's window, via `121D8` **[ARM]**;
  - pulses the GPIO reset (`1222C`) and arms timer 9999 / 10 s (`12428`).
- **The 30 32 reply.** Neo replies `30 32` (`90338`), while PCom advances only on a second byte `31` **[ARM]**. Stage 2 only absorbs later `30` messages, so this looks harmless to startup. That is an inference.
- **Reset timer.** The GPIO-reset timer repeats until COM4 delivers `"\r\n*PSTU"` (`13CD0`, `12D6C`, setter `121B4`). This is independent of UComH.

## PCom → UComH (to the MCU; selector 1 in `12AF8`)

- **Device C9:** 01 **[ARM]**, 02, 07, 0A, 0B, 47, 69, 6A, A0, A1, A5; plus FC–FE when subtype is 0C/20/27/28.
- **Device D0:** 21, 23–26, E1.
- **Device D4:** 01, 0B, 21, 71.
- **Device E0:** 01 (PCom sleeps 2 s first), 04, 0A–0C, 0E, 50, C6.
- **Others:** `D8 AC`, `EB FC`.
- **dwData:** always 0, except packets starting `70` (Media handle).

UComH `21C0C` writes these to the MCU through `WriteMicomPacket 1A214`. `C9 01 01` (source request) has an **[ARM]** route proof.

## MCU → PCom (UComH `215E0`)

- **Device C9 packets.** All go to PCom, but only after the "BT complete" flag (+0x550) is set. Before that, UComH sends Media `E0 04 50 01 02 00` (`1DBD4`).
- **Device E0:**
  - 11 and 12 are rebuilt as 3-byte packets;
  - 14 and 15 are forwarded unchanged;
  - 19 is forwarded directly;
  - 18 and 95 (car info) go by broadcast (`1CA18`).
- **Device D0:**
  - 59 is converted to `D0 02 BA <bit1 of byte5>`;
  - BA, 33, 35 and 36 are forwarded.
- **Source handshake.** `E0 02 14 C9` is acknowledged by Neo with `E0 02 04 C9`. This is the same coordinator path as source C9, local mode 0x20 (see `MODE-NOTES.md`).

## UComH init toward PCom (`17808`)

On D4/0B "Bluetooth Handler Complete" (`21C0C` case 0B, and `18AF8` in Run state), UComH sets +0x550 and sends, in order:

1. `E0 02 31 x`
2. `E0 02 12 <ACC>`
3. `E0 02 1B x`, only when the display mode is 2 or 3
4. `D0 02 BA <sound>`
5. the cached car-info packet
6. `E0 02 14/15 <src>`
7. one byte `70` with dwData = Media window

The varargs payloads for `E0 31` and `E0 1B` (`14B84`) are **not recovered**.

## Minimal replacement UComH (standalone MIM owner hosts it)

1. **Window.** A `UComH`-class window must exist before PCom starts. It must service WM_COPYDATA promptly, tolerate nested sends, and tolerate the 2 s `E0/01` stall inside PCom's send.
2. **Registration.** Accept only the one-byte `C9` registration whose dwData is the verified PCom window. `runtime/legacy.c gm_legacy_copy` currently accepts only 60/70/40.
3. **Completion and init.** On D4 0B, set the complete gate and send the init sequence with real ACC, source, sound and car-info state.
4. **Forwarding.** Pass the PCom→MCU set above to MIM, and route MCU C9/E0/D0 traffic to PCom as listed.

## Open questions

- What first emits D4 01 0B (Neo `635EC` via `78D74`?).
- The E0 31 and E0 1B payloads.
- Where D4 61 (teardown) comes from.
- UComH registration validity rules (`17D70`).
- Whether the voice-start path (`17CD8`) is needed.
- Whether Media or Voice endpoints are absent-tolerant.
- The semantics of the C9/D0 call, audio and mute functions.
- Nothing of PCom routing beyond C9 01/50/52 and the `30` handling has run under ARM.
- No COM4, module or hardware evidence.

## Existing pieces

- `bt-owner-bridge/supervisor-stub.c` provides an empty UComH window, a startup fixture only.
- `runtime/bluetooth-host.c` is the pure registration/lifecycle model, 289+7 checks.
- `runtime/owners.c` currently refuses to run while btNeoP, HGaPcomH or HGAVoiceHandler are present.
