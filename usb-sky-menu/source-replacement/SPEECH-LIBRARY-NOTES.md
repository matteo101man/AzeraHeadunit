# Native retained speech DLL binding

`runtime/speech-library.c` resolves ten exact retained exports into the typed
ARM engine API: CreateSpeechPAK, CreatePpl, CreateVad, CreateVde, CreateCnc,
PplAppendSuffix, PplSetAbbreviationDct, DevClose, PplClose and Close (all with
their `lhs_`/`lhs_pak` export prefixes). The entire API becomes available only
after all ten resolve. A missing export leaves no partially published table.

The library belongs to one engine context. Both binding and unloading require
that owner to be empty, with no root/device/PPL handles, asset references or
orphaned ownership. Callers must use its API only for this owner and must retain
the library context until all engine and callback references end. All loading,
binding, initialization and cleanup operations belong on the worker under
process/hardware ownership guards, with no UI mutex held. The backend accepts
only bounded absolute paths; production integration must supply the verified
factory library path and must not expose arbitrary DLL paths through UI IPC.

Load failure is unavailable, including a fallback error when the OS returns
zero last-error. Missing-export cleanup releases the acquired loader reference;
if that release fails, ownership remains unknown. Failed normal unload keeps
the module and its API, records the first cause and refuses automatic retries.
Normal unload clears module, owner and API. Never initialize a context again
while it owns a module or uncertain resource. This is one owner-local guard;
the controller's process, singleton and sound-resource guards still need to
surround actual engine use.

`validate-speech-library.py` passed 79 compiled ARM checks. Loader APIs are
fixtures. Coverage includes all ten API slots, original export-name existence,
missing exports at every position, load/unload failures, partial-publication
refusal, every live owner state/handle and unknown ownership. It seals the
original API DLL SHA256 and maintained source hashes.

`run-speech-library-native.py` passed the private original-ROM probe with 48
checks. The actual CE LoadLibraryW/GetProcAddressW/FreeLibrary resolves ten
exports and their dependencies over three load/unload rounds. Live-engine
state and handle tests are synthetic and make no engine creation calls. The
final missing-DLL request correctly returns unavailable with native error 126,
no module, and an empty library state. No probe exception or emulator fatal
report occurred. Exact original DLL copies live only in a disposable host
DiskB fixture; its host-injected startup and emulator-only marker are test
setup, not factory autorun evidence. Original files remain untouched.

The observed imported dependency chain is:

- speechpak_hyundai_api.dll → rssoloapi.dll, vocon3200api.dll, COREDLL
- vocon3200api.dll → vocon3200rsrc.dll, COREDLL
- rssoloapi.dll → comrsrc.dll, combrk.dll, COREDLL
- combrk.dll → comrsrc.dll, COREDLL
- comrsrc.dll and vocon3200rsrc.dll → COREDLL

The runner copies and seals all six non-ROM DLLs and verifies originals,
staged fixtures, producer, probe and included source hashes after execution.
The private probe is excluded from the installation package.

This proves retained DLL loading and symbol binding, not SpeechPAK creation,
working callback implementations, language models/voices, synthesis, recognition,
microphone operation, navigation arbitration or physical readiness. Those need
the next composed original-ROM test. In particular, loading these DLLs does not
recreate HGAVoiceHandler's initialized state or sound authority.
