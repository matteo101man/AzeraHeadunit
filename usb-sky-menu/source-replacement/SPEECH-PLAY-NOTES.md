# Owned SDK prompt/text playback

The playback owner prepares canonical non-navigation frames into owned bounded
segments, resolves the exact required PlayPrompt/SpeakText exports from the
session-owned SDK module, and invokes the configured PPL in segment order.
Prompt arguments point only into the owned render record during synchronous
calls. Fixed prompts use NULL with zero argument count. Standalone text uses
SpeakText; a following prompt uses PlayPrompt after text returns.

The owner is serialized on a dedicated worker with storage off the CE stack.
It requires a matching session epoch and ready engine/library, live dialogue,
no active Run/Stop and no live result. Session CREATING blocks dialogue Run
and teardown across playback. Duplicate jobs are refused until a completed
job is explicitly cleared. Clear refuses active or UNKNOWN jobs. Export or
preparation failures occur before any SDK playback and permit later valid
resolution. SDK errors retain UNKNOWN session/job ownership and the original
cause; partial playback is never replayed or cleared through guessed cleanup.
A revocation observed between synchronous calls prevents later segments.
There is no independent in-flight prompt cancellation API yet.

All 19 compiled ARM checks pass for copied argument dispatch, fixed prompts,
SpeakText-before-PlayPrompt order, duplicate/clear/Run/close guards, missing
arguments/exports, epoch/authority readiness, partial failure retention and
between-segment revocation. SDK exports are fixtures in this validator.

The separate native probe passes all 281 checks. It retains default entry,
synthetic capture, SDK
result, dialogue transitions, history and renderer checks. It then plays
an explicit AM-frequency fixture through PlayPrompt with copied 900 argument,
and an XM-category fixture through SpeakText then PlayPrompt. Output sample
counts increase after each job. The entire sequence reports five output
open/close cycles, 58 submissions and 111838 samples, including earlier
entry/listening output. The probe requires full result/dialogue/
engine/module cleanup to claim success. Fixture strings are not recognized
speech or controller command parameters. Output submission/completion does
not establish audible playback or physical headunit readiness.

Result-slot-name mapping, KIA-dealership pronunciation override, in-flight
prompt cancellation, subsequent Phone/DialNumber Run, main-app worker
integration and verified controller action delivery remain pending. Navigation
remains excluded and startup takeover is disabled. Private test executable
and original SDK/resources are excluded from the development ZIP.
