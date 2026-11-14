# Current status: October 7, 2026

The historical prototype below is superseded by `../nuance-listener` for production and `../nuance-offline` for original-engine evidence. Complete RealSpeak fonts are now present. Exact Hey Jarvis recognition and wake/stop command, pause/resume/clean shutdown succeed in original CE with synthetic PCM. CreateDialog must precede slot reset/add/commit; the old bridge below used the wrong order and is not shipped. See the root Azera-Safe-Launcher-Handoff.md. Human/cabin microphone validation remains pending.

---

# Isolated factory-Nuance wake-dialog prototype

Status: **native private PAK and empty PPL creation succeed. Prompt setup fails because installed RealSpeak requests the absent DiskA2 voice-font file `\DiskA2\ASR_DB\RealSpeakSolov4\speech\components\ps_vf_samanthaslow_dri40s_vssq5_f22.dat`.** A guarded private trace sees the exact DATA.FILE request, stripped fopen path, and NULL fopen return. TTSEG returns80606003, RSSolo masks80000003, and SpeechPAK propagates87602003. Other voice resources and the acoustic model open successfully. CNC/dialog initialization and actual wake recognition remain unproved. Tests use no microphone, speaker, OEM IPC or original developer handle.

The decoded public SpeechPAK API has no ASR-only/sample-rate setter export. Empty PPL skips rate setup; nonempty PPL unconditionally initializes the TTS interface. CNC's output interface rejects the resulting zero rate before invoking its Open callback. A direct lower-level VoCon initializer would require separately proved ABI and context integration; it is not currently a validated workaround. The missing original DiskA2 asset must not be replaced by dummy data or bypassed error statuses.

## A concrete route using existing grammar

The installed `Gen20utf8lew2config.txt` contains `[LineSelUser]`, maps `>s.line_userselection<` to 153, and loads `[CtxLineSelUser]` from the existing `utf8lew2LineSelUser.ctx`, with modifiable slot IDs 65536/65537. The context is present (912 bytes). `[s.line_userselection]` uses `lex_cnc` with terminal splitting; the config includes the installed English G2P models. Therefore a separately initialized CNC developer can potentially reuse this grammar and replace only its own dynamic slot with “hey jarvis”, avoiding a new grammar compiler. That potential is not a recognition result yet.

Original VoiceHandler VA 0x42A50–0x42A74 updates this exact slot. Converter 0x42EAC takes N UTF-8 names and allocates an alternating uppercase/lowercase pointer array (2N pointers). For five names, the original calls `lhs_pakDevAddWordsToSlot(developer, "s.line_userselection", pointers, 10)`. The installed API therefore supports real dynamic vocabulary in that slot. `bridge.c` uses two pointers for one phrase, commits changes, creates `LineSelUser`, runs the dialog, and accepts only semantic choice `>s.line_userselection<` plus exactly one borrowed slot string equal to “hey jarvis” or “HEY JARVIS”. It rejects other commands, extra words and multiple/empty values. Cleanup closes result and dialog on all applicable paths. It never initializes or discovers an OEM handle; the caller must provide a privately created developer and attest ownership.

## Decoded public ARM32 ABI

All functions use ARM integer registers/stack and return integer status (0 indicates success in original callers):

```c
int lhs_CreateSpeechPAK(
    const void *config_bin, unsigned config_bytes,
    const void *profile_bin, unsigned profile_bytes,
    const void *dsm_bin, unsigned dsm_bytes,
    const void *persistence_callbacks_28,
    const void *audioin_callbacks_36,
    const void *audioout_callbacks_36,
    void *reserved_null, void **out_pak);
int lhs_pakCreateCnc(void *pak, const void *prompts_bin,
    unsigned prompts_bytes, const void *callbacks_16,
    const void *callbacks_24, const void *callbacks_12,
    void **out_cnc_developer);
int lhs_pakDevAddWordsToSlot(void *developer, const char *slot,
    const char **word_pointers, unsigned pointer_count);
int lhs_pakDevCreateDialog(void *developer, const char *dialog_name,
    void **out_dialog);
int lhs_pakDlgRun(void *wrapped_dialog);
int lhs_pakDlgCreateResult(void *wrapped_dialog, void **out_result);
int lhs_pakResBorrowUserChoice(void *result, const char **out_choice);
int lhs_pakResBorrowSlotStringValue(void *result, const char *slot,
    const char ***out_borrowed_strings, unsigned *out_count);
int lhs_pakResClose(void **result);
int lhs_pakDlgClose(void **dialog);
```

