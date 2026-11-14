# Navigation compatibility work in progress

The complete navigation compatibility contract is not implemented or verified.
`runtime/legacy.c` now implements bounded inline COPYDATA admission and the
navigation/media introduction exchange for the original window=false config.
`validate-legacy.py` executes original ARM helper 0x179F0, including its packet
serializer, with destination lookup and OS send boundaries simulated. Its 56
checks establish this exchange only. `run-nav-native.py` also launches the unchanged
original HMA2Navi executable on the original ROM, with its original supporting
DLLs and read-only maps. Its emulator-only UComH endpoint authenticates the
registration HWND against the launched process ID, delivers all three messages,
and requires navigation's own receipt logs for the media handle and ACC-on.
Factory non-navigation processes are checked absent. This passes registration
and introduction only; activation in the main app, lifecycle and navigation
sound/display integration remain pending.

Navigation also depends on the shared voice companion for its structured speech
requests. The dedicated 2,796-byte interface is covered separately in
`NAV-VOICE-NOTES.md`; registration/introduction evidence does not establish
working navigation prompts or permit deleting the voice assets.

`runtime/nav-owner.c` now owns bounded registration queues, fixed expected
process IDs, worker-side HWND authentication and bounded delivery. The native
fixture executes this shared component instead of its previous inline bridge.
Its 58 compiled ARM fault checks cover malformed input, queue overflow, copied
data, wrong process IDs, peer exit/reuse, immediate error capture and timeout
without automatic retry. It rechecks the destination PID before each send,
keeps the last failed payload for evidence, and treats API delivery as submitted.
Unauthenticated ordinary factory packets are unavailable, never forwarded.
This module is prepared for controller integration; the normal app does not
advertise a UComH compatibility window or launch navigation yet. A retained
process handle is now required for every role, including DrFish. The launcher
keeps each borrowed handle open; the bridge checks GetProcessId and a zero-wait
process signal before binding, registration and sending. Exited processes,
failed identity calls and invalid waits cannot grant authority. The native
fixture uses original CreateProcess/OpenProcess handles and closes them only
after admission stops and bridge state is reset. Complete phase-aware launch/
exit lifecycle and production activation are still needed.
These are static anchors for the next controller stage; do not activate takeover
from this document. Original binary hashes are in replacement-contract.json.

* Original LibComm direct sender `0x101008` searches **window class UComH**,
  builds an application packet, and uses WM_COPYDATA with tag 0 and wParam 0.
  The original controller also sets its window title to UComH (`0x13014`).
  The separate GMarketController-v1 command ABI does not satisfy that contract.
  A compatibility endpoint will need bounded copies, explicit recognized
  commands, registered destinations and a worker dispatch path.
* Original controller sends to registered destinations through `0x1CD14` and
  `0x1B844`: COPYDATASTRUCT tag 0, exact packet count and data pointer, WM_COPYDATA
  and wParam 0. A sender's synchronous return is not hardware completion.
* The post-handshake CStateStandBy entry is `0x1612C`. It performs display/window
  setup and starts configured processes. Its own receive branch is `0x1632C`;
  app E0:04/05 requests advance it to another state. It also saves four data
  bytes from E0:14/15 power events. The initial bootstrap does not replace this
  stage, and the short synthetic power event is not evidence for those fields.
* Process registration `0x17D70` and state-specific registration branches
  `0x18EBC`/`0x192F4` carry initialization messages and process readiness. Merely
  launching navigation executables cannot recreate their controller lifecycle.
* Original systemCfg.xml retains PATH_Navi to HMA2Navi.exe and PATH_Drfish to
  DrFish.exe. StandBy also attempts legacy PATH_Sond, which is absent from this
  configuration. Resolve actual configured launch order from the original code
  instead of equating every historical destination with a fitted component.

Next: integrate the authenticated bridge, initial status delivery, subsequent
startup states and NAV/DrFish lifecycle. Then integrate the MIM worker and
navigation sound/display authority with the actual retained binaries. Complete
factory navigation acceptance still requires buttons, prompts, interruptions,
foreground switching, GPS/DR and parked-car evidence.

The passive fixture never opens MIM or forwards hardware commands and is excluded
from the install ZIP. The CE timeout sender uses verified export
`SendMessageTimeout` with flags 0 and a bounded 1000ms worker wait. The first
experiment using flags 2 failed all sends; its failure report and console are
preserved under `nav-native-runs`. No failed send is counted as delivery.
