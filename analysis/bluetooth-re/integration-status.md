# Integration decision and next evidence

Follow-up update: a derived owner HMI proxy now provides a verified CE-process endpoint. See `analysis/prototypes/bt-owner-bridge/README.md` for the implementation, actual native IPC evidence, Homebrew Play/Pause candidate and emulated PCM tests. Saved-connect/discoverability have guarded request APIs; full pairing completion, disconnect/delete, calls and physical audio are still unresolved. The assessment below is the initial decompilation result and is superseded on the owner-hosting question.

Offline decompilation/export is complete for the selected available applications and dependencies, subject to the explicit coverage limits. Feature recovery is substantial but incomplete. No new device candidate was built because the newly recovered actions do not yet have a safe callable interface from HGAMedia. Existing source selection, previous/next and saved-phone display remain the Homebrew baseline. No claim of full Bluetooth functionality is made.

| Feature | Contract evidence | Homebrew boundary | Current result |
|---|---|---|---|
| Source request | Original builder and software route | Existing PComh sender | Already implemented; speaker/source result needs car evidence |
| Previous/next | Original handler; all payloads checked | Existing C9/52 | Already implemented; phone result needs car evidence |
| Play/pause/stop | Private streaming operation; toggle/gates ARM-tested | No independent external request established | Recovered, not implemented |
| Live service state | Original notifications and record layout | Private owner memory; public cache insufficiently typed | Recovered writes; fresh observable API missing |
| Saved devices | Exact backup parser and private record layout | Existing read-only backup display | Already implemented; not live connection |
| Pair/connect/delete | Private UI/modal/state machines and module forms | No verified arbitrary-device external completion contract | Incomplete interface; not implemented |
| Call controls | Private operations and external call/UI paths | Public state/preconditions/acknowledgements unresolved | Recovered candidates; not implemented |
| Contacts/history | Offline schemas/counts/integrity | Fresh, safely locked owner snapshot missing | Offline inspection complete |
| Song metadata | Module tables/callbacks reviewed | No query interface established | Unresolved |

## Owner-hosted adapter feasibility

An adapter in the Bluetooth owner could expose operations 1–5 and snapshots while preserving the OEM serial owner. A DLL injected into HGAMedia cannot simply call btNeo virtual addresses: globals, controller pointers and callbacks belong to another process. Existing `PerformCallBack4`/`MapPtrToProcess`/`SetProcPermissions` exports do not prove a supported hosting path or kernel ABI. The full btNeo/HGa corpus did not reveal a MatMessage extension loader analogous to HGAMedia's existing hook.

Decision: do not make a guessed cross-process callback or second COM4 connection a production dependency. An adapter remains a conditional development path, with these unresolved requirements:

1. Establish an owner-hosting mechanism that works on the recovered CE build. Audit the exact CE kernel callback dispatcher and caller restrictions, or a genuine factory plugin/loader. This is further offline implementation research, not merely a car test.
2. Recover the callback descriptor ABI, caller/target memory marshalling and permissions from that build. Resolve owner controller identity through a verified initialization path, not guessed global pointers supplied by HGAMedia.
3. Dispatch operations on the correct OEM event thread with busy/initialization checks. Keep API operations explicit, validate lengths/values, and return requested/accepted/rejected separately from observed state.
4. Export bounded snapshots (selected identity, numerical service states, playback/call state) through a separate request/reply endpoint. Do not replace factory Media notification registration.
5. Prototype in an isolated harness before a separately prepared device diagnostic. An original process image under Unicorn can test private branches but cannot certify CE process/thread semantics.

Further offline work can continue on this hosting/ABI question and call parser typing. Hardware is indispensable for physical audio and actual CE behavior, but it is not the only outstanding work. This execution provides the full function corpus and recovered contracts needed to undertake that work without repeating decompilation.

## Minimal bounded car collection for the existing candidate

Use the existing recovery/launcher procedure. Nothing in this execution installs the candidate. Do not test new private callbacks, pairing deletion, or calls as part of this baseline collection.

1. Record OEM baseline with the same phone/player: source, visible connected phone, player activity and audible output.
2. With USB inserted, run radio -> Homebrew Bluetooth source request -> radio. Save timestamped Homebrew route/state logs and note when audio actually changes.
3. With known Bluetooth audio already playing, press previous and next once each; record track change and result time. Repeat once disconnected to observe rejection.
4. Close/reopen Homebrew, verify camera priority and normal factory UI recovery. Preserve output logs and phone/player observations together.

Log collection needs an observation at the genuine synchronous receive path if packet confirmation is required. The existing GetMessage hook does not see synchronous WM_COPYDATA. Do not redirect factory window registrations to capture it. If extra receive instrumentation is needed, first audit/build that observer against the exact Media hook and preserve chaining; it was not silently added here.

For each request separate: sender return, OEM source response, fresh public/cache state, remote phone response and audible result. Failure to observe a callback with the current logger is not proof the packet never arrived. Call testing and destructive saved-device actions require an intentionally arranged later test after their interface is implemented.
