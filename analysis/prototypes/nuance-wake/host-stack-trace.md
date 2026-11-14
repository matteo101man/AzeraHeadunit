# One-shot private Nuance host stack trace

The real native helper's private worker reached input Open at 16000 Hz and returned success, then remained in CNC construction. The context snapshot succeeded: SP `D5BCF838`, PC/LR `8403A258`, PSR `6000011F`, saved wait-thread register r5 `85CC8000`. Its own-process ReadProcessMemory attempt returned error87 and zero bytes. This is a denied kernel-stack read; no caller or wait object has been recovered from that attempt. Do not repeat the identical denied read as evidence of progress.

The recovered kernel wait core starts at `8403A010`. At the captured PC it has a saved caller LR at SP+C4 (`D5BCF8FC`). The kernel multiple-object API wrapper would put `8403A490` there; other one-object callers exist. See `analysis/tests/nuance-kernel-wait-anchor.md`. No specific user wait API is inferred from the sampled PC alone.

The optional new CERF source is `cerf/tracing/azera_private/nuance_private_stack.cpp`. It registers no hook by default. It requires explicit one-shot arming and exact kernel-thread/SP guards, then hooks original kernel GetThreadContext's success instruction `8402036C`. Original instructions at `84020138/13C` preserve the requested context buffer in r5 and requested thread in r4; success at `8402036C` precedes `MOV r0,#1` and the register pop. The hook verifies the original instruction, the exact requested thread, context flags41, captured SP and the known wait PC. A mismatch produces no stack capture and no broader search.

Use these **only for the disposable private Nuance diagnostic**, using the observed target values; later runs can allocate a different private thread/SP and then this hook intentionally will not fire:

```powershell
$env:AZERA_NUANCE_PRIVATE_STACK_ARM = 'one-shot'
$env:AZERA_NUANCE_PRIVATE_THREAD = '85CC8000'
$env:AZERA_NUANCE_PRIVATE_SP = 'D5BCF838'
```

The saved wait register r5 suggests the target thread object, but only the exact GetThreadContext r4 match establishes it for this hook. Failure to match is not constructor success and is not permission to trace other threads. Remove all three variables after the isolated test. No guest register, memory, thread or process is changed by the host hook.

On one matching invocation it reads at most64 DWORDs (256 bytes) at exactly the captured private SP, stopping at the first unmapped read. `TraceContext::ReadVa32` uses `GuestEngine::PeekGuestVa`, the existing host MMU-aware read-only facility. It emits bounded numeric `[NuancePrivateStack]` rows to the host log. It does not dump any other stack, process/model buffer, phone or GPS data, and performs no guest file writes. This original window now has a successful real native capture; the recognizer caller is outside the window and remains unresolved.

The exact C++ hook body compiles against mocked CERF read APIs in `validate-host-stack.py`: disabled/malformed/overflow/sign/unaligned/nonkernel guards; wrong target/context flags/SP/PC; exact256-byte bound; repeated-hit suppression; and unreadable-stop behavior pass. These fixtures prove the guard logic, not host MMU mapping or native recognition.

Before building, the original experimental host executable was copied to `cerf-before-private-stack-06bc9377.exe` in this prototype folder; SHA256 `06bc93777a4a4b68c54a83ded3bcd232c596c841224326ef57fde60951ce9951`. The general build script stopped at missing global vcpkg integration. The existing workspace offline build command is used instead, with no global dependency install:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File analysis/emulator-tools/build-azera-cerf.ps1
```

The first full compilation identified an incorrect relative include depth in the new trace file; the three includes were corrected and the fixture now also checks their existence. The incremental host build then succeeded with zero warnings and zero errors. Instrumented host executable:8730624bytes, SHA256 `3ddb6eeaf707ebf433521c60cc42f427c6ddbc498fbd207831c7f772585ba63f`. Its built source SHA256 was `250857c731bf06f23f495b91d166808b85db4d551e8342eb1ee6c9e21f40101b`. Build metadata is saved in `host-stack-build-validation.json`. Trace rows use the CAUTION category so the existing runner retains them.

No emulator invocation is part of the build or fixture tests. The parent owns the next bounded native run. This helper and instrumentation remain excluded from the USB car package; CNC/dialog initialization and positive/negative acoustic recognition are still unproved.

## Native capture result and deferred source-only next window

The actual first capture (`native-host-stack-first.txt/.json`) returned all64 words. SP+C4=8403A490 connects the wait core to the original kernel multiple-object wrapper; saved r4 at+A8=1 and saved r8 at+B8=FFFFFFFF establish one object and infinite timeout. Original wrapper prologue: push four argument words, push ten saved registers, FP=entrySP-10, subtract110. Together with the core's C8-byte frame, wrapper FP=coreSP+200 and saved caller LR=FP-4=coreSP+1FC. Native FP D5BCFA38 agrees. The first256 bytes stop at+FC, so they cannot recover this caller LR. A code-looking address at+FC is not substituted for the missing unwind edge.

The source now optionally accepts only `AZERA_NUANCE_PRIVATE_STACK_WINDOW=caller` (fixed180-byte offset) or `core`/unset (zero offset). Each mode still reads at most256 bytes once, with exact private target and overflow checks. Invalid selectors fail closed. Current source SHA256 `622b4d088992214b9c0c430d225d255954da28788c34ece1436bfa9d763a8239`; compiled mocked guard fixtures pass. This revision is **not built or native-run**. Parent explicitly deferred another host rebuild/probe while testing the CE launcher and intends to restore the preserved original host. No additional runtime is launched by this research task.
