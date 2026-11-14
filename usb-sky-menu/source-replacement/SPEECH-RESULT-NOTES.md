# Owned dialogue results

The maintained result owner binds the exact session SDK module and resolves
lhs_pakDlgCreateResult, lhs_pakResBorrowUserChoice, lhs_pakResBorrowSlotStringValue
and lhs_pakResClose. Its
binding pins session/module lifetime. Result creation requires completed
successful Run/Stop, no active call, the current epoch, a live dialogue and
the matching ready engine. Callers serialize result work after joining the
worker. A live or uncertain result blocks another Run and dialogue cleanup.

The choice is copied into an owned 512-byte record with epoch, length and
valid flag. Failed/null/empty/unterminated data never publishes a valid record.
No SDK string pointer escapes. Result close occurs before dialogue close;
clearing the result binding occurs before releasing the session SDK reference.

The original SDK result-close export clears its input handle even when its
inner close returns an error. The maintained owner restores the original
token and retains UNKNOWN state on that uncertain outcome, preventing replay
or guessed release. Failed constructors retain their session lifetime pin.
A failed borrow can still close the confirmed owned result, but never
publishes a choice.

Slot queries copy a bounded 64-byte key and the returned array of up to ten
strings, each within 512 bytes including termination. These are explicit local
storage limits; larger results are rejected, never truncated. Empty strings
remain present values; a successful zero-count query is an empty slot. SDK
errors publish no record. Null arrays/entries and unterminated values clear
all partially copied data. Neither the SDK array nor its string pointers escape.
Slot data remains owned after result close. No slot data is logged.

The validator passes 85 ARM checks: production ownership/fault boundaries
and actual original SDK result exports with fixture virtual methods. These
verify stale epochs, pending Run/Stop, reentry, module pins, bounded copying,
copy survival after SDK close and ambiguous constructor/close outcomes.
The original ARM exports independently confirm output-pointer ABI, borrowed
choice semantics, slot array/count output-pointer ABI and unconditional handle
clearing by result close. Slot tests cover zero/one/ten values, oversized counts,
null entries after partial copying, empty/511-byte/unterminated strings,
invalid keys, revocation and copy survival after SDK close.

The separate original-ROM cancellation probe passes all 243 checks:
`PASS result native T243 S0 E0 K0 R1 N1 P1 A0 I0 O0 F0 B5120 Z4096 G0 V0 Q0 J2 U0 H0 D0 L0 C0 X0 M0 W0 Z0`.
It constructs the engine and phone main menu, executes Run/Stop, joins,
creates a real result, copies a nonempty terminated choice, queries s0.number
and verifies an empty/missing slot after cancellation, closes the
result, verifies the copy survives and completes dialogue/engine/module
cleanup. Source, producer, probe, resources, host and ROM bytes are sealed;
there are no private exceptions or fatal reports. The probe logs no choice
or phonebook contents. Its executable and original SDK/data are excluded
from the development package.

This proves a cancellation result's ownership, not speech recognition.
Populated native slots, recognized phrases, phone/media command semantics, controller
integration and physical audio arbitration remain required. Navigation and
address commands remain excluded from the replacement's feature scope.

Commands:
```
python usb-sky-menu/source-replacement/validate-speech-result.py
python usb-sky-menu/source-replacement/build.py --component speech-result-test
python usb-sky-menu/source-replacement/run-speech-result-native.py
```