Constructor file-buffer order is traced in VoiceHandler 0x44BF4–0x44C64 and 0x44F50–0x44F94, with an independent matching MainApplic constructor at 0x131A4–0x131EC. Config/prompts are loaded binary buffers, not filenames passed to these APIs. Profiles/DSM are loaded from user-state paths in the factory app; a standalone probe must use separate private/empty supported state, never the original mutable instance. Result slot output is a borrowed **array of string pointers**, as confirmed by original VoiceHandler 0x4649C–0x464C8 reading the first pointer before copying its string. Consume results before closing the result object.

## Constructor callback-layout evidence

Fields are 32-bit words and each structure begins with its byte size:

| Structure passed to constructor | Factory object offset | Layout and original function addresses |
|---|---:|---|
| Persistence/general callbacks | +0xFC | size28; +4 context pointer to object+0x118; functions at +8/+12/+16/+20/+24: 0x480EC, 0x47E6C, 0x47F08, 0x47FB8, 0x4809C. |
| Audio input callbacks | +0x3C | size36; +4 handle-storage/context object+0x34; Open 0x41310; Close 0x41330; Start 0x41348; GetFrame 0x4143C; ReturnFrame 0x41468; HasFrame 0x41484; Stop 0x413C4. |
| Audio output callbacks | +0x60 | size36; +4 storage/context object+0x38; successive callbacks: 0x41128, 0x41130, 0x41138, 0x4121C, 0x411DC, 0x41190, 0x41214. Factory output opens device1/22000Hz; a silent offline probe must not open it. |
| CNC callbacks | +0xD4 | size16; +4 context object+0x120; +8 0x41700; +12 0x418B0. |
| CNC auxiliary callbacks | +0xE4 | size24; +4 context object+0x120; callbacks 0x41918, 0x4197C, 0x419CC, 0x48218. |
| CNC auxiliary callbacks | +0xC8 | size12; +4 context object+0x120; +8 NULL. |

Persistence callbacks call file functions and read/write factory user-state buffers. CNC callbacks can message the factory VoiceHandler. **Do not reuse the original addresses or their state:** they are process-local code coupled to OEM context, including mutable files and route messages. The isolated initialization helper now replaces these with private adapters: bounded in-memory DSM/profile updates, absent optional lex cache, discarded lex saves, and quiet CNC notifications. It invokes only its separately created instance. Native runtime proof is still pending.

The original mic wrapper forwards sample-rate supplied by SpeechPAK and opens WAVE_MAPPER using mono16 PCM. The installed recognizer model config specifies16000Hz. An offline adapter must supply actual PCM frames at that rate with correct end-of-stream semantics; it must not grab the factory microphone or report energy spikes as recognized words.

## Test evidence

Run from workspace:

```
python analysis/capabilities/nuance-wrapper-abi-probe.py
python analysis/prototypes/nuance-wake/validate.py
```

The first executes original `speechpak_hyundai_api.dll` ARM wrapper instructions with explicit fake vtables to verify five ABI/marshalling/error cases. Its constructor case deliberately fails at the internal engine constructor and verifies cleanup/status propagation. **It does not initialize the model.**

The second builds `bridge.c` as an ARM ELF and verifies twelve API-result fixtures, including exact phrases, wrong semantic choice, extra words, zero/multiple results, unknown ownership and cleanup errors. These tests validate bridge behavior, not acoustic recognition or false-wake rate. `validation.json` and `nuance-wrapper-abi-results.json` state that scope explicitly.

## Exact remaining work

1. Run the built initialization-only helper in a disposable native CE runtime. Callback layout and consumed argument semantics are now decoded and private adapters are implemented; exact recognizer behavior at offline EOF remains to be proved separately.
2. Load installed config/prompts/model/LineSelUser context read-only, establish DLL initialization/model availability and successful independent CNC creation. The binary config contains absolute `/DiskA/Application/ASR/Nuance/SpeechPak/...` paths as well as producer metadata relative paths. Preserve the on-device paths; host/offline probing needs an equivalent filesystem view and correct working directory rather than rewriting originals.
3. Confirm the engine accepts the dynamic phrase, then feed consented offline PCM and require genuine semantic/slot output. Measure rejection of silence/noise/music; the fixture tests above cannot supply that evidence.
4. Only after model/results proof, add bounded microphone coexistence and call/VUI guards, followed by a real car test. Recognition callbacks can then notify Homebrew directly from the private instance, without hijacking the OEM Voice registration. The v8 bubble must remain preview-only until these steps pass.

## Initialization-only helper and additional tests

