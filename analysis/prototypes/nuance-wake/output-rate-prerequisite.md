# Factory prompt-player prerequisite and corrected initialization proof

The caller-window native run exposed a private-process PREFETCH ABORT at PC0, return address40ECA538 (SpeechPAK original1001A538), followed by an ApplicationError dialog. Parent mapped the sampled kernel wait through GWES Wait/GetMessage: it was an error-dialog wait, not proof of a missing Nuance event or slow acoustic initialization. The earlier one-object/infinite-timeout stack observations remain correct as kernel state, but the initialization-wait interpretation is superseded. No earlier CNC success or acoustic result is claimed.

At original1001A490, the interface factory allocates a30-byte output object and calls output constructor1002799C at1001A500. On nonzero status it loads the output object's vtable and calls slot4C at1001A534, returning at1001A538. The observed abort return therefore anchors the failed-output-construction cleanup. It is not an auxiliary12 user callback call.

Output constructor1002799C checks sample rate r1 at100279B0. Zero returns immediately before base/vtable initialization (279C4/279F4). An allocator-returned object with a stale valid vtable whose4C slot isNULL produces the exact NULL cleanup call; a zeroed vtable produces an earlier invalid read instead. Thus the actual PC0/return1A538 establishes the cleanup failure, while the zero-rate source is proven by the private helper's skipped public setup and the following original field flow:

| Original ARM anchor | Meaning |
|---|---|
| 10008C88 | PAK constructor initializes output-rate field+58 to0 |
| 100090F8–1000910C | Interface constructor forwards that field as stack argument11 |
| 1001A330/1001A360 | Audio interface stores the field as+8 (output rate) |
| 1001A454 | Input adapter uses distinct+0C (input rate), explaining successful16000 Open |
| 1001A4E8/1001A500 | Output adapter takes+8 as r1 sample rate |
| 100279B0–279BC | Rejects zero before vtable initialization |
| 1001A524–1A538 | Error cleanup invokes the new object's vtable4C slot |

The factory performs `lhs_pakCreatePpl(PAK,NULL,0,&emptyPpl)` at Voice44FCC, then `lhs_pakCreatePpl(PAK,prompts,promptBytes,&promptsPpl)` at44FEC, before `lhs_pakCreateCnc` at450DC. CreatePpl export10004C90 has exactly four arguments and returns0 on success with a private handle through r3. PplClose10004D74 accepts pointer-to-handle, calls close on its contents, and clears it only on success.

The nonempty-prompts PPL constructor10009EEC enters the prompt-rate branch. It queries prompt metadata at1001F3B0 when present; otherwise1000A128–A130 chooses0x55F0 (22000Hz). It invokes PAK vtable+7C at1000A168; actual setter10008EF8 stores rate into PAK+58. The sample rate must be selected by this real public initializer, not guessed or patched into an engine field. The empty PPL branch does not perform this setter.

Current private helper15360bytes, SHA256 `9118c53d7fa5c57b269260044bf7375274a584844dbf66c7f4c239f06b902e9c`, reproduces both factory calls at stages31/32hex, then CNC4/reset5/add6/commit7/dialog8. It resolves public PPL create/close exports, keeps all handles private, and closes dialog,CNC,promptsPPL,emptyPPL,PAK in reverse dependency order. It never calls PlayPrompt/SpeakText, opens hardware, or patches an engine field. Silent output Open now records actual rate r1 in callbackID8 and returns0 only for a nonzero rate; other output callbacks remain silent. Original assets remain read-only.

Stage9/status0/ready1 is emitted only after all initialization calls succeed and PAK,bothPPLs,CNC,dialog are nonzero with no private callback error. A success return with a zero handle becomes status7; no readiness marker is emitted. Cleanup failures clear ready and preserve a nonzero status. Parent's native runner also rejects private prefetch/ApplicationError events. The native aligned run confirms PAK and empty PPL success. Prompts PPL accepts output Open at 22000 Hz, then returns `0x87602003`; CNC is not reached. Fixtures alone are not engine readiness.

`validate-output-rate.py` executes four original ARM evidence cases: the zero-rate early return/possibleNULL cleanup, nonzero output Open/interface creation, actual PPL fallback branch invoking original setter with22000, and original Voice's two ordered PPL calls with exact arguments. Allocation/base-init/output callbacks are mocked; no acoustic model claim follows. `validate-init.py` passes33 packaged-helper cases covering order/failure/zero handles/readiness/path confinement/private cleanup. All23 named helper imports are present in supplied COREDLL.


## Alignment regression and latest native result

The intermediate faaf candidate placed encoded configuration/prompts buffers at addresses ending in 0x59 after a compiler-shrunk Boolean. Its native stage3 DataAbort occurred at original100254B4 (encoded header word read), before PAK creation returned. The preserved faaf PE/ELF and `faaf-unaligned-layout.json` document this layout. The fault address alone does not establish a NULL configuration pointer. All asset, persistence and PCM buffers now have explicit alignment8; packaged fixtures check normal and relocated PE addresses.

`nuance-private-ppl-aligned-stage-log.txt` records actual PAK stage3 success, empty PPL stage31 success, output Open callback8 requesting0x55F0 (22000) and returning0, then prompts PPL stage32 returning0x87602003 and silent Close callback9. No stage9 readiness exists. This replaces the earlier error-dialog-as-wait interpretation and is a clean new initialization failure.

## Current file-stream failure trace

The four internal non-result uses of literal0x87602003 reject a NULL FILE pointer in object+0C: flush1002119C, read10021280, rewind10021354 and write100213F4. File-open wrapper10021464 instead returns0x87602004 when fopen fails. Result getter uses are outside PPL construction.

