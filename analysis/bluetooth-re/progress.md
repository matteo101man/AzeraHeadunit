# Bluetooth reverse engineering progress

## Follow-up: owner interface implemented

The owner-hosting blocker below was subsequently resolved for an isolated candidate using a hash-gated HMI import proxy. See `analysis/prototypes/bt-owner-bridge/README.md`: actual CE loading/primary-thread endpoint and cross-process IPC verified; original playback/module formatting and guarded saved-connect/discoverability request paths ARM-tested; simulated PCM audio generated. Homebrew Play/Pause added to a separate scene candidate. Full phone management/calls, module completion and car deployment/audio remain incomplete. The previous phase summary below records the initial decompilation execution.

Executed 2026-10-08 under the owner's instruction to execute the decompilation plan. Single agent; no delegation, deployment, live call or original file mutation.

## Completed

1. Identified current generated Homebrew target `usb-sky-menu/source-safe-scene`, input fragments and build scripts. Read existing route, skip, saved-device, metadata and callback evidence. No applicable project AGENTS.md found; workspace is not Git.
2. Inventoried and hashed 13 originals, including additional entrypoint dependency ewclass.dll. Captured PE layouts, imports, exports, exact CE ordinal resolution and packed unwind seeds.
3. Downloaded official portable Ghidra 12.1.4 and verified published SHA256 `ddac49f903da9d5bac833e5cc79395098b9c33cfd3279be5f31bd00387d2d4db`. Java 21 used. Saved project and repeatable scripts.
4. Exported 10,725 functions with pseudocode, assembly and metadata; 3,291 in btNeoP. Zero failed exports and zero missing recorded unwind entries. Warnings, indirect calls and unclassified executable gaps remain recorded. Repaired initial seeding/overlap and script compilation errors; final reports supersede intermediate logs.
5. Restored variadic command-builder signature; separated call references from entry/data references; extracted 146 command forms, 92 response forms and response callback registry.
6. Traced factory playback toggle, service state, external dispatch families, call candidates, contacts/history schema and metadata candidates. Wrote `contracts.md` with addresses and limits.
7. Executed 11 original ARM playback/service cases and 512 dispatch/navigation cases; all passed. Repeated btNeo export matches addresses/names/body sizes. Verified original hashes and per-function artifact membership with `summarize.py`.
8. Finished integration matrix, bounded car collection procedure and formal report. Existing Homebrew candidate unchanged because additional control APIs are not established.

## Corrections

- Profile +41/+43 change on service notifications; saved zeros do not establish absent remote-control capability. Supported-service bytes are a separate array.
- C9/52 accepts only 0 previous and 1 next. Factory play/pause is private owner logic.
- Incoming-call export names conceal UI/cache/source flows; PMST and outbound song tags are not demonstrated Bluetooth metadata getters.
- D17/public “music state” interpretation needs further typing; numerical service state is independent. Historical logs are not new proof.

## Remaining work and exact next action

Phase 1 inventory and Phase 2 corpus are complete for selected available inputs, with documented limits. Phase 3 feature contracts are partial. Phase 4 identifies a conditional owner adapter but does not establish its hosting mechanism. Phase 5 validates recovered paths without adding a production backend. Phase 6 procedure is prepared; hardware results absent.

Next offline action: audit the recovered CE kernel PerformCallBack4 dispatcher, descriptor ABI and caller restrictions against `bluetooth-owner-callback-feasibility.md`; determine a real owner-hosting/event-thread mechanism. Resolve PIND field typing/public BTStatus before revising connection semantics. Use `query.py` and function slices.

Next hardware action for the existing candidate: collect source/audio and previous/next results using `integration-status.md`. Hardware collection does not substitute for outstanding adapter implementation research. Do not claim full Homebrew Bluetooth functionality.
