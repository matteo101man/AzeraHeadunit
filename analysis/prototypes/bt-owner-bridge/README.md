# Bluetooth owner interface and emulated audio

Current integration: GMarket now installs a recoverable owner replacement at
the existing startup path and provides live phone selection, discoverability,
PIN display and music controls. See `usb-sky-menu/GMarket-v2-candidate/BT-INTEGRATION.md`.
The supervisor starts exactly one owner in native CE testing; installation and
original-owner restoration also pass in disposable native CE storage. This
supersedes the earlier startup/management limitations below. Homebrew now also
includes dialing, paged contacts, answer/hang-up, DTMF, microphone mute and
audio transfer. Original call dispatch, AT serialization and compiled GMarket
contact/UI worker tests pass, with simulated duplex PCM. Metadata,
disconnect/delete, held-call switching and physical phone/audio verification
remain incomplete. See the current capability document for precise limits.

The isolated adapter now runs inside a derived copy of the factory Bluetooth process. Its endpoint and cross-process IPC have been verified under the unchanged CE kernel in CERF. Playback requests execute the unchanged original ARM controller and module formatter in tests; a simulated PCM peer tests play, pause, stop and track transitions. The Homebrew candidate adds optional Play/Pause controls through a dedicated worker.

This is an emulator-tested development candidate, not a car installation package. Actual Parrot negotiation, phone acknowledgement, speaker output and safe deployment/startup replacement remain unverified. The native CE test has no module/MICOM peer and sends no playback, pairing or call actions. Do not launch this as a second Bluetooth owner alongside the normal one on the headunit.

## Hosting mechanism

`candidate/btNeoP.exe` differs from the hash-checked original in three bytes only: its `HMI.dll` import name becomes `ABH.dll`. The proxy exports all 21 imported HMI functions, resolving them against `\DiskA\Shared\hmi.dll`. ARM forwarding thunks preserve R0–R3 and stack arguments. The original factory code, COM4 owner, registration handles and original files remain unchanged.

The first `hmiGetMessage` call occurs after OEM initialization on the primary HMI thread. The proxy creates a hidden `AzeraBtOwnerBridge1` window there. It opens a real process handle using the window's process identity and uses `ReadProcessMemory` to validate seven original code signatures and access bounded owner state. Demand-paged code made VirtualQuery-only checks insufficient; desktop pseudohandles and absent inline API exports were also rejected during native testing. All final imports are checked against the exact recovered CE coredll.

The adapter calls private methods only in the owner process on its primary thread. It validates controller/module/streaming pointers, queue capacity, selected-slot bounds, numerical connection/service state and OEM call/voice flags. It does not use PerformCallBack4, inject process pointers, open COM4 or redirect the factory Media window registration. The integrated installer deliberately replaces the recognized runtime owner with the three-byte import-name variant and adds ABH.dll; original recovered host files and byte-verified recovery backups are preserved.

## Interface

Protocol definitions: `protocol.h`. Standalone client: `client.c`. Homebrew worker implementation: `usb-sky-menu/source-safe-scene/bluetooth-owner-client.c`. ABI v1 is six 32-bit words (24 bytes): magic, version, byte length, sequence, operation and argument, sent synchronously as WM_COPYDATA with tag `0x41425431`.

| Operation | Argument | Behavior |
|---|---|---|
| 0 PING | 0 | Returns `0x40000001` for ABI v1 |
| 1/2/3 | 0 | Original play/pause/stop, remote keys 5/6/7 |
| 4/5 | 0 | Original next/previous, remote keys 8/4 |
| 6 STATE | Field index | Fresh numerical owner value, tagged with `0x40000000` |
| 7 CONNECT_SAVED | `(identity24 << 3) \| slot` | Original selected-phone operation4; requires matching live identity and disconnected/nonbusy state |
| 8 DISCOVERABLE | 0 | Original pairing operation0; rejects connected/full/busy state |
| 9 CANCEL_DISCOVERABLE | 0 | Original pairing operation1; requires active discoverability state |

STATE 0..3 are the raw owner connection fields, 4 the owner playback byte, 5/6 numerical service3/service5 bytes, 7 selected slot, 8 saved count, 10..14 the corresponding saved-slot three-byte identities. Values are individual fresh reads, not an atomic snapshot. An owner playback byte can change on command submission; it is not terminal phone acknowledgement.

STATE9 reads active discoverability, STATE16 pairing request pending, STATE18
the bounded four-digit factory PIN as a number (display with leading zeroes).
STATE100+slot*16+chunk returns three UTF-8 bytes from the live name; chunk0..10
stays inside its 33-byte field. Homebrew checks row identities before/after
reading names and again in the owner before submitting Connect. Names and
connection completion are refreshed by read-only polling; no command retry.

Return codes: 1 accepted, 2 malformed/stale identity, 3 not ready, 4 busy, 5 disconnected, 6 original rejection, 7 unsupported, 8 wrong thread, 9 duplicate last mutation. Client returns 0 when the endpoint is absent and `0x80000000` on ambiguous delivery failure/timeout. The single-client sequence suppresses a duplicate last mutation. There is no automatic retry. The client must serialize calls on a dedicated worker without a UI window.

