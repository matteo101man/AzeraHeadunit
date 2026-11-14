# Microphone frame ownership

The maintained capture owner uses eight fixed 2,200-byte buffers, mono signed
16-bit PCM, and the requested rate from 8,000 through 48,000 Hz. Device support
still comes from the actual wave API result. These are local limits; the factory
default input DLL allocates 50 buffers with 1,100 sample units per buffer.

`runtime/pcm-in.c` owns preparation, queue submission, start, completed-frame
borrowing, exact-pointer return, reset, unprepare and close. At most one frame
can be borrowed. Later completion notifications cannot move later audio ahead
of an earlier submission. Return requeues only while permission remains valid.
Revocation blocks new reads and starts, while allowing the borrowed frame to be
released for cleanup. Close refuses a live frame lease; stop/reset retains it.

The driver callback only marks a recognized, completed owned header. It does
not allocate, copy, wait, log or mutate the resource owner. The worker validates
recorded byte counts against the fixed buffer and 16-bit alignment. Missing
frames, faults and revocation clear output pointers and sample counts. Five
seconds without consumption moves the owner to unknown, including timer wrap.
This is a local stall policy, not a recovered factory timeout. No automatic
restart follows an uncertain operation. A successful reset after a failed
preparation does not permit starting again: full unprepare/close is required.

`runtime/pcm-in-ce.c` binds the seven native wave input APIs using a 32-byte ARM
wave header and function callback flags. `runtime/speech-input.c` provides the
36-byte SpeechPAK input table: context, open, close, start, get, return, has and
stop. The get arguments are context, data pointer output, sample count output;
return receives context and the exact borrowed PCM pointer. The table is bound
once and must remain alive until the SDK releases all callback references.
Callbacks and worker operations require external serialization on the owning
worker; this module does not establish SDK callback thread behavior.

The factory ABI comes from execution of original ARM instructions in
`analysis/bluetooth-re/validate_speech_input_contract.py` (87 checks). In
particular, original return callback `0x41468` forwards the second argument even
though the recovered C omitted it. Original get callback `0x4143C` discards the
DLL error; the replacement returns failure for unavailable frames instead of
presenting a stale pointer as success. Factory nontransparent processing,
filtering and its compatibility with recognition remain to be established.

Validation:

```powershell
python usb-sky-menu/source-replacement/validate-pcm-in.py
python usb-sky-menu/source-replacement/build.py --component pcm-in-test
python usb-sky-menu/source-replacement/run-pcm-in-native.py
python usb-sky-menu/source-replacement/run-pcm-in-native.py --synthetic-input
python usb-sky-menu/source-replacement/validate-pcm-in-fixture.py
```

The 241 production ARM checks use fixture wave APIs. They cover three complete
ring cycles, stable bytes, ordering, malformed lengths, every native operation
failure, partial preparation/queue failure, synchronous callbacks, restart,
revocation, unknown ownership, timeout and the actual callback-table ABI.
The separate native probe compiles as an ARM CE executable and all 22 imports
resolve against the original ROM. It requires a private
emulator-only marker and absent factory owners; it must not be deployed to the
headunit. It stores counts and errors only, never microphone samples.

The main application does not open this backend. Real microphone arbitration,
recognition execution, calls, driver timing,
navigation coexistence and physical input remain unverified. An epoch passed by
a private caller is not evidence of actual microphone authority. Capture is
not a passed replacement feature, and startup takeover remains disabled.

## Original-ROM result, October 9, 2026

The maintained runner uses the installed emulator host with the existing host
lease and refuses a running emulator. It checks source/build/probe hashes before
and after execution, archives prior reports, and records original ROM identity,
private exceptions, exact completion counts and synthetic permission separately.

The first run opened and started capture but received no frames before the
probe's earlier 4.5-second limit. Its failure was preserved. The updated probe
waits long enough to exercise the production five-second stall policy and saves
the failing stage/error before cleanup. The exact subsequent outcome was:

`FAIL input native wave T3 S6 F0 N0 R0 E0 A1460 P0 D6 C1460 X0`

This establishes actual wave open, eight header preparations/submissions, start,
stall error 1460, and successful reset/unprepare/close on the original CE ROM.
It does not establish completed capture frames. `pcm-in-native-validation.json`
therefore retains `passed: false`, `frameCompletionEvidence: false`, and a
separate `nativeOpenStartTimeoutCleanupEvidence: true`. Packaging accepts that
specific recorded failure as development evidence without granting microphone
or voice readiness. The runner exits unsuccessfully when frame capture fails.

