# Factory Nuance route for Hey Jarvis: external API research

Research date: 2026-10-06. Scope: primary developer/vendor publications and original implementation reports, with no SDK installation or executable downloads. Local OEM ABI tracing is owned by the capability investigation; no UI or backend files were changed here.

## Finding

The VoCon 3200 family can recognize a custom bounded vocabulary on Windows CE, so recognizing the phrase “Hey Jarvis” is technically plausible. **Public sources found in this investigation do not supply the exact old SpeechPAK/VoCon ARM ABI required by this headunit.** They also do not establish that the installed Hyundai contexts accept a custom wake phrase or support unattended listening.

A 2005 original implementation paper describes a VoCon 3200 engine running on WinCE, BNF+ recognition contexts, built-in grapheme-to-phoneme conversion and online grammar compilation, and ranked results with confidence scores. That establishes capabilities of that family/version, not that every feature or compiler is shipped in the Hyundai runtime. [Original ISCA paper, section 3](https://www.isca-archive.org/interspeech_2005/chou05_interspeech.pdf).

## Exact target and the limits of public examples

The local capability agent supplied these exact recovered names and observations. They are local evidence, not declarations obtained from a public SDK header:

| Local symbol | Evidence supplied by local tracing | Still needed |
|---|---|---|
| `lhs_CreateSpeechPAK` | 11 ARM32 arguments | All argument meanings, callback/allocator layouts, return/ownership contract |
| `lhs_pakCreateCnc` | 7 arguments including developer-handle output | Configuration formats and lifetime |
| `lhs_pakDevCreateDialog` | Developer handle, dialog name, output dialog handle | Available dialog definitions and whether a new definition can be created |
| `lhs_pakDevAddWordsToSlot` | Developer handle, slot name, word array, count | Word record layout/encoding, slot semantics and accepted phrase format |
| `lhs_pakDevCommitChangesToSlots` | Export exists | Commit lifetime and failure conditions; whether modifying an existing slot achieves wake recognition |
| `lhs_pakDlgRun`, `lhs_pakDlgCreateResult`, `lhs_pakResBorrowUserChoice` | Runtime/result entry points | Callback/result schema, confidence/rejection semantics, start/stop/reset/rearm |
| `lhs_asrCreateCtxFsmFromBinBuffer` | Installed VoCon API export | Binary context version/layout, model compatibility, buffer lifetime and required handles |
| `lhs_asrCreateRec`, `lhs_asrAudioSourceSupplyData` | Installed VoCon API exports | Recognizer/audio initialization ABI, PCM format and frame ownership |

Target files are `speechpak_hyundai_api.dll`, `vocon3200api.dll`, and the local model `acmod3200_car_ENU_f16_compact_lew2.dat` (16 kHz). They must not be replaced with modern desktop/robot runtime DLLs. The existing model and compiled contexts alone do not define a new grammar or initialize an ASR object graph.

Exact-symbol searches for all the principal `lhs_` functions above returned no public prototype/header result. Earlier searches using guessed `SpeechPAK...` or uppercase `LH_ASR...` spellings likewise produced no usable ABI. No symbol declaration has been invented to fill those gaps.

Chant's own VoCon 3200 V4 example selects its wrapper API, engine location, acoustic model and CLC model before training. It demonstrates that recognizer version and language/model resources are explicitly selected. Its `SetStringProperty`/`StartTraining` interface is a separate commercial wrapper, not this headunit's `lhs_pak` C ABI, and the sample models are newer `acmod4`/`acmod3` resources. [Chant vendor example](https://www.chant.net/support/knowledgebase/howtos/h071121).

The Buddy robot vendor's SDK guide documents converting a BNF file to an FCF context with `grmcpl.exe`, model selection and a parameter file. Its English example uses an `acmod6` model; it therefore supplies a useful name for the compiler family, but **no binary compatibility evidence** for `acmod3200`, the Hyundai context container, or the installed `lhs_asrCreateCtxFsmFromBinBuffer`. The guide references an accompanying grammar-formalism HTML file in the tool archive; no archive was installed or executed during this task. [Buddy SDK user guide, BNF compilation appendix](https://www.buddytherobot.com/Uploads/SDK/User_guide.pdf).

## Local firmware progress after public-source research

The local ARM trace now establishes a potentially useful existing mutable path: `LineSelUser` uses `s.line_userselection`, and the OEM inserts lowercase/uppercase UTF-8 names into that slot. A separately owned dialog bridge and original-wrapper ABI fixtures pass 17 cases. This narrows the grammar problem without proving spoken wake recognition or continuous listening. See [the isolated prototype](../prototypes/nuance-wake/README.md) for the verified signatures and remaining initializer/audio callback work. No new compiler is required if the installed context actually accepts the dynamic phrase and produces a valid acoustic result; that remains to be demonstrated.

## Components to recover before calling this working

1. A version-matched SDK header/sample, or complete equivalent ABI tracing for engine creation, callbacks, allocators, model handles, PCM supply, results, teardown and errors. Matching symbol names alone are insufficient.
2. Either a compatible grammar compiler/context generator and its language resources, or a verified online grammar-construction API available in the installed DLLs. A `.bnf` text file is not a replacement for an opaque binary FSM buffer.
3. A legitimate custom grammar/dialog or proven mutable slot path for “Hey Jarvis” and a small command set. A function that adds names to a fixed contacts/music slot does not necessarily add a global command or wake rule.
4. Verified microphone PCM capture and routing while radio/Bluetooth continue playing, with exact sample format, bounded buffering and OEM call/voice-session coexistence. Navigation voice playback is output and does not by itself provide microphone input.
5. Continuous listening/rearm, voice-activity boundaries and rejection thresholds. A push-to-talk command recognizer forced to choose a best result can incorrectly classify music or unrelated speech; a custom wake must be validated against negative audio as well as matching speech.

## Concrete validation order

First reuse a known OEM context and OEM initialization sequence in an isolated harness. Feed a short known-format speech file and verify genuine text/choice and confidence/rejection results, with correct teardown. This resolves ABI and model compatibility without relying on live microphone routing.

Next build/load a separate small custom context, or demonstrate an isolated mutable developer slot with documented compatible semantics. Feed multiple recordings of “Hey Jarvis,” different speakers, silence, unrelated speech and music. Log recognizer status, result and score; do not count DLL export resolution or context creation alone as recognition success.

Only after file recognition works, test short microphone capture while parked, then live listening with radio and Bluetooth playback. Measure processing time, rearm behavior and resource cleanup on close/calls/OEM voice. Keep the original contexts intact. The UI's “Yes?” bubble should respond to a verified accepted wake event; button/synthetic events can test animation independently but must not be described as voice detection.

For a subsequent “stop the music” command, the recognizer should return a small supported intent to the already verified source-control code. The wake phrase and command can be a combined utterance or a two-stage grammar, but their timing/timeout design remains an implementation choice after ASR is proven.

## Sources and References

1. [Chou, Interspeech 2005 original WinCE implementation](https://www.isca-archive.org/interspeech_2005/chou05_interspeech.pdf): VoCon 3200 BNF+/G2P/compiler/scored results; no public C header.
2. [Chant's VoCon 3200 V4 profile example](https://www.chant.net/support/knowledgebase/howtos/h071121): primary vendor wrapper example with explicit engine/model configuration; not the old Hyundai ABI.
3. [Buddy SDK user guide](https://www.buddytherobot.com/Uploads/SDK/User_guide.pdf): primary product documentation of BNF-to-FCF compiler workflow using newer models; not proof of backwards compatibility.
4. [Chant dynamic-vocabulary documentation](https://chant.net/support/documentation/speechkit/design/srapplications/dynamicvocabularies): distinguishes grammar compilation from list-choice substitution in a wrapper API; no equivalence to Hyundai mutable slots asserted.

Search coverage: initial eight query variations for exact APIs, VoCon 3200 SDK/WinCE, SpeechPAK and original developer examples, then exact recovered `lhs_` symbols and compiler/model queries. GitHub developer examples were inspected as leads; no third-party header or guessed signature was promoted as authoritative. Unindexed/licensed historical SDK material may exist, so absence from these public results is not proof that documentation never existed.