`init-probe.c` / `build-output/NuanceInitProbe.exe` open config/prompts and optional profile/DSM buffers with GENERIC_READ, share-read/write, OPEN_EXISTING. They never open original assets for writes. They dynamically load installed SpeechPAK, create a **private** PAK/CNC, modify only that private slot, commit it and create `LineSelUser`, then close all private handles. No DlgRun or acoustic result is requested yet. Silence exists only as private input-adapter backing memory; no microphone is opened. Quiet output callbacks never open the speakers. No factory window messages or communication registration are used.

The original general callbacks are now identified (see `analysis/tests/nuance-general-callback-abi.md`): DSM/profile SAVE(user,totalBytes,firstChunk,data,chunkBytes); lex LOAD(user,name,&outData); lex SAVE(user,name,totalBytes,firstChunk,chunkBytes,data); RELEASE ignores incoming arguments. Private DSM/profile writes go only to bounded RAM. Private lex-load returns NULL with status0, matching the original missing-optional-cache behavior; lex-save is discarded, release does nothing. No `.ddg2pcash` file is created. The original loader has a dangling-pointer short-read defect; the private asset reader does not expose short reads to the engine.

`offline-audio.c` implements the 36-byte input table: Open(ctx,rate), Close/Start/Stop(ctx), GetFrame(ctx,&PCM,&samples), ReturnFrame(ctx,PCM), HasFrame(ctx)->bool. Original wrapper 0x4143C is executed in tests to prove output argument order. The adapter accepts only16000Hz, borrows at most320samples/frame, verifies returned pointer, and has bounded memory/EOF behavior. Engine interpretation of EOF is not yet tested; a future dialog runner needs a cancellation timeout.

Additional commands:

```
python analysis/prototypes/nuance-wake/validate-audio.py
python analysis/prototypes/nuance-wake/build-init.py
python analysis/prototypes/nuance-wake/validate-init.py
```

Eleven ARM adapter/ABI tests and twenty packaged-helper API-fixture cases augment the earlier17, for48 total. Two original input-bridge fixtures additionally prove handle-cell semantics, bringing the scoped total to50. Five additional cases identify each dependency-load failure. The three additional cases execute the packaged entry point and verify its first diagnostic marker, worker-creation failure, and timeout termination confined to the private worker process. The helper has a private60-second worker deadline (the initial runs used15seconds) and exits its own process on timeout. It prints `NuanceInitProbe stage=XXXXXXXX status=XXXXXXXX callback_errors=N` through OutputDebugStringW: stage3 PAK creation,4 CNC creation,6 add words,7 commit,8 dialog creation,99 timeout. Only stage8/status0 demonstrates the entire initialization path, and only when produced by the actual installed engine rather than fixtures. The helper remains excluded from the car package.

Two parent-supplied PCM fixtures, `fixtures/hey-jarvis-synthetic.wav` and `fixtures/unrelated-synthetic.wav`, were generated with Microsoft David Desktop TTS as signed16 mono16000Hz. Preserve them for later offline smoke tests; they contain no microphone recording and cannot demonstrate human wake accuracy or cabin-noise rejection.

The initialization helper now writes bounded UTF-16 diagnostic stage lines exclusively to the disposable runtime path `\DiskA\__homebrew_test\NuanceInitProbe.txt`; its entry overwrites only that helper-owned diagnostic, then subsequent writes append and flush. Tests constrain all write handles to that exact path and keep installed assets read-only. Stage1 is recorded before asset reads and constructor stages before and after calls, so native hangs can be located even if OutputDebugString is silent. The first35-second and diagnostic-enabled65-second wall-clock emulator attempts reported autorun success but produced no helper stage evidence. Inspection found a concrete loader defect: the helper imported GetProcAddress and ExitProcess by name, neither of which exists in the recovered original COREDLL export table. It now imports GetProcAddressW (ordinal530) and ExitThread (ordinal6). A timeout resolves the private worker process via GetProcessIdOfThread, opens that process with terminate access, and calls TerminateProcess; it never targets the OEM Voice process. The builder now rejects any named import absent from original COREDLL and writes its report to init-build-validation.json. All19 current named imports exist in the recovered DLL. A native retry of this corrected build is pending; the prior attempts prove no engine/model initialization. The import-corrected native run reached entry, read config/prompts, and failed LoadLibraryW at stage2/status2 before any constructor. All cross-module imported symbols in the supplied SpeechPAK dependency graph match the original export tables. The current helper therefore explicitly preloads dependencies through absolute installed paths in dependency order: vocon3200rsrc (stage0x21), comrsrc (0x22), combrk (0x23), rssoloapi (0x24), vocon3200api (0x25), then speechpak_hyundai_api (stage2). Failures log the immediate GetLastError as os_error; handles are freed in reverse order. This tests the suspected CE search-path issue without changing OEM registry or firmware files. SHA256 of the current9728-byte executable: 1d523962ba0ebf40dcd6cf46002f020221561bf23f9a14d5193d9122a12fdc46. Native retry pending.