The follow-up native trace identified the exact active input DMA descriptor:
channel 9, sync 32, source `48074000`, destination `81AE0000`, CEN 4160, CFN 1,
element size 4, CCR `050840C0`, CSDP 2, CICR `E`, self link `8009`.
The original waveform driver's setup at `C08776D8` and interrupt worker at
`C0878148` use two `2080`-byte halves. The emulator's McBSP model defined receive
sources but emitted no receive events. That is a missing emulated ADC path;
it does not establish a fault in the headunit's actual microphone.

An explicitly enabled, host-only fixture now supplies zero-filled ADC halves
every 100 host milliseconds. This pacing is a test policy, not a recovered
hardware sample clock. It requires the exact recovered descriptor, a full
writable backed memory range and acknowledgement of the preceding interrupt.
It refuses unknown descriptors, claimed channels, ROM/flash, incomplete or
wrapped mappings, and disabled capture. DMA disable/re-enable and page writes
serialize on the existing SDMA lock. Worker shutdown joins before destruction;
freeze guards are held only during guest-visible mutations, never waits/joins.

The fixture does not open a host microphone or replace the CE wave APIs. It
raises half/frame interrupts into the actual original driver, which copies and
converts input into production capture buffers. The private runner permits it
only for emulator USB probes, clears inherited fixture flags for ordinary runs,
and saves fixture results separately from the no-ADC control.

The exact successful fixture outcome is:

`PASS input native wave T107 S0 F24 N26400 R3 E0 A0 P0 D0 C0 X0`

This proves 24 completed frames, exact pointer lease/return, wrong-pointer and
close-with-lease refusal, requeue, reset/unprepare/close and three reopen rounds
against the original CE driver with synthetic input. The separate no-ADC run
still fails with the timeout outcome above. Reports preserve both outcomes and
hash the emulator executable, fixture sources, runner and maintained probe.
The current runner inspects and retains the full boot log so exceptions cannot
be hidden by a truncated console tail. Both controls were refreshed after the
boot harness added private USB read-only ASR-resource mounting.
The guard validator executes the actual host fixture method with mocked memory
mapping and locks; it checks exact byte boundaries, 14 invalid descriptor/mapping
cases, pending interrupts, stop and restart. It does not prove thread scheduling.

No microphone samples were logged or stored; no physical microphone was tested.
Actual ADC timing, sound/microphone authority, engine callback serialization and
recognition remain required before voice or hands-free audio can be accepted.

Navigation is excluded from the replacement target. Earlier navigation callback
research remains reference material; microphone authority for calls and
non-navigation recognition is still required.

## SDK token attachment

The original SDK passes a shared handle-slot pointer to microphone-open, rather
than the callback table context. gm_speech_input_sdk_attach registers one
exclusive bound owner before construction. Open learns the empty slot and
publishes an owner token only after driver success. Later callbacks validate
slot identity and its contents; foreign slots and duplicate opens are refused.
Known close clears the token, and detach requires revoked input, fully empty
engine and closed capture with no borrowed buffers. DLL storage is never read
on detach after engine close. This protocol requires one serialized SDK owner.

Thirty-nine new ARM checks execute actual original SDK constructor/start/close
instructions against the maintained callback adapter and fixture wave APIs.
They cover three rates, duplicate/foreign refusal, token publication, close,
revocation, live-engine release guards and ambiguous driver acquisition.
The full-engine native probe now passes 215 constructor/cleanup checks with
this attachment, without recognition execution or physical microphone proof.

The SDK Get callback now returns success with cleared outputs when the ring is
empty and no frame is borrowed. The original SDK Read retries this condition
while running; treating it as an error caused 0x87602001 before the first frame.
Duplicate borrows, driver errors and revoked authority remain errors. The 241
ARM checks execute original Read/Return through maintained callbacks at three
sample rates, checking byte counts, empty reads and exact frame returns.
Separately, the CNC/QDC native probe consumes and returns five synthetic zero
frames through the complete SDK path. See `SPEECH-QDC-NOTES.md`; real speech
and physical microphone authority remain unverified.