Nonempty PPL retrieves output interface at1000A18C, then PAK vtable60 at1000A1B0. Actual target100080E0 creates the TTS interface through backend vtable8 at10008164. Backend table1005F740+50 slot8 targets1003989C, constructing1003EB74 then1003EB4C/1004E274. Constructor1003EB74 reads [TTS] through its private configuration reader; direct rssolo initialization failure maps0x87602013, while earlier stream/configuration errors propagate unchanged. The precise failing runtime operation and filename remain unestablished; recording, TTS and model assets are present. No absent-file, separator, callback or readiness conclusion follows yet.


COREDLL ordinal resolution confirms `1005B0D8 -> ordinal1120 fread`, `1005B128 -> ordinal1121 fwrite`, `1005B108 -> ordinal1130 fseek`, `1005B178 -> ordinal1122 fflush`, `1005B188 -> ordinal1126 ferror`, and `1005B118 -> ordinal1113 fopen`. Linear disassembly alone had initially reversed read/write labels; this mapping supersedes those labels. For a narrowly scoped host trace, capture entries2119C/21280/21354/213F4 before r0 changes: r0 is the original 20-byte stream object, filename+8, FILE+C, mode+10. File stream vtable1005D3B8+50 maps read+C, flush+14, write+18, close+1C and rewind+20. At fopen call214C0, r0/r1 are filename/mode; its return214C4 stores FILE+C.

The completion-only helper revision20ab8c863e6bec28912e0faf5af8b29ac055098986cc6f31eec608c110919252 appends `main_complete=00000001` only after the worker has actually signaled and its handle closes successfully. It preserves stage/status/ready and clears ready on handle-close error8. Thread creation, resume failure and timeout paths cannot emit that marker. This marker proves bounded private-worker completion, not recognition readiness; the runner separately requires stage9/status0/ready1 and no private exception.


The next frozen diagnostic helper is15872bytes SHA256 `bcda823e4142aaf300476f6f94f677e0da084f2f9d540e96a7763fc61b7065af`. It actively logs two private volatile guard words at preferred VA15004 (4E505250/48595256), with stage DWORD at15000. `private-stream-guard.json` records exact original ARM instruction words for each stream entry. A parent-owned host trace must require these current-process words, stage32 and the matching original module instruction, then make only a one-shot bounded path/stack read. This helper remains excluded from the physical-car package.34 ARM fixture cases pass; neither the guard nor completion marker is an acoustic readiness assertion.


Revision51b8ab40fd202efbeccbd429de0afbcdac5ab28335eb07fad1ac05cadf4fb55b logs actual guard/stage addresses. Native values are15004/15000, so preferred addresses were correct. Initial host file hooks did reach21464 but failed guard checks because TraceContext.ReadVa32 uses PeekGuestVa->PeekDataTlb, which cannot inspect currently uncached mapped pages. The parent prepares a local read-only page-walk trace while retaining all private process magic/stage/instruction/object guards. No filename was captured by the earlier failed-guard runs.


## Actual failing API, superseding the FILE hypothesis

The guarded native stream trace confirms the acoustic model opens and reads successfully at stage3; no failing NULL FILE operation appeared. Private status trace then proves output getter/config/sync/config parameters and TTS initialization succeed. `ssft_ttsGetEngineList` and `ssft_ttsOpen` return0. The five-item `ssft_ttsSetParamList` returns **raw80000003** at originalSpeechPAK1004E838; the wrapper ORs87602000 to produce87602003. Neither input/output device callback registration is reached. Thus the shared numeric suffix did not establish a file-stream failure.

The original list contains five260-byte items (DWORD ID followed by256-byte value union), passed in r2 with count5 in r3. Original stack offsets:258 language ID40, UTF16 value25C;35C reduction ID80,value360;460 frequency ID1,USHORT value464 (22);564 encoding ID8000,value568;668 voice ID1000,value66C. Factory settings supply American English,dri40s,22,vssq5,SamanthaSlow. The later guarded native trace observed all five converted values; see the correction below.

RSSolo ordinal11 implements SetParamList atRVA3918. Initial handle validation precedes private instance locking and conversion of this public104hex-byte layout into an internal12-byte layout. Unsupported public ID directly returns80000007; more than36internalitems returns8000000F; heap allocation failure uses85F0200A. Those paths do not explain raw80000003. The final component call atRSSolo4184 invokes r4 (component vtable1C) and returns at4188; later resource selection occurs at43BC. Helper09350 masks underlying errors with80001FFF. `rssolo-status-anchors.json` supplies exact checkpoints to locate the original underlying error; the raw3 meaning remains unresolved.

Factory output Open41128 and Close41130 are each a two-instruction return0 stub, writing no handle cell. Output Start41138 performs actual22000Hz device opening and stores its handle through the cell. Since Start is not called in the initialization trace, changing private Open to fabricate an output handle would not reproduce the factory contract.


## Guarded native component return

The private RSSolo entry and all handle/readability checkpoints passed. Component SetParamList at4184 called runtime40F3644C, the installed TTSEG SetParamList atRVA644C. It returned80606003 at4188, which RSSolo masks to80000003 before SpeechPAK maps87602003. Native internal item values: type3 American English, type6 SamanthaSlow, type2 numeric22, type16 vssq5, type17 dri40s. Therefore type6 is voice and type17 reduction; earlier reversed internal labels are superseded. COMrsrc DataOpen's DATA.FILE fopen failure produces80606003, making its guarded filename/FILE-return trace the next discriminating check; the filename remains unknown until captured. See comrsrc-resource-open.md for the actual prefix-removal/no-normalization path. These findings do not establish CNC/dialog readiness.
