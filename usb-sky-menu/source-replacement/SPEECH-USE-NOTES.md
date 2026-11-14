# TTS sound-use contract

The original HGAVoiceHandler worker at `0x31258` constructs `D0 02 FD 02`
before navigation speech and `D0 02 FD 03` afterward. It attempts each request
up to three times, waiting 1,000 ms after each. The original COPYDATA receiver
at `0x33F58` handles D0:12 by setting flag 4 and signaling the TTS start event;
D0:13 sets flag 8 and signals the end event. Additional event payload is not
interpreted by those branches. No request ID correlates these events.

`runtime/speech-use.c` implements this TTS-only handshake as a nonblocking
state machine. The caller owns the transport and passes copied, bounded MCU
frames from its trusted reader. It calls `next` for a four-byte request, then
reports the actual transport result with the same epoch and ticket. Exact
submission starts the one-second response wait. A matching event changes
acquisition to granted or release to released. Submission alone grants nothing.
An event received before transport completion is buffered, but a subsequent
short or uncertain write produces unknown ownership. An event arriving between
retries can complete a previously submitted request without another write.

Only completed writes without a response permit the factory's retry behavior.
Failed or short writes are unknown and are never automatically resent. Three
response waits without an event produce unknown. A separate 6,000 ms deadline
bounds a stalled transport; this deadline is a Homebrew policy, not a recovered
factory transport timeout. Tick arithmetic supports DWORD clock wrap.

On an attached link, explicit release is allowed after granted or unknown
acquisition, matching the factory cleanup attempt. The first error remains as
cause evidence across cleanup. A confirmed release permits a new acquisition.
Disconnect invalidates ownership and prevents both new requests and cleanup
writes. Reset is initialization for a newly established owner session, not
proof that an unknown hardware owner has released sound use. A real owner must
recover and reestablish exclusive transport before reset/reuse. The module is
single-owner state: the future controller must serialize its calls.

`validate-speech-use.py` compiles and executes the production ARM implementation.
It executes the complete original worker with an empty navigation body for all
16 combinations of start/end acknowledgment on attempts 1, 2, 3, or absent.
Its original packet construction, retry loops, flag tests and cleanup execute
unchanged. OS wait/event, transport, log/heap/mutex, CRT memset and Nuance
configuration boundaries are fixtures. The original receiver is also executed
for both events at sizes 3, 4, 7, and 257. Fault checks cover early/late events,
wrong and untrusted input, stale completion, short/failed writes, disconnect,
deadline, epoch wrap, clock wrap and preservation of failure evidence.

This module is not yet connected to the CE controller or a synthesis engine.
It supplies no voice window, body decoder, priority/preemption, audio routing,
microphone ownership or physical speaker proof. VUI recognition uses different
requests (including display bytes) and is outside this TTS-only module.
Factory navigation prompts and full replacement readiness remain unverified.
