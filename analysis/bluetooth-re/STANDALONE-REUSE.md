# Reusing the implemented Bluetooth phone features in standalone GMarket

Read-only audit, 2026-10-09. This report adds no application, owner, registry, serial or native-emulator changes. The current implementation supersedes the initial October 8 decompilation report's statement that calls and owner hosting were unimplemented.

## Available work and actual compiled path

The recovered work is in folders, not a verified Bluetooth Git branch. There is no `.git` at `analysis/bluetooth-re`, `analysis/prototypes/bt-owner-bridge`, `usb-sky-menu/source-local` or `usb-sky-menu/source-replacement`. The saved Ghidra project is `analysis/bluetooth-re/projects/AzeraBluetooth.gpr`; recovered C/ARM/metadata are under `corpus/<binary>/functions/`.

The newer working integration is documented in `usb-sky-menu/GMarket-v2-candidate/BT-INTEGRATION.md` and the opening update of `analysis/prototypes/bt-owner-bridge/README.md`. It supplies live saved-phone names/identity checks, discoverability/cancel and PIN, play/pause/stop, dialer, answer/hang-up, DTMF, mic mute, audio transfer and paged saved contacts. Its manager installs/restores the derived owner and ABH proxy; the unchanged supervisor was tested starting exactly one owner in disposable CE storage. Those are real existing implementation pieces, not a proposed re-decompilation task.

Standalone `source-replacement/collector.c` includes `ui/scene.c`. The latter ALREADY contains the full owner client, contacts worker and phone UI inline: protocol include around line1110, client/contacts routines through1267, full menu starting1268. `ui/collector.c` is an unused older scene and must not be used to assess the live build. `ui/bluetooth-owner-client.c` and `ui/bluetooth-menu.c` retain reusable maintained counterparts; avoid adding duplicate definitions into the current inline scene.

The full live menu is hidden by standalone routing: `scene()` first handles nonzero `gm_page`; tap dispatch first calls `gm_page_tap`; title/source/key routes force page2 and an unavailable message. `ui/pages.c` renders page2 Phone tiles as Unavailable and has no phone-tile action handlers. Thus this is a routing/backend adaptation, not missing dialer/contacts source. `source-local/build.py`57..63 is the older integration generator that copies and splices the maintained client/menu into its scene; standalone's currently compiled scene already contains them.

## Reusable interface and guards

`analysis/prototypes/bt-owner-bridge/protocol.h` defines pointer-free 24-byte ABI1 requests to window `AzeraBtOwnerBridge1`, WM_COPYDATA tag41425431. Operations7..9 connect-saved/discoverable/cancel;10..14 answer/hang-up/DTMF/mic/transfer. Dial operation15 uses a separate64-byte inline request, tag41425432: header plus40 number bytes. Requests have monotonic sequences; the owner rejects replay, wrong thread, malformed input, stale phone identity, invalid state and unavailable dependencies. Timeout is unknown and never automatically retried.

Call UI already refreshes actual owner state and requires <=3000ms freshness. Dial is bound to selected identity, allows3..32 digits and optional leading+, and rejects short numbers that the original maps to speed-dial slots. Contacts select/review a number before explicit Call. The owner independently gates dial on idle state255, connected module/phone, no call/voice, matching identity and initialized command/call dependencies; answer requires incoming/waiting4/5; tones/mic/transfer require active0. Request accepted remains separate from observed phone completion.

Contacts worker reads the selected owner's12-digit address, refuses observed journal/WAL, copies bounded PBDB.dat to a private snapshot, opens SQLite only on that copy, queries `PBTABLE_<address>` in bounded four-row pages, validates names/numbers, rechecks identity/address and removes the snapshot. Existing cleanup/fault behavior and column names should be carried forward. It depends on CE APIs plus `\\DiskA\\application\\BT\\sqlite.dll`; it does not call HGAMedia or LibTMU for contact queries. This is saved phonebook data, not proved live synchronization or recent-call UI.

The AB call client itself needs CE window IPC, worker/thread APIs and the owner endpoint; it does not directly depend on OEM LibTMU/LibSound. Music/source and pairing UI still call `bluetooth_source_active()` / `bluetooth_route_idle()`, which consume OEM source/music/call/voice caches disabled or unavailable under AZERA_STANDALONE. Adapt those guards to authenticated fresh standalone source/arbitration plus actual AB state; do not infer idle or connected from endpoint presence. Calls can retain the stronger owner-side state gates.

