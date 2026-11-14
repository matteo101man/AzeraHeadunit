# Phone and training prompt transitions

`runtime/speech-dialogue.c` implements the original VoiceHandler policy at
0x414c0. The 42 rows at 0x57058 are recovered into
`speech-dialogue-table.h`, preserving row order and the four fields: initial
prompt prefix, subsequent prompt prefix, dialogue prefix and emitted event.
These rows handle phone numbers, text tags, voice tags and training. No
navigation rows occur in this table. Existing navigation assets and binary
files are preserved separately; navigation remains outside replacement scope.

The original generic prompt-begin callback 0x41700 gets a borrowed dialogue
name via `lhs_pakDlgBorrowName` (wrapper 0x42e40 substitutes `<null>`), invokes
this policy, and then sends its prompt notification. The maintained generic
adapter now invokes this policy in that order; see `SPEECH-PROMPTS-NOTES.md`.
The composition is not yet linked to the main application or passed through
a real SpeechPAK callback.

The worker tracks delayed-rule index, dial continuation and prompt suppression.
`DialogDialNumber` / `<please_continue(d.block)>` starts continuation. Other
prompts in that dialogue preserve it until `<number_please>` emits
`>correction<`; changing dialogue clears it. Non-`Dialog` names skip transition
rules without discarding a delayed rule. A matching delayed rule emits its
event; unrelated `Dialog` prompts reset the pending index and scan the rows
again in original order. Prefix matching and the original immediate versus
delayed distinction are preserved. For example, the beep/training rule first
waits for `<train(d.utterance[x++])>` before emitting `>TRAINING_WORD<`.

Immediate events require an available speech prompt handle, matching the
factory root + 4 check. Delayed events and number correction use their original
behavior without that check. `>PTI_PRESSED<` clears suppression even when no
prompt handle exists. This flag is local dialogue policy state; it is not
actual speaker authority and is not yet connected to PCM suppression.

An injected bounded event sink must consume/copy the static event identifier
before returning. No empty sink is supplied as a production implementation.
Failed or uncertain sink results latch failure and prevent replay. Reentrancy
latches failure, and revocation observed after a sink call stops remaining
transitions. All calls must serialize on the owner worker outside the UI lock.
SDK callback/reentrancy behavior remains unverified. Stable ownership extends
through SDK shutdown. Retired owners cannot rebind; reinitialization requires
all SDK references to have ended.

Null dialogue/prompt inputs are inert, matching the original. Non-null inputs
must be readable through their terminator and are bounded to 511 bytes.
Invalid or mismatched epochs cannot emit events. Known event delivery failures
and unknown delivery outcomes are retained rather than guessed as success.

The original validator executes real ARM instructions for 105 sequences,
recording event order, delayed index, continuation and suppression with fixture
string helpers and event dispatch. The maintained validator compiles and
executes ARM code and compares every recorded step, then checks length bounds,
epochs, sink failures, reentrancy and retirement: 332 checks pass. Package
gates bind all reports and recovered rows to original/producer/runtime hashes.
This evidence does not establish native SDK initialization, generic callback
argument marshalling, controller actions, recognition or physical readiness.
