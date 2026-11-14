# Genuine Bluetooth music connection gate for v7

V7 now reads the original Media process's loaded `LibTMU.dll:lTMUBTStatus` getter. Status1 enables Bluetooth previous/next; status2 means the OEM music connection is inactive; missing getter, status0 or other values remain unavailable. Transport polls again before dispatch. This is confirmed OEM music-profile state, not a module flag, window-presence test, selected-source inference, or fabricated success.

The historical diagnostic label `BT_CONNECTING` initially looked unsuitable. Tracing its producer established that this field actually receives the Bluetooth owner's normalized music/stream state. The getter route needs no new receiver registration or process-memory inspection.

## Original firmware chain

1. btNeo's module callback `0x6CD38` reads event dword+4; exactly1 calls setter `0x6BB90` with1, otherwise0. Direct success/disconnect/reset paths also supply0/1. `0x720B8` resets state+`0xD17` to0. Observed original paths do not store255 or arbitrary nonzero values.
2. Setter `0x6BB90` updates state+`0xD17`, subject to the original support gate, and sends status notifications when it changes. State+`0xD14` is a separate phone/profile gate; music can become inactive while that other field remains1.
3. Snapshot getter `0x66734`, selector `0xFF`, copies12 bytes from state+`0xD14`. Packet builder `0x6CD80` reads snapshot byte3 (`D17`) at `0x6CE20`; `0x6CE2C–0x6CE34` writes payload byte0=1 for active music state,2 for inactive.
4. Media-target sender `0x77B14` constructs `C9 05 07 ...` through the same builder, selects destination8 and the existing registered Media handle (owner+`0x258`). Sender `0x8FC28` constructs COPYDATASTRUCT with identifier0, original packet length and bytes; `0x8FCC4` submits message `0x4A` through the original messaging wrapper. No new registration is needed.
5. HGAMedia's existing C9 receive path at `0x26608–0x2661C` invokes `lTMUHandleReceivedProtocol`. Export `0x1011A4` enters parser `0x106630`; function07 routes at `0x1066C4` to `0x102708`, which caches payload byte0 at global `0x111208 + 0x6C`.
6. Export `lTMUBTStatus` at `0x101400` returns that cached dword. V7 resolves this already-loaded export and polls it while the menu is open. The original process keeps receiving and parsing Bluetooth notifications.

All addresses are preferred virtual addresses in supplied binaries. V7 calls the exported getter, not these private addresses. General C9/A5 confirmation and D4/0B handshake packets were rejected as connection indicators.

## Implementation and validation

`usb-sky-menu/source-v7/bluetooth.c` provides `bluetooth_poll()` and `bluetooth_connected()`. Only status1 authorizes transport. Verified previous/next packets `C9 02 52 00/01` go to the OEM PComh owner, whose original D14/D17 and AVRCP capability gates still apply. UI says music connected/disconnected/unavailable. Song metadata remains unavailable.

`validate-bluetooth.py` compiles isolated plugin and standalone fixtures. Module flag0/1/255 cannot enable controls. Music status1 enables requests; transition to2 blocks the next click. Unknown0/255 and a missing getter disable transport. Both fixtures passed.

`validate-bluetooth-state-arm.py` executes the original snapshot, status packet builder, LibTMU packet parser and exported getter. Controlled D17=0 produces `c9050702020b00`, then the real getter returns2; D17=1 produces `c9050701020500`, then the real getter returns1. Lock wrappers, memory utility functions and logging are fixtures. Both cases passed. Result: `usb-sky-menu/v7-bluetooth-state-arm-validation.json`.

These are original-code and fixture tests, not physical phone pairing/audio tests. Status follows the OEM cached notification consumed by Media; physical validation should confirm connection/disconnection timing. No COM4 takeover, owner-process injection, receiver reconfiguration, or competing CERF instance was used.