## Backend dependencies that must be composed

The current backend is a managed derived ORIGINAL Bluetooth service, not a newly implemented Bluetooth stack. `candidate/btNeoP.exe` changes only its HMI.dll import name to ABH.dll; ABH forwards21 HMI functions to `\\DiskA\\Shared\\hmi.dll`, validates original code signatures, and creates the endpoint on the first original HMI GetMessage on the primary thread. Its original controller, parser, module queue and phone service remain required.

Original dependencies, recovered in `corpus`:

* HGaPcomH114D0 opens COM4 and starts its receive/write infrastructure. This owns the Bluetooth module serial link; standalone MIM is a different transport. Do not add a second COM4 owner.
* HGaPcomH11F68 requires a real UComH window before11E68 starts `./DiskA/application/BT/btNeoP.exe`.
* btNeoP30FB8 finds PComH, binds its queue's callback pointers, and registers its window through60E24: a one-byte30 WM_COPYDATA with its window in the tag. The supervisor's PComH dispatcher12538/126EC and outbound120F4 routes are still needed.
* HGaPcomH120F4 sends certain packets to its UComH handle and others to its registered peer. An empty UComH window lets startup occur but cannot perform source/MCU forwarding, registration or status delivery.
* AB owner checks controller globalB5A70, UI pointer+2CCC, command-holder+2CBC/queue capacity, call dependencies+2CC0/+2CE4/+2CD4, and actual module/connection/call/voice bytes before operations.

The existing `supervisor-stub.c` provides ONLY an empty UComH window. `startup-validation.json` explicitly proves endpoint/single-owner/malformed rejection with no MICOM/Parrot replies. It is not a usable standalone UCom backend or connected phone fixture. The managed original-derived service is a feasible independent backend if retaining the OEM Bluetooth service is within the chosen standalone architecture; it removes HGAMedia UI dependence but preserves btNeo/HMI/HGaPcom module logic. If the goal excludes all these OEM services, these algorithms/interfaces remain reusable but their backend must be reimplemented, which is a substantially larger task.

Current `runtime/owners.c` rejects btNeoP and HGaPcomH while attaching standalone MIM. Do not remove that guard generally. A deliberately managed, hash-verified single Bluetooth pair requires a narrow ownership exception plus tested UCom-compatible forwarding through the standalone MIM owner. Original UComH must remain excluded. `runtime/legacy.c` currently implements bounded navigation/media registrations; it does not implement the complete Bluetooth PCom/UCom handshake. `GM_PHONE` exists as an opcode but core argument validation rejects complex commands and its generic32-bit arguments cannot carry the dial payload; do not squeeze telephone numbers into that command.

## Easiest concrete next integration and acceptance gates

1. Route Phone tiles to the existing full menu's Phones/Calls/Contacts pages and keep its timer polling alive. Test absent endpoint, saved-file fallback, bounded keypad/contact selection and honest disabled controls against the ACTUAL standalone scene. This immediately reuses implemented UI without claiming phone readiness.
2. Carry the existing typed AB client/contacts logic into a managed standalone Bluetooth worker. Either preserve its dedicated serial worker with explicit join/close lifetime, or provide an equivalent typed runtime queue; never perform SendMessageTimeout or SQLite while holding gm_lock/on the UI thread. Publish completion only after worker exit/join. Closing/navigation must not leave unjoined work or place a call implicitly.
3. Prove a single managed Bluetooth owner and the minimal authenticated UCom/PCom forwarding with the existing standalone MIM owner, preserving sender process/window identity, bounded copied envelopes and original registration destinations. Deny unknown/duplicate owners and refuse partial startup. Do not silently register the app as the OEM Media notification target without implementing and testing its required receiver semantics.
4. Only enable operations after current endpoint/code hash/thread verification and initialized dependencies, fresh connected/call/voice/selected-identity state, and real module response parsing. Test answer/dial/hang-up/DTMF/mic/transfer acceptance and refusal, timeout unknown/no retry, stale phone switching, owner exit, port disconnect, close/reopen, serial-write failure and source/camera/voice ordering. Native response-peer cases must traverse original COM4 reader/parser/queue rather than directly setting private state.
5. Reuse original ARM/compiled UI tests below, refresh them against the standalone executable and actual source pins, then run serialized original-ROM positive and missing-response fixtures. Global/physical readiness remains false until its broader gates pass. Real phone acknowledgment and speaker/microphone audio remain separate physical proof.

