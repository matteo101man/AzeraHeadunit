# SpeechPAK stream callback event adapter

`runtime/speech-events.c` implements the recovered 24-byte stream table:

| Word | Factory address | Maintained behavior |
|---|---|---|
| 0 | size | 24 bytes |
| 1 | caller context | stable event owner |
| 2 | 0x41918 | enqueue message 0x8006 |
| 3 | 0x4197c | enqueue message 0x8007 |
| 4 | 0x419cc | enqueue message 0x8008 |
| 5 | 0x48218 | empty diagnostic, returns zero |

These are notification callbacks, not file or PCM callbacks. The original
first three find the `VoiceHandler` window and synchronously send the listed
message with zero wParam/lParam, zero flags and infinite timeout. They return
zero even when the OS call fails or no window exists. The first also clears
the global dialogue suppression word at root + 0x2c when the root exists.
The fourth looks up dialogue context and calls the original empty function
0x47ce4. No functional stream data is passed through it.

The replacement queues 16 inline message/epoch/sequence records for eventual
worker delivery. It avoids factory window names and unbounded synchronous
calls. Sequence numbers cannot wrap. Queue saturation permanently latches a
failure and refuses subsequent callbacks and draining; the owner must stop
the SDK rather than continue after a lost lifecycle event. Refused callbacks
return 1, a deliberate policy change from the factory's unconditional zero.
No retries occur inside the adapter. A wrong session cannot consume events.
Retirement zeroes the pending queue, preserves diagnostics, leaves callback
addresses/context stable and permanently refuses further functional callbacks.
The fourth diagnostic callback remains an empty successful operation.

All methods require external serialization on one worker. No lock or thread
claim is made here. SDK callback threading and reentrancy must be established
before composition. Keep owner memory alive until SDK close completes; never
reinitialize a retired owner while the SDK retains its table. A consumer must
recheck session authority before acting on a previously popped event.

The original suppression word, generic prompt/event tables, VAD/VDE results,
dialogue policy and controller dispatch are not implemented by this adapter.
In particular, consuming 0x8006 must eventually clear the maintained dialogue
suppression state before affected prompt handling. This module is not wired
into the application or passed to the real SDK yet. No initialization or
voice feature readiness follows from the table alone.

Validation executed 58 checks against actual original VoiceHandler ARM
instructions with fixture OS/window and dialogue-context lookups, and 157
checks against compiled maintained ARM code. The latter cover the table ABI,
inline values, ordering, four full ring wraps, invalid inputs, wrong sessions,
saturation, sequence exhaustion, permanent retirement and stable table
lifetime. The package gates both reports on current producer/source and
original binary hashes. These are ARM component checks; no native speech
engine, real microphone/speaker, controller integration or physical tests.
