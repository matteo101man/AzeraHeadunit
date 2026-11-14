# Recovered factory speech output contract

Evidence is anchored to the original binary hashes in
`speech-output-contract-validation.json`. Run
`python analysis/bluetooth-re/validate_speech_output_contract.py` from the
workspace root. It passes 122 checks against original ARM instructions with
fixture OS, allocation, and queue boundaries. It creates no emulator host,
binary copy, Ghidra project, framebuffer series, or large trace.

## Voice callback table

The factory initializer at VoiceHandler 0x449B4 installs a 36-byte output table.
Its entries are size, context pointing to the output handle field, and callbacks
0x41128, 0x41130, 0x41138, 0x4121C, 0x411DC, 0x41190, 0x41214.
The first two and last callbacks return zero without an output operation.

0x41138 opens device 1 at 22,000 Hz, then starts the returned output handle.
Only successful open and start set the root flag at +0x24. 0x41190 stops first,
clears that flag after successful stop, then closes using the handle-field
address. A failed stop leaves the flag set. 0x411DC invokes break only while
that flag is nonzero. These signatures distinguish opaque context from the
handle stored in that context.

## Input units and silence trimming

The callback at 0x4121C receives `(handle_field, data, requested_samples)`.
The DLL at 0x10001488 multiplies its submitted count by two for allocation,
copying, and wave-header byte length. The unit is therefore a 16-bit sample,
not a byte. The recovered caller nevertheless scans only the first
`requested_samples` **bytes** when trimming its trailing-zero prefix.

For the tested non-overflowing inputs, the count passed to the DLL is:

```c
unsigned prefix = requested_samples;
while (prefix && data[prefix - 1] == 0) --prefix;
unsigned submitted_samples = ((prefix >> 2) + 100) << 2;
if (submitted_samples > requested_samples)
    submitted_samples = requested_samples;
unsigned wave_bytes = submitted_samples * 2;
```

This is a recovered factory quirk, not a recommendation to scan sample bytes
that way. Examples verified through both original binaries:

| Requested samples | Nonzero bytes in scanned prefix | Submitted samples | Wave bytes |
| --- | --- | --- | --- |
| 512 | 0 | 400 | 800 |
| 512 | 256 | 512 | 1024 |
| 8192 | 4096 | 4496 | 8992 |
| 8192 | 8192 | 8192 | 16384 |

Root flag +0x2C suppresses the output callback entirely. An absent root does
not suppress it. Error 0x3FC or output status 1 causes a stop and returns zero;
another nonzero error with a nonzero status other than 1 returns one. Other
error/status combinations may still return zero. Driver success is therefore
not inferable solely from the factory callback return value.

## Output ownership and waits

DLL PutSamples waits on context events +0x14 and +0x18 with timeout 0xFFFFFFFF.
It copies samples into a newly allocated wave buffer before prepare/enqueue/
write. Queue depth greater than 20 modifies the capacity event. Allocation
failure returns 0x3EA; unexpected wait results return 0x3F5. Prepare/write errors
return before ownership cleanup; the maintained replacement must retain those
resources and classify the outcome rather than inherit the factory leak paths.

DLL Start at 0x100012B0 clears interruption field +0x30 after cleanup. Break at
0x100013A4 sets it and signals the +0x14 event. Stop at 0x100013E0 waits on +0x10
and +0x14 indefinitely; its interruption branch resets the wave driver and
waits on +0x10 indefinitely again. These are not suitable UI-thread operations.

Cleanup at 0x1000130C unprepares each completed header before freeing its data
and header, then pops the queue entry. Failed unprepare stops that sequence
without freeing the buffer. Tests execute this helper's actual instructions.

## Limits and next work

Queue containers, allocator outcomes, event waits, critical sections, and wave
calls are fixtures. This does not establish native driver behavior, SDK callback
invocation, real synthesis, asynchronous completion, call/navigation arbitration,
or physical readiness. Arithmetic wraparound at enormous counts is not covered.
The future adapter must bound sample counts and convert to copied PCM bytes;
it must also define bounded worker backpressure without silently dropping speech.
Audio input, generic/stream callbacks, and composed engine startup remain next.
