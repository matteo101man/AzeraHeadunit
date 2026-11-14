# Bluetooth/phone decompilation and Homebrew integration plan

Prepared 2026-10-08. This turn is planning only, at the owner's request. No new decompilation, firmware changes, deployment, or car commands have been performed. Execute after the owner switches models and asks to proceed.

## Objective and definition of complete

Recover a searchable, address-linked decompilation of the available native Bluetooth/phone application and its relevant dependencies. Use it to implement reliable Homebrew music and phone controls through the existing OEM owners. Exact original source, original variable names, and a recompilable OEM application are not guaranteed. Complete function export is a coverage goal, not proof every decompiled function is correct. Module/MICOM firmware and physical audio behavior are separate boundaries.

Track separately: (1) decompilation coverage, (2) verified interface coverage, (3) Homebrew implementation, (4) actual car verification. Never collapse these into one success flag.

## Starting evidence and precedence

Read these first, then check actual current source/build inputs. Older version notes are historical; reconcile contradictions with address-linked evidence and current code.

- `analysis/capabilities/bt-source-sender-new.md`
- `analysis/capabilities/bt-controller-route-new.md`
- `analysis/prototypes/bt-route-proof/README.md` and its original-request/notification reports
- `usb-sky-menu/bluetooth-routing-verification-status.json`
- `analysis/capabilities/bluetooth-phone-management-contracts.md`
- `analysis/capabilities/bluetooth-saved-phones-external-controls.md`
- `analysis/capabilities/bluetooth-owner-callback-feasibility.md`
- `analysis/capabilities/bluetooth-metadata.md`
- `analysis/capabilities/bluetooth-car-test-logging-audit.md`
- `analysis/capabilities/bluetooth-car-log-20261007.md`, `bluetooth-car-feedback-20261007.md`, `bluetooth-skip-car-20261007.md`
- `Azera-Safe-Launcher-Handoff.md` and the latest preserved car results.

Established baseline:

- The application is native Windows CE ARM, not an APK or managed .NET app.
- `btNeoP.exe` SHA256: `865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b`. No exported reusable Bluetooth API. Homebrew executes in HGAMedia; Bluetooth controllers live in another process.
- HGaPcomH owns COM4. Keep that owner and the existing notification registrations.
- Previous/next `C9 02 52 00/01` have original-code evidence; queue/send success is not phone acknowledgement.
- The newer original-ARM route proof establishes builder `0x77EB8` -> `C9 01 01` -> PComh -> UComH -> MICOM write. It supersedes the older claim that no original source-request builder was found. Its factory touch origin and physical result remain unproved.
- Incoming `E0 02 14 C9` and resulting OEM `E0 02 04 C9` acknowledgement are distinct from the outbound request. Authority 32 is an outcome, not a selector.
- Saved phone parsing exists: exact 760-byte backup, five maximum 0x5C-byte records, UTF-8 name at +0x17 with 33-byte capacity. Saved identity is not current connection.
- Full selected-phone connection/pairing, explicit remote play/pause, and song metadata remain unresolved in the reviewed status record. Physical audio routing is unverified.

## Phase 1 — Establish reproducible inputs and the actual app baseline

1. Check applicable AGENTS.md files and current changes before editing. Determine the current shipped/candidate build from manifests and build scripts; do not choose the highest version number by assumption.
2. Inventory and hash originals under `My Device/DiskA/application/BT`: btNeoP.exe, HGaPcomH.exe, BTDB.dll, sqlite.dll. Inventory relevant AV binaries HGAMedia.exe, LibTMU.dll, LibSystem.dll, LibSound.dll, LibComm.dll; application/UComH_New.exe; Shared/hmi.dll and osapi.dll. Follow additional dependencies only when a call path requires them.
3. Reuse `analysis/pe-inventory.json`, disassemblies, refs, strings, and existing ARM harnesses. Record preferred image base, architecture, ARM/Thumb mode, sections, imports/ordinals, hashes and any differences among backup copies.
4. Inspect current integration in `usb-sky-menu/source-safe-scene/`: bluetooth-routing.c, bluetooth-menu.c, bluetooth-diagnostics.c, oem-status-observer.c, status-refresh.c, plugin.c, prepare.py and build-plugin.py. Follow generated-source dependencies before deciding which file to edit.
5. Create `analysis/bluetooth-re/` with manifest.json, progress.md and a feature/evidence matrix. Keep originals read-only and all derived artifacts separate.

