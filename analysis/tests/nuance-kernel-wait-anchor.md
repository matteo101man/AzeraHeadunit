# Nuance constructor kernel wait anchor

Read-only decoding of recovered OS binaries, 2026-10-06. No prototype, app, firmware binary, or emulator state was changed.

The observed worker PC/LR `8403A258`, SP `D5BCF838`, lies in recovered **kernel.dll**, image base `8401C000`, inside the function beginning **8403A010**. It is an internal multiple-object wait core, rather than a SpeechPAK instruction. Its original internal symbolic name is not exported and has not been recovered.

The function prologue at `8403A010` saves `{r4,r5,r6,r7,r8,r9,r10,lr}` and subtracts `A8` bytes from SP. It allocates/link wait proxies, records timeout state, and calls scheduler `84022AB0`. At `8403A254` it calls that scheduler again; `8403A258` is the return address immediately afterward. At `8403A260` it checks thread flag `4000` and loops if set. Observing a sampled PC/LR there establishes scheduler waiting, but alone does not prove the flag is currently set or identify the user event.

There are no subsequent stack adjustments on the path to this PC. The saved caller LR is therefore **current SP+C4**, which is **D5BCF8FC** for this observation. Saved registers start at SP+A8: r4+A8, r5+AC, r6+B0, r7+B4, r8+B8, r9+BC, r10+C0, LR+C4. A private 256-byte stack snapshot includes this saved LR and can resolve the immediate caller without writing guest memory.

One concrete caller is the original kernel API wrapper at **8403A3BC**, which receives `(count, handles, waitAll, timeout)`. It rejects nonzero waitAll, zero count, or count above64; resolves caller handles at `8403A428–8403A440`; and calls the wait core at **8403A48C**, with expected saved LR **8403A490**. Other kernel callers perform single-object waits and also reach the same core, so the core PC alone cannot identify whether the user originally called WaitForSingleObject or WaitForMultipleObjects.

Recovered **k.coredll.dll** exports `WaitForMultipleObjects`, ordinal498, VA **C00667EC**. That wrapper dereferences its runtime API table pointer from global **C00CF320**, loads function slot **+68** at `C006680C`, calls it, and retrieves the result through a stack output cell. This is exact export-to-dispatch provenance. The recovered image's runtime table global is initially zero, so a static-only trace does not establish the runtime slot target. Connecting that slot to the kernel wrapper requires the initialized dispatch table or the saved LR described above; the report does not invent that missing edge.

The internal wait core also appears as a literal pointer at kernel address `84035DD0` and as a function record in `.cerom` at `84059160`; the API-wrapper entry appears in `.cerom` at `84059170`. Those records establish binary provenance, not a exported symbolic function name.