Additional frame-format anchor: original SpeechPAK 0x1000BCE8 checks returned sample count, 0x1000BCF4 doubles it, and 0x1000BD10 passes PCM pointer and byte count to `lhs_asrAudioSourceSupplyData`. Its low-level recognizer handle occupies two register words; the private bridge intentionally uses the decoded SpeechPAK APIs instead of guessing the lower-level handle schema. A zero frame count skips audio supply; it does not by itself establish a completed recognition or guaranteed engine EOF exit.

## Native private PAK evidence and current CNC failure

The parent-owned corrected preload run (`azera-nuance-private-init-preload-boot.log`, lines711-715; copied `native-init-stage-log.txt`) loads all five dependencies and SpeechPAK, then actual `lhs_CreateSpeechPAK` returns0. Actual `lhs_pakCreateCnc` returns0x87602001 at stage4. This proves private PAK object creation, not complete acoustic-model or dialog readiness. No DlgRun, semantic result, microphone or wake notification occurs.

The seven-argument CreateCnc wrapper at0x100045FC preserves the same ordering used by OEM Voice0x450B0-0x450DC. Error0x87602001 has several original internal sources: callback nonzero at0x10027A30-0x10027A44, CreateThread failure at0x10020DAC-0x10020DD0, and other system-operation failures. The error alone therefore cannot identify a bad callback or missing file. Current instrumentation records private input callback ID/argument/result; Open still rejects all rates except verified16000Hz. This diagnostic preserves existing adapter semantics and adds no hardware access. A native diagnostic retry is pending.

## Corrected actual input callback ABI

The callback-trace native run proved Open receives16000Hz but our original direct-state adapter returned1. The cause is now decoded and independently checked: SpeechPAK input bridge0x10021500 passes the address of its private internal handle cell0x1006AAE8 in r0, and sample rate in r1. The supplied input-table userdata is ignored for this bridge. OEM Voice Open0x41310 forwards r0 as the OUT HANDLE pointer to `lhs_audioinOpen(-1,rate,outHandle)`. Close0x41330 receives the cell directly; Start0x41350, Stop0x413DC, GetFrame0x4144C, Return0x4146C, and HasFrame0x4148C dereference that cell into the input handle. Thus the earlier wording treating the callback r0 as direct PCM state was incomplete.

`offline-audio.c` remains a bounded PCM state implementation. The helper now adds the required handle-cell shim around it: Open writes a pointer to static private PCM state into the supplied engine cell, other callbacks dereference it, Close clears it. This changes no sample-rate constraint and opens no microphone. `validate-input-cell.py` executes the original0x10021500 ARM bridge with controlled callbacks, verifies it ignores supplied userdata and supplies its writable internal handle-cell address, and proves a callback rejection maps to0x87602001. Both cases pass. The packaged helper's accepted16000 test verifies Open stores the private handle; rejected22050 leaves the cell NULL.

Current helper SHA256:3da0a8a65a47ad9f1f6dbc36d38df30b75dd3dd2810fa9f9b159e225b515f98d (11264bytes). Native confirmation of this handle-cell correction remains pending. Native PAK creation is proven; CNC creation, dialog creation, acoustic result, and microphone coexistence are not yet proven.

The handle-cell native run confirmed Open16000 now returns0, then CNC construction did not return within the initial15-second guest deadline (stage0x63/status5). No subsequent input Start/GetFrame calls occurred. The current bounded60-second initializer adds quiet output callback IDs8-14 (table positions0-6), keeping their return0 and no-speaker behavior. Callback logs are limited to the first occurrence of each ID. Current SHA256:dac00aad4b42502bc24f5c902f064ef7365b2afe06f055b36d95a555c5484138 (12288bytes); all20 packaged helper fixtures pass. See `result-policy.md` for decoded Run/Stop/result APIs and preservation of existing rejection settings before any future offline recognition test.

## Longer native constructor run