## Existing evidence to preserve and rerun, not reinterpret

* `analysis/prototypes/bt-owner-bridge/validate-calls.py` / `calls-validation.json`: original call dispatcher6DC3C plus actual module formatter verifies ATD, ATA, CHUP, VTS, PMMU and PATR; state/OS/secondary database/UI effects are fixtures. Simulated duplex PCM is not phone/car audio.
* `validate-call-ui.py` / `usb-sky-menu/GMarket-v2-candidate/call-ui-validation.json`: compiled GMarket UI/worker with SQLite/filesystem fixtures, actual SQL against host SQLite and identity/fault tests. Candidate `BluetoothOwner/contacts-abi-validation.json` is additional retained contacts ABI evidence. New standalone executable must be tested independently.
* `validate-management.py`, `validate-homebrew.py`, `validate-serializer.py`: retained selected-phone/discoverability/toggle/name/PIN/timeout and original AT queue contracts.
* `startup-validation.json`: original supervisor, current proxy hash, endpoint, cross-process state and exactly one owner; empty synthetic UComH only.
* `source-local/validate-bluetooth-install.py` and GMarket-v2 `bluetooth-install-validation.json`: recoverable owner/proxy/backup installation and restoration in disposable CE storage. That installer is not yet adopted by standalone manager.
* `analysis/bluetooth-re/contracts.md`, `module-tables.json`, `module-response-callbacks.json`, `database-schema.json`: original address/data contract corpus. Initial integration-status text is historical where contradicted by the newer README/BT-INTEGRATION update.

Disconnect/delete, held-call switching, caller-name display, recent-call presentation, metadata, live phonebook synchronization and physical pairing/audio still have gaps. Existing implemented phone actions should be integrated before repeating their reverse engineering.

## Audit source and artifact hashes

These pins identify the read-only audit inputs, not a new acceptance report. Refresh/check against actual build source manifests when changing integration. SHA256:

| File | SHA256 |
|---|---|
| source-replacement/collector.c | 884104edb93b752193a73183de1ee179f5c6357c80aae2252c34920bc903aa05 |
| source-replacement/ui/scene.c | ccf2e19f7f220866c9c2a1b9dfa7be8533822792bf6aab67a08d70691298a5ff |
| source-replacement/ui/pages.c | 6761743f3e6937c27d2e5bc3964ea5293754ec745f100987158efd4f9a955a78 |
| source-replacement/runtime/owners.c | 515ee3953143aa91823a600c002093159e210ee57dc1c41fb0f86511760e54c3 |
| source-replacement/runtime/ce-runtime.c | 89d34a1c0a3c150b16591f0bcca403e587908ec80b830653d49124fdb74ed059 |
| bt-owner-bridge/owner.c | e27e28966215c9a2884ff876ae68cd35afb6d73bc7ef96263ca2b08b0a480bb9 |
| bt-owner-bridge/protocol.h | 125b7d838730829747f93070ab40d1194176da5ea309c80b63e09c1ddb8c8218 |
| bt-owner-bridge/candidate/ABH.dll | 0600d98b76f0f13820383ecf3003728c09bc5b7832f7af3caf866104759fa9be |
| bt-owner-bridge/candidate/btNeoP.exe | 4f22e1d51327393a0a9417456fa3e3dcbeb7874aadc598644d46e2978049c1e6 |
| bt-owner-bridge/validate-calls.py | ef565e9e131aedfe5eacfe45a924143c86f468769d397cab62f1e4a351c55c3b |
| bt-owner-bridge/validate-call-ui.py | dda0f913dc82ab0c4587d892db8995444666c36f8066a20bd61a5ae4ee24f1e8 |

`source-replacement` paths are relative to usb-sky-menu; `bt-owner-bridge` paths are relative to analysis/prototypes. Original btNeoP SHA865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b remains distinct from the derived import-name variant. Historical passing reports must be checked for current producer/source/executable pins before being package gates.