Exit: unambiguous input set and app target; implemented, verified, inferred and unknown features identified separately.

## Phase 2 — Full reproducible decompilation corpus

Use Ghidra headless for repeatable bulk export, or reuse an existing suitable analysis project if present. Check actual installed tools and skill tool-index; no tool availability was established during planning. If downloading is necessary, verify current official release/documentation at execution time.

1. Import btNeoP and HGaPcomH with the correct CE ARM image layout. Add BTDB and relevant dependencies. Resolve CE ordinals against the recovered original DLL exports, not desktop Windows assumptions.
2. Export every discovered function: pseudocode, assembly, original VA/RVA, callers/callees, string/data references, and decompiler warnings. Export imports, exports, scene/vtable/dispatch tables and function index separately. Keep one function per file or bounded modules to support small model context windows.
3. Audit discovery using executable sections, entrypoints, branch targets, function pointers, .pdata and known addresses. Distinguish unwind records from real callback references. Validate Thumb transitions and code/data boundaries. List unanalysed ranges, failed functions, unresolved indirect calls and reasons; never equate export count with complete recovery.
4. Recover types/structures incrementally and rename evidence-backed functions. Preserve original addresses beside every name. Re-export after type corrections.
5. Deeply annotate BT logic; export dependencies broadly but only deeply analyse relevant paths. Do not spend integration time naming unrelated drawing routines.

Deliver: analysis project, reproducible export script, address-indexed corpus, coverage report and failure list. A second execution should reproduce the export inventory for the same input hashes/tool version.

## Phase 3 — Recover complete feature contracts, end to end

For each feature trace UI action -> controller -> queue -> serializer -> IPC/serial owner; then response parser -> state update -> notification -> UI. Capture exact argument types, lengths, ownership, locking/thread, initialization, capability checks, timeout/error and cancellation behavior. Separate internal module IDs from external device/function packets.

Work in this order:

1. **Source and live state:** finish current route implementation audit, trace PhoneMusic scene 12 (creator 0x12748), identify actual selection origin, distinguish HFP connection, streaming connection, playback state and selected audio source. Identify a fresh observation path available to Homebrew.
2. **Music controls:** previous/next regression, explicit play/pause/stop semantics, capability checks and confirmations. Seed addresses: 0x69770, 0x66734, 0x88B04, 0x88924, 0x914AC and command table 0xA2F98. Do not label mute/unmute as remote pause/play.
3. **Phone management:** enumerate, pair/cancel, select/connect, disconnect, reconnect, delete and failure handling. Seed 0x43880, 0x82514, 0x69408, 0x6D59C; distinguish persisted records from live identity. Decode confirmations as well as requests. Do not write bt_backup.dat to emulate management.
4. **Calls:** dial, answer, reject, hang up, DTMF, mic mute and handset transfer; incoming/outgoing/active/ended states, caller identity, call-audio priority and music resumption. No live call is part of offline execution.
5. **Contacts/history:** BTDB types/schema and lifecycle, encoding, pagination, synchronization status and file locking. Begin with offline copied databases; do not assume direct live database access is safe or sufficient.
6. **Metadata:** follow complete module response parsing, supported query/event tables and capability negotiation for title/artist/album/duration/position. Classify absent interface as unresolved unless stronger evidence proves unsupported. If a phone-side companion is needed, document it as a separate design option, not fabricated OEM metadata.

Each feature produces a concise contract sheet with binary hash, addresses, evidence paths, packet examples, state transitions, public reachability and remaining unknowns. Avoid re-investigating already rejected candidates unless new evidence changes their interpretation.

## Phase 4 — Choose the usable integration boundary

Prefer, in order: existing exported APIs/current notifications; proven OEM IPC with a real request/response contract; a separately validated owner-hosted adapter only if the first two cannot expose required functionality.

A decompiled private function is not an external API. If an adapter is necessary, first establish whether it can run in the right process/thread, marshal data, handle lifetimes and leave OEM startup intact. The existing PerformCallBack4 export alone does not establish any of these. Complete an offline feasibility decision and isolated prototype before production integration; document precisely what requires a later device experiment. Do not make an unproved callback mechanism a release dependency.

