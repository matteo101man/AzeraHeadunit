# Factory phone-menu entry prompt

Recovered HGAVoiceHandler FUN_45730 creates CNC MainMenuVAD and invokes
FUN_44520 with the configured PPL at root offset 4, before dialogue Run.
QuickDialogueCreatorData.c selects <F_say_command>. FUN_44520 calls
lhs_pakPplPlayPrompt(ppl, "<F_say_command>", NULL, 0) for this fixed prompt.
The ENU prompt definition uses the existing commandplease.adpcm resource.

The maintained entry owner resolves that exact export from the session-owned
SDK module and invokes the configured PPL. The owner is serialized on a
dedicated worker. It refuses stale epochs, duplicate entry, active Run/Stop,
completed runs, live results, revoked sessions and incomplete engines.
Session CREATING prevents Run and session teardown during synchronous
playback. Successful playback restores LIVE. Failed playback retains UNKNOWN
ownership with the SDK cause and forbids replay or guessed teardown.
No independent prompt cancellation API is implemented yet. Initialize once;
do not reset the entry record to replay within an existing dialogue.

All 92 compiled ARM checks pass, including 71 existing session/CNC lifetime
cases and 21 entry readiness, exact-call, reentry, revocation and failure cases.
SDK playback is a fixture in these tests; native evidence is separate.

The native original-ROM test passes 247 checks with factory expert flag 1,
which matches the factory-created default expert_mode.bin value and does not
append the _expert suffix. Before capture starts, the entry call returns
success after output submissions. Overall output has two open/close cycles,
13 submissions and 24938 samples. Then five synthetic zero frames (5500
samples) are consumed and returned, Run/Stop join, bounded result/empty-slot
query succeed, and all owned resources close. This proves SDK audio submission
and completion, not audible output or a recognized spoken phrase.

An earlier probe used flag 0, which appends _expert per factory FUN_449b4.
The prompt call returned success with one open/close and no submitted samples;
the explicit audio-submission assertion failed. That exact report is archived
under speech-entry-native-runs. It is distinct from default-mode success and
is not promoted to full workflow acceptance. Do not infer a driver failure
from the expert-suffixed silent call.

The main application has not integrated the entry/listening worker. QDC
transition selection, recognized phrase and populated slot evidence, controller
notification/audio authority, physical microphone and car acceptance remain
pending. Navigation is excluded and startup takeover remains disabled. The
private test executable is excluded from the development ZIP.
