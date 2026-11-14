# Reusable joined voice-turn collection

The turn collector consolidates SDK result creation, actual-choice frame copy
and result close after the Run and Stop workers have both joined. It requires
a completed successful session run, no active Run/Stop, no live result and a
ready exact-epoch result binding. A job may collect only once until explicitly
cleared. The output owns the complete non-navigation frame and arguments;
result handles and SDK pointers do not escape.

GM_OK from collection means the result lifecycle completed. The disposition
separately distinguishes a supported owned frame from a cleared unsupported
choice. SDK getter errors are not promoted to unsupported-choice success:
the known live result is closed first and its diagnostic remains on the result
and turn. A failed create or close retains UNKNOWN ownership and forbids clear,
replay or guessed cleanup. Clear refuses active collection and UNKNOWN jobs.
A previously failed result binding must be repaired through its owner lifecycle
before another collection. This helper does not start Run, invoke Stop, play
prompts or deliver controller commands.

All 17 compiled ARM checks pass for successful copy/close, unsupported
navigation, duplicate/reentrant collection and clear, unfinished Run/Stop/join,
stale epochs, ambiguous create/close and getter/partial-slot errors. SDK result
calls are fixtures in these tests.

The separate native probe passes all 287 checks. It invokes the collector
after actual MainMenuVAD
Run/Stop join, verifies closed result ownership, refuses duplicate collection
and clears the retained frame. It then separately recreates an SDK result for
the existing copy/slot checks and continues native dialogue transitions,
history restoration, renderer and explicit fixture PlayPrompt/SpeakText through
full cleanup. The actual collected result comes from cancellation; populated
recognized speech slots and command delivery are not claimed.

Main-app worker integration, subsequent Phone/DialNumber Run, populated native
slot recognition, prompt cancellation and controller action delivery remain
pending. Navigation remains excluded and startup takeover is disabled. The
private probe executable and original SDK/resources are excluded from the ZIP.
