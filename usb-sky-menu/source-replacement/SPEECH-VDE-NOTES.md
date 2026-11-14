# Speech dialogue-device callbacks

The maintained 28-byte VDE table has the recovered size, context and five
callback slots from factory initializer 0x449b4: context (0x486c8), pronunciation
(0x488f4), address string (0x4849c), list (0x484d0) and command (0x41a34).
The validator executes actual original ARM context callbacks for IDs 98 and 99,
then compares maintained paths, return values and untouched length/type outputs.
Both paths intentionally preserve the original ENU locations. Language-general
replacement resources are a separate unresolved requirement.

IDs 98 and 99 resolve the factory end and global-command context files. Other
original context branches construct navigation/address grammars, including
house-number, state, city and external DiskA2 resources. Those requests return
failure with a null path. Pronunciation, unmatched-address and address-list
callbacks likewise refuse without resolving paths, calling navigation APIs or
reading supplied address/list text. They do not return the original fake
unmatched-address success or Release_note fallback. Navigation is excluded
from replacement acceptance; these refusals are intentional scope changes.

The command callback requires a synchronous injected provider. It copies the
command and a null-terminated vector of at most ten strings, each with at most
511 bytes before its terminator. Records contain no SDK pointers and carry
session epoch and monotonic sequence. Empty strings are preserved. Null vectors
mean no slots; vectors missing their bounded terminator and oversized strings
fail before provider execution. The owner retains the copied record through
return and retirement, until the next callback or confirmed SDK release.

The original command callback 0x41a34 interprets strings, reformats parameters,
changes dialogue state and sends VoiceHandler notifications. This module only
provides the ownership and provider boundary. It does not reproduce those
actions. A production provider must implement required non-navigation commands
and reject navigation/unknown actions; no default no-op sink is supplied.
GM_OK confirms provider processing, never physical hardware completion.

One worker must serialize SDK calls, provider execution and retirement. Missing
providers and zero epochs prevent binding. Early calls poison the owner and
prevent later binding. Reentrant calls, provider failure, sequence overflow,
revocation during processing and invalid data latch failure and stop callbacks
without replay. Retiring the owner preserves table/record storage for SDK
lifetime; reinitialization is permitted only after confirmed SDK release.

82 compiled ARM checks cover original resource comparison, table layout,
navigation refusal, provider requirement, copied-vector lifetime, length/count
limits, epoch/sequence, early calls, retirement, reentrancy and failure. The
report seals producer, original binary and maintained source bytes. File paths
are not opened in this ARM harness. A separate native dependency probe now
proves VDE construction/cleanup. Live SDK dialogue callback invocation,
command interpretation, thread composition, controller delivery and physical
voice acceptance remain unverified. The main application does not use this
table yet, and startup takeover remains disabled.
