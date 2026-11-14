# Bluetooth source sender and confirmed streaming-source state

Original sample: `My Device/**/btNeoP.exe`, SHA256 `865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b`. All addresses below are original image virtual addresses. No firmware binary was modified and no packet was sent to the car by this trace.

## Exact original mode request builders

`0x77EB8` constructs the three-byte zero-payload request `C9 01 01`. It first clears controller `CCC + 0x240B`, zeros the outgoing buffer, writes device C9, length 1 (function byte only), function 01, records packet length using the same factory buffer convention, and enqueues through `0x90D3C` when the PComh sender exists.

Companion `0x77D58` sets `CCC + 0x240B` to 1 and constructs `C9 01 02` through the same sender. It has actual callers at `0x6F1EC`, `0x73004`, `0x79C50`, `0x7A194`, `0x87908`, `0x87AE8`, and `0x87BDC`.

The start builder is unreferenced by direct branches and has no raw pointer reference in executable/data/read-only sections. Its sole raw pointer occurrence is the `.pdata` unwind entry at `0xB9F08`. Therefore the existence and exact serialization of the factory start request are proven; a user touch call origin for this builder is not proven. Generic mode-start parity with the original LibRadio zero-payload device/01 export provides supporting inference, not that missing call-origin proof.

## The stop builder is specifically associated with confirmed streaming music

`0x76C84` returns true exactly when `CCC + 0x2408 == 1`. Its discarded status query does not influence the result. Callers `0x87A8C` and `0x87B98` invoke `0x77D58` only when this predicate succeeds. `0x79BD0` with its input flag zero calls `0x8EF90` with operation 3 and then `0x77D58`.

`0x72B38` checks the same `CCC + 0x2408` flag in the streaming connection event path. When active, outside a call (status selector 2 is FF), and without the pending flag at `CCC + 0x2402`, it calls streaming operation dispatcher `0x69770` with operation 1 at `0x72B70`. These paths materially associate the start/stop pair with streaming audio rather than the Bluetooth call audio route.

## Incoming controller confirmation establishes the streaming source flag

The original dispatcher `0x7BCA8` maps function 14 to `0x7B344` (branch `0x7BD24`) and function 15 to `0x799C8` (branch `0x7BD0C`).

In function-14 handler `0x7B344`, incoming packet byte 3 is compared to C9 at `0x7B3A8`. Only that value sets `CCC + 0x2408` to 1 at `0x7B3D4` and dispatches `0x7970C`; other values take `0x797AC`. `0x7970C` clears the pending stop flag `CCC + 0x240B`, starts the streaming handling path via `0x8EF90` with `(1, 1)` when outside a call, and finally sends the exact `E0 02 04 C9` acknowledgment via `0x78B04`.

Function-15 handler `0x799C8` clears `CCC + 0x2408` at `0x79AB8`. Where the module reports playback state 1 or status selector 3 reports 3, it invokes `0x8EF90` with operation 3 at `0x79B34`. It also clears the streaming helper's flag at `CE0 + 0x50`.

Receive identity is also proven: `0x7CF1C` registers `0x7BCA8` at PComh/CD0 offset `0x24`. Receive dispatcher `0x8FCF8` compares raw packet device E0 at `0x8FD68`; only the E0 branch `0x8FDA4` loads callback offset `0x24`, supplies the packet function byte at offset 2 and a pointer to the device byte, then invokes it. Thus the positive confirmation is framed `E0 02 14 C9`, not an arbitrary function-14 message. Function 15 is the corresponding E0 device stop notification.

Consequently incoming controller mode-start notification for C9 and the resulting authority are materially stronger confirmation than setting LibSystem's cached authority or displaying the Phone music screen. Function 14 alone is insufficient.

## GUI registry correction

The scene registry begins at `0xA73D8`, with 12-byte records whose creator pointer occupies offset 4. PhoneMusic creator `0x12748` sits at `0xA746C`, so its registry index is **12**, not 9. `0x12B7C` supplies that registry and count `0x32` to manager constructor `0x149E8`. The checks against scene index 9 elsewhere therefore do not by themselves identify Phone music. The parent callback at `0x2B32C` is keypad dialing; its embedded PhoneMusic child is presentation, not a demonstrated external source selector.

## Actionable verification

1. Execute original builder `0x77EB8` under the existing ARM harness and assert the exact queued `C9 01 01`, original buffer length, and absence of any fabricated source-cache mutation. Exercise no sender as a separate no-send case.
2. Execute original controller handlers with genuine device registration and packet framing. Assert function 14 with payload C9 sets the streaming flag and sends E0/04/C9; alternate payload and function 15 do not confirm streaming. Do not mock a MICOM response and claim hardware verification.
3. A Homebrew user request can be represented as pending after the exact original request is successfully queued. Confirm only after a fresh real controller C9 start notification and valid Bluetooth sound authority. Reject timeouts, foreign authority, pairing-only status, and cached authority setters as success evidence. Keep call and camera paths intact.
4. The physical radio/USB-to-Bluetooth transition and audible playback still require actual headunit evidence. Local executable-path verification cannot prove the amplifier or phone supplied audible samples.

### Request eligibility must not require music already active

An explicit source request should not require `lTMUBTStatus == 1` in advance. The original order above confirms the C9 source first, then `0x7970C -> 0x8EF90(1, 1)` checks `0x6B084`: connection status selector 1 must be nonzero and selected-device descriptor fields A01/A03 must be present. If eligible it calls `0x69770` operation 0; that dispatcher separately requires selectors 1 and 0 equal 1 and submits module streaming establishment. The later connection callback may submit play operation 1. The public music-active cache therefore belongs to final confirmation, not the source-request prerequisite.

A module-present value 1 with known idle call/VUI and valid existing source is a reasonable conservative eligibility gate for the explicit factory source request. It does not claim a paired phone. Initial public music status 2 or unknown should keep the request pending until confirmation or timeout; it should not immediately reject an otherwise eligible source transition. Once music-active status 1 was observed during the request, a subsequent loss can reject it. Final confirmation still needs fresh genuine controller start evidence, valid authority 32, and music-active 1; queued request alone is not success.

Reproduce static slices with `analysis/capabilities/trace_bt_route.py`; inspect raw references across every original PE section so the unwind record is not mistaken for a callable vtable entry.
