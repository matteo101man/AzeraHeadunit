# Non-navigation voice transition plans

The factory QuickDialogueCreatorData.c contains 251 rows. The reviewed
partition retains 140 rows for phone, radio/XM, media, display, voice settings,
menu/help and shared controls; 111 address/POI/map/route rows are excluded.
The generator requires the exact factory file hash and emits the complete
partition with explicit deny tags. It never edits factory resources.
Display day/night/auto plans are retained, but factory map/display behavior
must be mapped to the replacement display backend before execution.

The production planner takes a bounded owned SDK choice, matching epoch and
non-navigation current context. It clears the full output on rejection. It
copies the event, prompt and target dialogue into owned arrays, plus original
row index and domain. It marks prompts requiring slot data, generic selectors,
control events and dialogue-history references. Shared controls inherit the
non-navigation context. No SDK pointers escape, and no hardware calls occur.

The first matching factory row is preserved, including the s1 suffix alias
rule from original HGAVoiceHandler 0x44468. Unknown choices intentionally reject
instead of the factory's index-zero Back fallback. Navigation rows always
reject, even though original configuration still contains their vocabulary.
History references such as dialogue[-0] are copied and flagged, not resolved.
Slot placeholders are identified, not expanded or played with invented values.
Target dialogue names are copied; choosing VAD versus CNC and constructing
subsequent SDK dialogues remains the worker's next integration step.

All 270 ARM checks pass. The validator executes the original lookup routine
with a private factory-loaded table and CRT string hooks, then compares each
factory row against compiled production output or explicit navigation denial.
It also checks dynamic aliases, stale/invalid choices, malformed lengths,
embedded terminators, unknown events, history/selector tags and owned-copy
retention. The partition, generator, production sources and original binary
are pinned in the reports.

The private native probe passes all 250 checks. It feeds the copied cancellation result through this
planner after the actual SDK result call, permits only an allowed owned plan
or an explicitly cleared unsupported result, and separately checks radio
fixture acceptance and map fixture denial. It also runs default entry prompt,
synthetic capture, Run/Stop/result and cleanup. This is planner integration
with cancellation evidence, not recognized-command or action-delivery proof.

Main-app worker integration, slot expansion, history traversal, subsequent
dialogue/confirmation flow and verified controller commands remain pending.
Physical headunit/car acceptance remains unverified. Startup takeover remains
disabled. Private probe executables and original SDK/resources are excluded
from the development ZIP.
