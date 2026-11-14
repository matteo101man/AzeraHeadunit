# Retained speech engine lifecycle

`runtime/speech-engine.c` now owns the SpeechPAK root, plain PPL, configured PPL,
VAD, VDE and CNC handles. It is not yet connected to the main controller or a
native engine invocation. A retained DLL binding now has separate original-ROM
loader evidence in `SPEECH-LIBRARY-NOTES.md`. Readiness here means the supplied engine API completed its
initialization calls; it does not establish a working replacement voice feature.

The owner pins the six loaded assets before its first engine call, copies the
callback table structures into stable owner storage, and advances one native
call per worker step. The callback context pointers themselves remain owned by
their providers and must remain valid until engine and callback activity end.
No caller may reinitialize or discard an owner with live or uncertain handles.

Initialization follows original HGAVoiceHandler `0x449B4`:

1. CreateSpeechPAK with configuration, profile, DSM, service, audio-input and
   audio-output callbacks, zero reserved argument and an output root handle.
2. Create a plain PPL with null prompts, then a configured PPL with prompt bytes.
3. For ENU, create VAD with prompt, phonebook and voice-tag bytes.
4. Create VDE with configured PPL, prompts, two zero arguments, generic/stream
   callbacks and VDE callbacks.
5. For ENU, create CNC with prompts and generic/stream/CNC callbacks.
6. Append `_expert` when the persisted expert setting is zero, then select
   abbreviation dictionary 2.

Expert settings must be explicitly supplied as zero or one; reading, defaulting
and safely persisting that setting remain integration work. ENU enables the
recognition contexts, matching factory startup; FRC/SPM still initialize VDE.
The callback size prefixes are 28/36/36/16/24/40/28/12 bytes for service, input,
output, generic, stream, VAD, VDE and CNC respectively. Required callbacks and
contexts must be present; unused trailing VAD fields and the factory-null CNC
callback are allowed. The typed API signatures capture actual ARM argument
order, including stack arguments. No original process is called or patched.

On failed creation, the owner retains returned handles and its asset pin. It
does not retry the call. A creation with no identifiable output leaves an
orphaned/unknown owner: freeing input buffers through guessed cleanup is
forbidden. Explicit close follows original `0x454FC` order: VDE, VAD, CNC,
configured PPL, plain PPL, root. It stops at the first error and retains all
remaining ownership, unlike the factory cleanup which proceeds to free input
buffers even after a close error. If an error also clears a token, the release
outcome is ambiguous and further cleanup cannot be declared successful.
Successful close requires each output handle to be cleared before unpinning.
First failure cause survives cleanup. Before close, the caller must stop active
synthesis/recognition and finish callback-owned I/O; this module has no playback
or recognition entry points yet.

`validate-speech-engine.py` passes 184 compiled ARM checks. It executes the
actual original initializer, including callback table construction, through
CreateSpeechPAK/PPL/VAD/VDE/CNC calls for all three languages. It compares every
creation argument with the maintained implementation, including pointers
normalized to their owning handles/tables. It also executes original cleanup
to compare its close sequence. OS, CRT, asset loading and engine DLL operations
are fixtures, so this is not native speech initialization proof. Tests cover
startup cancellation, copied callback tables, invalid configuration, every
creation/options failure, unknown output handles, every close failure,
explicit cleanup, pin retention and ambiguous token release.

The exact retained DLL exports now bind. Next, implement and verify service/file/
audio/generic callbacks, guard process and hardware ownership, and initialize
the engine in the original-ROM Homebrew worker. The native asset and PCM
reports provide their separate read/cleanup and wave-buffer evidence; they do
not prove a functioning composed speech engine. Microphone, real audio authority,
navigation prompt priority and physical speech checks remain outstanding.
