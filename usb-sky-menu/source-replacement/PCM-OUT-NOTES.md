# Speech PCM buffer ownership

The preserved voice handler `0x41138` calls `lhs_audiooutOpen(1,22000,...)`,
then starts the stream. The retained audioout DLL `0x100010A8` constructs mono,
16-bit PCM at 22,000 Hz (44,000 bytes/second, block alignment 2) and calls
`waveOutOpen` with a function callback. Its code ignores that API's return.
`lhs_audiooutPutSamples` doubles the supplied sample count when allocating the
wave buffer, establishing the 16-bit sample-to-byte relationship. Its capacity
and stop paths use infinite native event waits.

`runtime/pcm-out.c` owns bounded PCM storage through a private wave backend
interface instead of invoking that DLL's blocking output paths. The owning
worker must supply actual CE wave API bindings and hold exclusive hardware
ownership. This module alone does not establish exclusivity. No public UI or
application IPC can supply function pointers or callbacks.

Opening requires an attached, nonzero-epoch TTS sound-use grant. The module
requests the recovered device and format, with PCM extra-size zero instead of
the factory DLL's extra-size 18. It checks the open result and returned handle.
The new extra-size is an explicit replacement policy; the native driver's
acceptance is not established by an ARM fixture.

There are eight stable inline buffers, each at most 16,384 bytes. Submission
requires an even, nonzero byte count and the same active grant epoch. Every
payload is copied before prepare/write. Full queues return busy without another
driver call. Successful writes are submitted, not proven audible. An actual
driver done callback must match stream handle and exact buffer-header address,
and the header's native DONE flag must be set. Completion only records a flag;
the worker unprepares before making a slot reusable. Header flags also prevent
an old callback from retiring a newly queued buffer without current driver
completion.

Prepare/write/unprepare/reset/close errors make ownership unknown and retain
the stream and affected storage. No automatic write retry or buffer reuse is
allowed. A pending queue without completion progress for 5,000 ms becomes
unknown. Additional submissions do not postpone this deadline. Completed and
successfully unprepared buffers refresh the progress clock; each still-pending
buffer also has a 30,000 ms lifetime bound, so a stuck buffer cannot hide behind
other completions. These are Homebrew policies, not recovered factory timeouts.
A callback during write
is buffered, and cannot override a failed write. An explicit cleanup resets
the driver, unprepares retained headers, then closes; a failure stops cleanup
with remaining ownership intact. Successful cleanup retains the first failure
as cause evidence. A failed open without a handle cannot be declared recovered
by calling close or clearing state.

Initialization is for a new worker context only; never reinitialize a context
whose driver still owns a header or whose cleanup outcome is unknown. The owner
must serialize operations, retain context for callbacks, and perform stop/close
before releasing the sound-use grant or changing sessions. Native calls belong
on the worker, with no UI mutex held. The watchdog bounds pending asynchronous
buffers; it cannot interrupt a native driver call that itself fails to return.
Actual native call supervision and recovery remain integration requirements.

`validate-pcm-out.py` passed 103 compiled ARM checks. Native wave operations and
callbacks are fixtures. It also executes the original DLL open routine with
heap/container/OS boundaries simulated, verifying the actual format and its
ignored wave-open return for success and failure. Tests cover copied lifetime,
all eight slots, size/grant checks, foreign and stale callbacks, synchronous
completion, every backend failure, explicit cleanup, missing handles, and
watchdog/clock wrap, progressive drain, submission failing to postpone a stall,
and an orphaned buffer bounded despite continuing completions. They do not
establish native wave playback, speaker output,
singleton ownership, microphone behavior or SpeechPAK initialization. This
module is not connected to the main CE controller yet. `runtime/pcm-ce.c` now
binds the actual CE wave APIs with 32-byte header sizes, the function-callback
flag, and the PCM owner's context. Its import names are verified against the
original ROM and its ABI is exercised in those ARM checks.

The guarded `pcm-test.c` probe uses a private emulator-only marker, rejects
factory owners, and holds the Homebrew audio mutex plus the factory
`Voice_Handler` existence guard. Its sound-use grant is synthetic. Original-ROM
runs found two output devices, opened device 1, prepared and submitted all eight
copied buffers, and received real completions for some buffers. Complete drain
initially did not pass the old five-second watchdog: 4,400-byte inputs retired seven buffers
but left one prepared/queued; 8,320-byte inputs also left pending headers. The
failed traces and an exact 4,400-byte probe/source snapshot are retained under
the candidate's `pcm-native-runs` directory. These initial failures remain
evidence of the old deadline's behavior, not physical playback readiness or
a proven emulator-only limitation.

The probe now attempts explicit reset/unprepare/close after the failed drain,
while preserving the timeout cause and continuing to report playback FAIL.
`pcm-native-validation.json` distinguishes submission and cleanup observations
from the complete playback assertion. Cleanup cannot prove that the final
samples played. CE controller ownership, speech-engine initialization and
physical prompts still need verification. Full buffer drain now has the narrow
native evidence described below.

An 8,320-byte run retired three headers, then timed out. Explicit native
cleanup succeeded: all headers became free, the wave handle closed, and cause
1460 remained. Both `nativeOpenAndSubmissionEvidence` and
`nativeTimeoutCleanupEvidence` were true for this failed run. Its archived
report's playback `passed` field remains false; cleanup is not a readiness pass.

A diagnostic run preserved that five-second failure but observed callbacks for
up to 20 additional seconds without submitting or reusing buffers. At 5,005 ms,
waveOutGetPosition returned TIME_BYTES 31,194; by 9,284 ms all eight buffers had
completed and the position was the full 66,560 bytes. This demonstrates queue
progress after the old per-buffer submission deadline. The emulator log opens
host output at 8,000 Hz stereo while the requested CE stream is 22,000 Hz mono;
the timing/model mismatch remains to be resolved before inferring real audio
timing. The corrected progress/lifetime policy passed native regression with
three full drain/open/close rounds: 24 completed buffers, 43 probe checks,
zero errors/cause, all slots free and the wave handle closed. Each round also
refused submission after synthetic grant revocation and reset/closed a buffer
in flight. There were no probe exceptions or emulator fatal reports. The
diagnostic timeout remains FAIL and is retained in `pcm-native-runs`.
The passing native report proves these wave-driver/callback/cleanup paths
with zero samples and a synthetic grant; it does not establish speaker output,
actual sound-use arbitration, synthesis, or complete speech replacement.

The original speech engine initializer at `0x449B4` needs six asset inputs and
separate speech/PPL/VAD/VDE/CNC contexts plus memory/file/audio callbacks. Its
prompt wrappers also transform variable text and message/submessage IDs before
calling SpeechPAK. These duties remain to be implemented in maintained owner
code; loading the engine DLL and copying decoded IDs is insufficient.