The parent-owned `nuance-private-init-long-report.json` records the dac00aad build with150seconds wall budget and a60000ms private worker wait. Real PAK creation succeeded; Open16000 returned0; no further input or quiet output callback was recorded and CNC never returned. Outer CERF exited124 without a helper stage99/watchdog line. Therefore this is an observed initialization wait, distinct from the earlier87602001 Open rejection; it does not prove the helper watchdog elapsed or that simply allowing60seconds resolved it. No acoustic test ran. The restored v8 menu preview and original firmware remain untouched. Next preparation is a read-only context/wait diagnosis of only the helper-owned worker, contingent on verifying the exact CE ARM context ABI; no new emulator is started concurrently.

## Prepared private-worker context diagnostic

The latest helper waits5000ms for its own worker, then suspends only that stored handle, reads context flags0x41 into a zeroed512-byte aligned buffer, and balances its suspension by resuming before any file log. It records SP/LR/PC/PSR and the actual CreateCnc function address, then waits the remaining55000ms. No registers are written and no OEM thread is enumerated or suspended. Exact ABI is recovered from original kernel.dll and k.coredll.dll in `analysis/tests/ce-arm-thread-context-abi.md`; the full buffer prevents optional VFP copies from overrunning a control prefix. Failed context retrieval still resumes; failed resume aborts the private process without potentially lock-dependent file logging.

Current context-diagnostic build:12800bytes, SHA25623816ee410b158fe28d908dab4b0e4acba3229dca6c9570cb726a7e426f0c6fa. All22 named imports exist in recovered COREDLL.24 helper fixtures now include private snapshot success, failed retrieval/resume/suspension handling and process confinement. With5 original wrapper cases,12 bridge cases,11 state-adapter cases and2 original input-cell cases, the total is54. These are fixtures; the context snapshot, current wait shutdown, real result and rejection behavior remain unproved natively. The car package must continue to exclude this disposable-runtime helper.

## Actual private context snapshot and next bounded stack diagnostic

The parent-owned context run successfully retrieved the private worker context during stage4: CreateCnc runtime40EB45FC, SP D5BCF838, PC=LR8403A258, PSR6000011F. The preferred kernel code at8403A258 returns from scheduler helper84022AB0, checks thread suspension flag4000, and participates in a wait-proxy loop. This proves a kernel wait at snapshot rather than active Nuance model instructions; the user caller and waited object are not yet identified. The constructor has not returned. No acoustic result occurred.

The next helper obtains at most256 bytes at the captured private worker SP via ReadProcessMemory on only its own process handle, with read access0x10. It never dereferences that stack pointer directly, reads no other process, and prints only bounded numeric words after resuming. A rejected read is reported through stack_ok and stack_bytes; partial reads do not become a claimed full stack. R4-R8/FP are included for interpretation alongside control registers. All25 helper fixtures pass, including denied stack read and resume-before-filesystem ordering; all23 named imports exist in original COREDLL. Current14336-byte build SHA256:4eab0a2f0caa96f7592a37d3a441dd45b71a5eb66b5bad4a460d5ba6984eb237. Native testing now confirms context success but ReadProcessMemory returned error87, stack_ok0 and zero bytes. No stack caller or wait object is established by that denied read. No car helper deployment is authorized.

An explicitly armed, one-shot host trace reads at most256 bytes of this same private worker kernel stack through CERF's existing read-only MMU facility. It matches both a specific thread object and captured SP at the original GetThreadContext success point; it cannot fall back to another thread. Exact source guard fixtures compile and pass. See `host-stack-trace.md` for source ownership, guard values, preserved original executable and bounded build/test instructions. The first native capture is described below; recognition remains unproved.

## Actual one-shot host capture

The parent-owned instrumented run produced the complete256-byte private stack capture at t26.696seconds. Saved core caller LR at SP+C4 is8403A490, proving entry from original kernel wrapper8403A3BC. Its saved r4 is1 (one object), saved r8 isFFFFFFFF (infinite timeout), and FP D5BCFA38 exactly equals captured SP+200. The wrapper's real saved caller LR is FP-4=SP+1FC=D5BCFA34, outside this first window. No user recognizer caller or wait object is claimed. The address84021430 in a local slot at+FC is stale handle-release code data, not an established unwind edge. Raw rows and interpreted evidence are preserved in `native-host-stack-first.txt` and `.json`.

A source-only optional next window is prepared with selector `AZERA_NUANCE_PRIVATE_STACK_WINDOW=caller`, reading exactly SP+180..27C (still256 bytes) under the same private thread/SP/PC guards. Its guard fixtures pass, but this changed source is not rebuilt or run. Parent explicitly deferred additional probes while testing the CE launcher and will restore the preserved original host. Recognition remains unwired; no constructor fix is inferred from this one-object infinite wait.
