# Further Bluetooth routing trace

Superseded status: the continuation recovered the original C9 01 01 builder,
streaming-source stop gates, and E0/14/C9 activation/ACK path. Read
bt-source-sender-new.md and bt-controller-route-new.md plus executed original
ARM proofs in analysis/prototypes/bt-route-proof. Homebrew now issues that
request with a pending state, without requiring an already established stream,
and confirms only valid OEM authority32/music1. Physical audible routing remains
unverified and is the required next car check. The earlier findings below remain
historical investigation evidence, not the current app behavior.

Status: full radio/USB-to-Bluetooth audio selection remains unverified. This investigation has not changed the app's routing behavior. Pair/select Phone music in Hyundai before opening Homebrew. Transport controls already have a verified separate path.

## Factory Phone music screen

Original btNeoP.exe constructor 0x2E2CC installs vtable 0x9B6B0. Its create callback 0x306A4 creates controls and graphics. Activation callback 0x2ED4C sets visibility/activation flags and calls 0x55C08; it does not emit an audio-source request. Message handlers 0x307C8 and 0x2FCF4 update visibility, connection indicators and language labels. The Phone music label and the “Failed to play phone music” popup are presentation code, not a source request.

Control handler 0x2EE24 dispatches previous, next and play/pause to 0x69770. That dispatcher checks connection/capability state and emits Bluetooth module playback operations. Its operation 0 can request streaming connection (module command 0x1B with arguments 3/5, or a UI request). This is not proof of selecting the amplifier's input. Other callers 0x6B07C, 0x6E3D0, 0x72B70 and 0x79C44 are connection recovery, transport or event paths, not an established radio-to-Bluetooth source selector.

## Display and controller exchange

btNeoP 0x7BCA8 dispatches function 0x1B to 0x7B3F0. That handler stores packet byte 3 as the main display mode, applies UI/call gates and records “Main Disp mode”. It must not be confused with sound authority 0x20.

btNeoP 0x790E4 calls 0x78AA0, which constructs E0 02 01 C9, then posts a UI message. Companion 0x78B04 constructs E0 02 04 C9. The first is reached from an incoming function 0x11 event; it is not established as a user source-selection request. Neither packet is enabled in Homebrew.

LibSystem.lSystemSendDispMode_New at 0x1010B4 reaches 0x101974 and sends device E0/function 0B with five display-mode bytes. UComH 0x1F9E8 labels this “HandleChangeDisplay ACK from APP” and processes main/submode flags, including setup/clock/navigation and Bluetooth UI transitions. UComH 0x1A214 forwards the resulting packet to its MICOM handle using WriteFile. That establishes a controller/display exchange, not the missing amplifier routing semantics.

LibSystem.lSystemDeviceStart(C9) at 0x102F5C maps to lSystemModeChange(0x20). Its Bluetooth start branch 0x10230C only calls lSoundSetSoundAuthority(0x20). Calling it ourselves could fake the cached source indicator without switching audio. It is not used.

## Original ARM export validation

`validate_bt_route_candidates.py` executes original LibSystem exports with only lCommSendData intercepted. The five cases pass and preserve the original sample. Exact emitted packets:

| Export argument | Device / function | Payload |
| --- | --- | --- |
| RequestDispChange(4) | D4 / 81 | 03 04 |
| RequestDispChange(0x20) | D4 / 81 | 03 20 |
| SendUserChoice(2) | D4 / 62 | 01 |
| SendUserChoice(3) | D4 / 62 | 02 |
| SendUserChoice(0x20) | D4 / 62 | 00 |

SendUserChoice therefore does not accept a Bluetooth sound-authority argument. RequestDispChange serializes the byte but does not validate that it represents Bluetooth audio. No candidate packet is sent to the car by this test, and no MICOM behavior is simulated.

## Remaining decisive evidence

The unresolved link is the exact factory Phone music selection request and MICOM response when moving from radio or USB to Bluetooth. A passive trace of that transition, or the corresponding MICOM firmware handler, must distinguish source selection from screen activation, call audio and play/pause. The available headunit Windows CE binaries prove the paths above but do not yet prove that link. Existing app logs show USB authority and no confirmed Bluetooth authority during the returned test, so they cannot supply that transition. Do not enable full routing from guessed commands or cached-state setters.

Reproduce slices/call references with `trace_bt_route.py`; original addresses are image virtual addresses. Original LibSystem SHA256 and executed packet assertions are recorded in bluetooth-routing-candidate-validation.json. Original btNeoP SHA256: 865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b.