CE SendMessageTimeout uses `SMTO_NORMAL` (flags0), with a 250ms timeout. Flags3 returned native error87. The CE documentation only permits SMTO_NORMAL; see [Microsoft CE timeout documentation](https://learn.microsoft.com/kk-kz/previous-versions/windows/embedded/ms939981%28v%3Dmsdn.10%29). Fixed data contains no embedded pointers, and the receiver copies it before acting, following [Microsoft CE WM_COPYDATA documentation](https://learn.microsoft.com/sl-si/previous-versions/windows/embedded/aa453921%28v%3Dmsdn.10%29).

Accepted means an OEM request path ran; it does not mean a phone accepted it. Discoverability does not complete pairing/PIN handling. CONNECT rejects replacing an already connected phone and checks the live identity. Disconnect/delete remain unsupported: private operation5 can participate in deletion and must not be relabelled as disconnect. Homebrew exposes music, pairing, phone selection and call controls; the factory service still owns physical profiles and audio.

Call operations 10/11 answer/hang up, 12 sends one ASCII DTMF digit/*/#,
13 sets microphone mute (argument1 mute,0 unmute), and 14 invokes factory
audio transfer (argument0/1). Operation15 is accepted only with the separate
64-byte AB_DIAL_REQUEST, tag0x41425432: six header words plus 40 inline ASCII
bytes, including a mandatory terminator and zero padding. It binds selected
phone identity and allows 3..32 characters, digits and an optional leading +.
STATE19/20/21 expose mic/audio flags and call count; 200..203 return the
selected phone's hexadecimal address. Calls execute original0x6dc3c and its
serial formatter. Contacts use a private database snapshot on the worker;
factory PBDB.dat is never opened by Homebrew SQLite.

## Build and test

From the workspace root:

```powershell
python analysis/prototypes/bt-owner-bridge/build.py
python analysis/prototypes/bt-owner-bridge/build-probe.py
python usb-sky-menu/source-safe-scene/prepare.py --output-dir analysis/prototypes/bt-owner-bridge/homebrew-candidate
python analysis/prototypes/bt-owner-bridge/validate-client.py
python analysis/prototypes/bt-owner-bridge/validate-management.py
python analysis/prototypes/bt-owner-bridge/validate-serializer.py
python analysis/prototypes/bt-owner-bridge/validate-homebrew.py
python analysis/prototypes/bt-owner-bridge/run-native.py
```

Build before testing; do not rebuild shared scene artifacts while a validation is running. The standalone native probe starts only the separate owner candidate in disposable emulator storage, then checks version, numerical state and malformed/unsupported requests. It intentionally avoids starting the normal factory Bluetooth process in parallel. CERF's bounded exit124 is expected; `native-validation.json` asserts the actual diagnostic markers.

Two final native runs passed. An earlier run did not reach the endpoint within the 40-second budget; its cause remains unresolved. These results establish working native IPC, but do not establish reliable startup on every boot.

The Homebrew source generator now accepts `--output-dir`, retains a matching DLL/ELF test pair, and writes candidate identity information separately. `homebrew-candidate/AzeraScene.dll` is the new scene; it needs a matching loader/installer and an approved owner-startup integration before deployment. The ordinary USB package was restored to its preserved baseline scene/identity. No headunit files or ROM were changed.

## Evidence and audio

- `validation.json`: 27 compiled IPC/forwarding/original ARM/audio cases.
- `client-validation.json`: six cases with separate caller and owner address spaces and simulated CE marshalling.
- `serializer-validation.json`: five cases through original `0x69770 -> 0x88B04 -> 0x88924 -> 0x914AC -> 0x91500`; actual `AT*PKEV=<key>,1/0` queue bytes verified. Serial scheduling and the unsigned-divide gateway are fixtures.
- `management-validation.json`: seven original connection/discoverability request and rejection cases. Module submission/OS locks are fixtures; completion is not simulated.
- `homebrew-validation.json`: 13 real ARM Homebrew cases, including live name/identity/PIN, original discoverability acknowledgement callback, Stop and the playback/source/timeout guards.
- `native-validation.json`: seven checks through the unchanged supervisor in the original CE kernel, including single-owner startup, primary-thread endpoint, cross-process handshake/state and malformed/unsupported requests. Positive playback was not sent natively; UComH presence is a window fixture.
- Existing Bluetooth menu/routing ARM regression validators also pass against the new candidate.
- `completion.json`: final audit of 58 ARM cases and seven native checks, current binary/log identities, unchanged original inputs and preserved ordinary USB baseline. Run `finalize.py` after validation to regenerate it.

`emulated-playback.wav` is three seconds of generated mono 8kHz/16-bit PCM: silence -> play -> next track -> pause silence -> play -> stop silence. It is produced by a clearly simulated audio peer driven by executed original remote-key behavior. It is not A2DP decoding or a model of the car amplifier. The separate serializer test checks the real command bytes before feeding that same peer logic.

Next: validate an attached module/recorded-response peer, add management completion and fresh phone-name handling, then prepare a recoverable single-owner startup candidate for a separately authorized car test. Preserve the distinction between verified software interface, accepted request, terminal reply and audible car output.

## GMarket build integration follow-up

The current `usb-sky-menu/source-local/build.py` now incorporates this client and
the Music controls into the internal GMarket scene, rebuilding its matching
loader and embedded recovery manager. The current GMarket archive includes
the separate development owner runtime. See
`usb-sky-menu/GMarket-v2-candidate/BLUETOOTH-CAPABILITIES.md` and its
`bluetooth-owner-validation.json` for the comparison and tests against that
actual scene. Factory owner startup is still unchanged, so Play/Pause remains
unavailable on a normal factory owner until single-owner hosting is integrated.

