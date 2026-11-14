# Native VDE dependency construction

The corrected SDK microphone-token adapter allows the original-ROM VDE
constructor probe to complete:
`PASS dialogue native T211 S0 E0 K0 R1 N0 P1 A0 I0 O0 F0 B5120 Z4096`.
The probe constructs root, both prompt libraries and VDE, sets suffix/dictionary,
then closes all handles through production cleanup, releases the input attachment,
unloads both SDK references and clears pinned assets. There is no private
exception or fatal report; exact source, probe, original/staged resource, host,
boot harness and ROM bytes remain stable. Prior failures are archived under
speech-dialogue-native-runs.

This dependency probe manually skips VAD/CNC and keeps recognition disabled.
The separate full-engine probe now constructs those components as well; see
SPEECH-ENGINE-NATIVE-NOTES.md. Neither probe creates or runs a live SDK dialogue,
performs recognition/synthesis, invokes the name getter or dispatches commands.
Native VDE construction is not evidence that global-context callbacks or command
semantics have been exercised. Bounded notification/policy sinks copy records;
the command provider copies then refuses every command. Navigation/address
providers are refused.

The former 0x87602001 failure came from the maintained microphone-open callback
misinterpreting the SDK's internal handle slot as a GM_SPEECH_INPUT owner. The
original SDK ARM constructor evidence and native error trace identify this
argument mismatch. A registered exclusive attachment now associates the SDK
slot with the maintained owner and preserves it through engine cleanup.

The current private fixture supplies exact config/prompts/models, 91 RealSpeak,
audio and dictionary resources, 82 ENU grammar files and two large read-only
voice-font copies. Disposable header paths are adapted for the read-only alias;
original files remain unchanged. CE object store is 20 MiB with at least 32 MiB
RAM retained. The physical headunit and original ROM remain untouched.

Name binding requires a provider of the current owned dialogue handle. Original
factory callback 0x41700 loads its context's first word and passes that dialogue
token to 0x42e40/lhs_pakDlgBorrowName. The root or VDE token cannot substitute
for it. Seventeen original ARM and 37 maintained checks cover this boundary;
no native name getter is invoked in this constructor experiment.

Live dialogue ownership/run/stop/close, generic callback threading, production
name source, command policy, recognition, controller delivery, real audio
arbitration and physical acceptance remain unfinished. Package gates require
the exact successful constructor evidence while keeping full replacement and
startup takeover disabled. Native probes and original SDK/resources are excluded.
