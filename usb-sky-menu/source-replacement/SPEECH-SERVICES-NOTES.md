# Speech service callbacks: partial implementation

`runtime/speech-services.c` supplies the seven-DWORD factory service table:
size, owner context, DSM write, profile write, cache get, cache put, and cache
release. It requires explicit allocation and persistence providers. A native
CE record provider is now implemented and tested in disposable RAM; composed
engine initialization is not implemented. See `SPEECH-STORE-NOTES.md`.

Profile and DSM writes replace their confirmed baseline when reset is nonzero,
and append when reset is zero. Candidate bytes are copied before persistence;
only confirmed provider success publishes the next baseline. Files and cache
transactions are bounded to 16 MiB. Cache writes accumulate declared chunks
and commit only after the exact total arrives. Cache reads permit one borrower,
retain owned bytes until release, and cannot overwrite a live borrowed buffer.

Uncertain persistence or release outcomes remain sticky and retain evidence.
Known failed writes retain pending bytes until explicit cleanup. Callbacks run
under one worker owner; the owner, provider context, callback table, and baseline
assets must remain alive through engine shutdown. Do not clear the baseline
assets while services are ready. Cleanup refuses pinned assets and borrowed
cache data. This component does not itself establish hardware ownership.

Cache keys are bounded absolute ASCII logical paths with traversal and unsafe
characters rejected. A future provider must map them to controlled versioned
storage. Compatibility with all actual SDK cache keys remains unverified.
The original cache appends `.ddg2pcash`; this owner leaves mapping to its provider.
The maintained profile callbacks report errors that factory callbacks ignored;
actual SDK handling of those errors also remains unverified.

`validate-speech-services.py` passes 117 compiled ARM checks using fixture
allocation and persistence. It executes original VoiceHandler ARM callbacks
at 0x47E6C and 0x480EC to compare reset/append modes and payload arguments,
0x47FB8 to compare chunk arguments and completion at the declared total,
and 0x47F08/0x4809C to compare cache borrowing and release. Tests include bounds,
malformed keys, chunk changes, failed persistence, uncertain outcomes,
allocation failures, and borrower lifetime.

These fixture checks do not establish native CE persistence, real engine callback
execution, working speech, navigation arbitration, or physical readiness.