Preserve single COM4 ownership and factory registration. A second Bluetooth stack, guessed module commands, arbitrary process pointers and cached-state writes do not solve interoperability. Do not redirect the factory Media handle to collect notifications.

Exit: each requested feature has a proven callable/observable contract, or a precise blocker and next evidence acquisition step. Continue independent offline features when one path is blocked.

## Phase 5 — Validate and integrate in small slices

1. Extend the existing original-ARM harnesses for newly recovered serialization and response paths. Use outputs of original builders as downstream inputs. Mark mocked OS/module endpoints and synthetic replies explicitly.
2. Validate malformed/short messages, disconnected phone, unavailable owner, busy call, unsupported control, stale notification, timeout, repeated click, reconnect and owner restart as relevant. Test behavior rather than merely copying implementation assertions.
3. Add a small backend API to the current Homebrew target; expose unknown/requested/confirmed/failed states and keep saved phones distinct from the live device. Keep callbacks and UI work bounded; follow existing background-read/logging patterns.
4. Integrate source/live state and transport first, then phone management, then calls/contacts, then metadata if supported. Keep unresolved actions honestly unavailable with a useful explanation.
5. Run relevant existing ARM validations, native CE import resolution and native integration checks. An emulated Parrot/MICOM peer can exercise states but cannot certify physical audio or phone behavior. Do not build a large module simulator as a prerequisite unless a specific blocked test needs it.
6. Package a separate candidate with exact source/build provenance and hashes. Update capability/status documents without rewriting historical evidence or claiming car verification.

## Phase 6 — Minimal decisive car validation

Prepare a bounded test package and a short procedure, then obtain actual owner-run results. Preserve the existing recovery/launcher constraints; offline completion does not authorize silently installing or flashing the unit.

- Capture factory baseline and Homebrew transitions with the same phone/player: radio -> Bluetooth -> radio, with USB inserted; verify actual speaker audio and next/previous/play/pause.
- Test disconnected/no saved phone, selected-phone connection, reconnect, pairing/cancel, and any intentionally requested deletion on a test entry.
- If call controls are implemented, arrange a user-approved test call; verify both directions of audio, answer/hangup and music resumption. Never auto-dial from a validation script.
- Check real title/artist changes if implemented, and contact/history synchronization if implemented.
- Check camera/display priority, close/reopen and normal restart; log failures without forcing foreground ownership.
- Use timestamped bounded observations of actual OEM receive paths. The MatMessage GetMessage hook alone misses synchronous WM_COPYDATA. Existing state logs may be insufficient; specify exactly which extra observation is needed and verify that mechanism offline first.

Physical acceptance requires real source response, consistent live state and audible output. A send return value, local authority setter, synthetic controller ACK or saved phone name is insufficient.

## Execution discipline for a lighter model

Work sequentially in bounded feature batches. After each batch update progress.md with completed files, commands/results, evidence addresses, uncertainties and the exact next action. Read the index and relevant function slice rather than loading the entire corpus. Preserve all unrelated work. No new subagents are requested by this plan.

Suggested progress columns: feature; corpus coverage; contract confidence; accessible from Homebrew; implemented; original-ARM tested; native-CE tested; car tested; blocker.

Do not stop after generating pseudocode or after repeating that the process boundary exists. Exhaust the relevant reachable contracts, make the integration feasibility decision, and implement verified paths. If hardware evidence is indispensable, finish independent offline work and deliver the exact minimal collection procedure. Never fill a missing contract with a guessed opcode.

## Handoff prompt

Execute `analysis/capabilities/bluetooth-full-decompilation-plan.md`. Begin with Phase 1 and continue through the offline decompilation, contract recovery, integration and validation work that the evidence supports. Reuse existing findings and distinguish newer route proof from obsolete notes. Maintain `analysis/bluetooth-re/progress.md` for resumability. Preserve OEM files and COM4 ownership. Do not deploy to the headunit or generate live calls. Report concrete hardware-only blockers and prepare the minimal test procedure when reached. Do not claim full Bluetooth functionality until the physical acceptance criteria are met.
