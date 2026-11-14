# Native SpeechPAK root ownership

The emulator-only dependency probe now creates the original SpeechPAK root and
plain PPL through the maintained engine steps, then closes both through the
production cleanup order. It uses maintained service callbacks, CE private
storage and input/output tables. Exact completion is
`PASS root native T25 S0 E0 K0 R1 N0 P1 A0 I0 O0 F0 B2048 Z4096`.
The 25 checks include refusing name lookup on a partial root, blocking early
library unload/asset release, revoking audio callbacks, closing SDK handles,
releasing module references and clearing pinned assets/services.

The original ENU config/prompts and three model files are copied into disposable
RAM at their factory paths. Original host files are only read. Factory process
and path absence plus an emulator-only marker guard the probe. A private
synthetic sound-use grant supplies ownership for table setup; no microphone,
speaker output, synthesis or recognition is exercised.

CE's object store initially could not hold the acoustic model (CopyFile error
112). The guarded probe uses GetSystemMemoryDivision/SetSystemMemoryDivision
to allocate 8 MiB (2048 pages of 4096 bytes), retaining at least 32 MiB of RAM.
This changes only the disposable emulator session. API behavior is described in
[Toradex's CE memory-division documentation](https://developer.toradex.cn/windows-ce/knowledge-base/set-memory-division/).
No production application storage allocation was changed.

Earlier attempts are preserved under `speech-root-native-runs` in the candidate
directory. Missing models returned 0x87602004. Five original ARM file-size
helper cases establish that fopen failure yields that code, distinguish seek
and tell errors and verify successful file sizes. These are fixture API checks.
Configured PPL creation, after successful root/plain creation, returned
0x87602013. Its resource graph remains unresolved; the current passing probe
stops before that call. It does not claim a configured prompt library. A separate
configured-PPL probe now resolves that resource dependency and passes; see
`SPEECH-PPL-NOTES.md` for the stronger evidence and remaining limits.

Calling the native name getter with the new engine root caused a Data Abort at
SDK + 0x4764 on its null component. Factory callback ARM evidence now shows
that argument must be an actual dialogue handle. The maintained provider
requires a fully READY/DONE engine, VDE and a separately bound owned-dialogue
source. The current native probe explicitly
refuses partial-root lookup. It never invokes the getter. Native runners now
inspect the full boot log, since a truncated console tail can omit exceptions.

The runner seals probe/build/source/producer, native-host helper, ROM and all
fixture bytes, checks private completion and exceptions, and archives prior
observations. The package excludes probe executables and original fixtures.
Configured PPL and VAD/VDE/CNC construction/cleanup now pass separate native
probes. Live dialogue/name lookup, recognition execution, callback threading,
controller integration and all physical voice acceptance remain pending.
