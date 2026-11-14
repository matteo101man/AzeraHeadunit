# Generic prompt callback composition

`runtime/speech-prompts.c` provides the recovered 16-byte generic table: size,
stable owner context, prompt begin and prompt end. Both callbacks take
`(context, prompt, stringSlots, slotCount)` on ARM. The factory passes those
four words through a synchronous window message. Begin sends 0x8010/subtype 2
when slot count is nonzero, invokes dialogue policy 0x414c0, updates PTI/beep
flags, then sends 0x8009/subtype 0. End sends 0x800a/subtype 0. The original
always returns zero even if its OS send fails.

The maintained adapter copies prompt text and up to ten dynamic slots before
calling its providers. Each string is limited to 511 bytes plus terminator.
The owned 6164-byte record includes epoch/sequence, count, a slot-present mask,
a prompt-present bit and inline dialogue/prompt/slot bytes. It has no SDK
pointers. Null and empty slots remain distinct; UTF-8 bytes are copied intact.
Nonzero count requires a valid slot array. Begin requires a prompt; end permits
a null prompt. Sequence numbers cannot wrap.

Begin obtains a borrowed dialogue name through an injected API and immediately
copies it; GM_OK with a null name becomes `<null>`, matching wrapper 0x42e40.
A nonzero provider status stops the callback before notification or policy.
It preserves
the original ordering while invoking the actual maintained dialogue policy.
PTI state recognizes the original 17-byte `<press_PTI(d.name` prefix. With mute
off, the four exact factory beep tokens clear suppression. Stream 0x8006 also
clears suppression, whereas 0x8007/0x8008 leave it unchanged. A matching epoch
is required. These are dialogue flags; actual PCM/audio authority remains a
separate dependency.

The name API, notification sink and dialogue event sink must be bounded and
serialize on the owner worker. Notification providers receive the copied
record synchronously; they must copy anything needed beyond the next callback.
The record remains stable after callback return until another callback begins.
No default empty production provider is supplied. The separate SDK name
provider now resolves `lhs_pakDlgBorrowName` with guarded module lifetime;
its owned-dialogue invocation and application/controller sinks still need
composition. The engine root is not a valid substitute for that dialogue handle.

Refused generic callbacks return one, an explicit difference from the original
unconditional success. Invalid copies fail before notification or policy.
Provider failures, uncertain results and reentrancy latch failure without
replaying partially delivered notifications. Revocation observed after a
provider call stops further work. Generic revocation retires the associated
dialogue policy; stable owners/tables must live through SDK shutdown. Rebinding
is refused. No SDK thread/reentrancy behavior has been established yet.

96 original ARM cases verify callback tuple, dynamic-slot/policy/begin order,
end notification and PTI/beep flags. 523 maintained ARM checks replay those
observations and execute the composed policy, then cover independent copies,
UTF-8, null versus empty slots, source lengths, slot budgets, provider failures,
unknown outcomes, reentrancy, sequence exhaustion, stream flags and retirement.
The composed slot/event/begin trace also verifies a real maintained `>dial<`
transition with fixture event/notification sinks. It does not dial a phone.
Package gates tie all evidence to current producers/runtime and the original
VoiceHandler binary. Native SDK invocation, native callback threading, real
UI notifications, phone control and physical readiness remain pending.
