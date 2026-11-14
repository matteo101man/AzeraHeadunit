# SpeechPAK output callback owner

`runtime/speech-output.c` supplies the stable 36-byte ARM output table needed
by `CreateSpeechPAK`. It composes the maintained PCM owner and native CE wave
bindings. It is separate from the main application; composed engine startup,
real synthesis and actual controller audio authority remain unfinished.

The table entries match recovered VoiceHandler callback roles: size, context,
two no-ops, open/start, put samples, break, close/stop and final no-op. The
context points to this owner rather than an OEM handle field. The SDK-facing
put signature is `(context, data, samples)`, where samples are signed 16-bit
mono values. The PCM backend selects factory device 1 at 22,000 Hz.

Input counts are bounded to 8,192 samples before multiplication. The backend
copies every requested byte into owned storage. Caller memory may change after
return. Empty input is a no-op only on an authorized open stream; nonempty null
input and oversized/overflowing counts fail without a driver write. This owner
preserves the full requested sample range instead of repeating the factory's
byte-prefix silence trimming quirk. Original behavior and ABI evidence remain
in `analysis/bluetooth-re/speech-output-contract.md` and its 122-check report.

Only queue-full refusal permits another admission attempt: it has not submitted
the current samples. The local queue wait follows the PCM owner's five-second
progress limit, with a 500-iteration bound and 10-ms waits if the clock stops.
Unknown preparation/writes are never replayed. Normal close
polls completions and drains before reset/unprepare/close; it has a 30-second
overall bound, a 3,000-iteration bound with 10-ms waits, and the PCM owner's
independent progress/lifetime limits. Those are local policies, not recovered
factory waits. Factory output routines could wait indefinitely.

Explicit Break publishes interruption; it never resets or closes the device
from the SDK control thread. Pending writes observe the flag without reporting
a driver failure. The owner performs reset and close after writes return.
This follows original audioout.dll Break/PutSamples/Stop lifetime and fixes
the native Run/Stop failure. Revocation prevents further
open/submission and interrupts a drain. Close may clean up a failed stream, but
retains the failure result and first cause. A driver error keeps uncertain
handles and buffers alive. Only explicit successful cleanup followed by an
authorized new open starts another playback session. Reinitializing or freeing
the owner while the SDK or driver retains references is forbidden.

The owning worker must serialize callbacks and grant observations. No UI mutex
may be held during callbacks. The supplied wait provider must return within its
requested bound and may process revocation on that worker. Only Break may
arrive on the separate SDK control thread. The coordinated native Run/Stop
probe passes 235 checks with zero SDK errors after this correction. Other
callback mutations and driver operations remain serialized on the owner.

Run from the workspace root:

```powershell
python usb-sky-menu/source-replacement/validate-speech-output.py
python usb-sky-menu/source-replacement/build.py --component speech-output-test
python usb-sky-menu/source-replacement/run-speech-output-native.py
```

The validator executes production ARM instructions through the actual callback
table and CE backend with faulting wave fixtures. Its 147 checks cover stable
copies and ABI, units/overflow, bounded backpressure, frozen/wrapping clocks,
drain, cancellation/revocation, missing dependencies, synchronous completions,
all six wave operation errors and explicit cleanup/reopen. They also cover
Stop during a full queue, no driver calls from Break, owner-only cleanup and
preservation of preceding driver errors.

The native probe requires an emulator-only marker and exclusive application
ownership. It exercises the callback table against actual original-ROM wave
APIs, using synthetic sound authority and zero samples. It drains three rounds,
submits beyond the eight-slot queue, checks a 512-sample partial tail, and
revokes authority with output pending. Exact outcome, counts, build/source and
emulator hashes are recorded in `speech-output-native-validation.json`;
earlier reports remain archived. No probe executable is included in the normal
development deployment package.

The initial 500-ms queue policy failed the ninth native submission with error
1460 before any round drained (`T16 R0 C0 S5`). That failure is retained in the
native run archive. The longer bounded queue policy addresses observed driver
backpressure; it does not retry an uncertain write or alter the PCM driver's
stall policy.

The corrected production build passed the exact native outcome:

`PASS output native table T64 R3 C27 S0 E5 A5 P0 W0 L1`

There are 27 completed normal buffers across three nine-submission rounds and
one additional 512-sample tail (`L1`). The final error/cause 5 is the deliberate
post-revocation access refusal; playback phase and wave handle are both zero
after cleanup. There were no private probe exceptions or emulator fatal reports.

Driver completion does not prove audible speaker output. Native tests do not
invoke SpeechPAK synthesis or prove real MCU arbitration, physical timing,
recognition, calls or full replacement readiness. Navigation remains excluded
from the target.

## Original SDK output dispatch

The expanded ARM validation executes original SDK output constructor RVA
0x2799c, start 0x27af0, byte write 0x27b74 and stop 0x27a90 against maintained
callbacks and fixture wave APIs. Unlike microphone input, output retains the
supplied table context. No SDK handle-slot adapter is required for this path.
It checks exact context, 22000 Hz open, 2/22/4096/8320-byte writes, bounded
4096-byte chunking, byte-to-sample conversion, exact copied tail bytes, drain
and close. A failed driver open is mapped to the shared SDK 0x87602001 error.
This is original SDK ARM dispatch evidence with fixture initialization/driver
boundaries, not native synthesis, audible playback or physical output proof.
