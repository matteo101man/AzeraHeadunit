# Owned prompt and slot preparation

Factory HGAVoiceHandler 0x44520 splits adjacent top-level bracketed prompts,
retains nested brackets, copies slot arguments, and rewrites <slot> or <slotN>
as (d.0K), where K is the occurrence within the current prompt segment.
A standalone slot is sent through SpeakText; an embedded slot is supplied
in the PlayPrompt argument array. Empty standalone values do not speak.
The helper also contracts the first occurrence of each digit phrase from
9 100 through 2 100 by removing the space and 1, yielding e.g. 900.

The maintained renderer copies bounded canonical non-navigation plans into
up to eight owned segments. Each segment has prompt/text type, copied text,
and up to ten copied SDK argument strings. It preserves per-segment argument
order and restarts occurrence numbering for each segment. Whole-record
canonical validation prevents modified templates from bypassing navigation
exclusion. Argument epochs, presence mask, lengths and terminators are checked
before parsing. Missing referenced values reject and clear the entire output,
including earlier completed segments; unlike the factory, they are not silently
substituted with empty strings. A present empty embedded value remains empty,
and a present empty standalone value skips speech. No pointers into the input
frame escape. Allocate output off the CE worker stack and keep it distinct
from the frame input.

All 158 production ARM checks pass: fixed, single-slot, paired-slot and
standalone-plus-prompt preparation, number contraction, empty and absent
values, tampered/stale/invalid data, cleared partial work and copied-data
retention. All 140 retained factory rows are also rendered with explicit
fixture argument values to verify the actual template corpus fits the bounded
parser. This does not prove those fixture values were recognized or valid
hardware command parameters. Original helper ARM is not executed here.

The separate native probe passes all 273 checks. It performs
entry/capture/result/transition/history
checks, prepares the restored Phone prompt, and prepares the slotted AM
frequency fixture with expected placeholder text and copied 900 argument.
It then rejects a missing argument and completes history/dialogue/engine/
module cleanup. Prepared slot prompts are not played by this probe.

The separate owned playback dispatcher now binds segments to SDK
PlayPrompt/SpeakText; see SPEECH-PLAY-NOTES.md. Cancellation during playback,
factory KIA-dealership pronunciation override, SDK slot-name mapping,
subsequent dialogue Run, main-app integration and controller action delivery
remain pending. No supplied speech, populated native result slots, audible
output from prepared slot prompts or physical car readiness is claimed.
Navigation remains excluded; startup takeover remains disabled. The private
native probe executable is excluded from the development ZIP.
