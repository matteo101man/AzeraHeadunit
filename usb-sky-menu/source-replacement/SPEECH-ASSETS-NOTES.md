# Retained speech asset ownership

The actual factory language selection is at HGAVoiceHandler `0x40290..0x402B8`,
inside main `0x401F0`. It copies one of three UTF-16 command lines into the
voice context at offset `0x24`; the literal pointers are at `0x40960` (ENU),
`0x4095C` (FRC), and `0x40958` (SPM). These are different from the example
RunMainApplic batch file. `0x40E1C` parses six arguments and `0x449B4` loads:

| Slot | Asset | Engine use |
| --- | --- | --- |
| 0 | DiskA3/ASR/Test_PhoneBook.asr | VAD address-book bytes |
| 1 | language-specific utf8lew2config.bin | CreateSpeechPAK configuration |
| 2 | language-specific utf8leprompts.bin | PPL/VAD/VDE/CNC prompt bytes |
| 3 | DiskA3/ASR/myvoicetags.vtg | VAD voice tags |
| 4 | DiskA3/ASR/myprofile.bin | CreateSpeechPAK profile |
| 5 | DiskA3/ASR/mydsm.bin | CreateSpeechPAK DSM |

French and Spanish configuration/prompts use `_FRC` and `_SPM` suffixes in
the same ENU directory. Recognition is enabled by factory startup for ENU;
other languages still initialize PPL and VDE. This is not a claim that the
replacement now provides recognition, synthesis or voice controls.

`runtime/speech-assets.c` owns whole-file allocations with a 16 MiB per-file
limit, six slots, exact read counts, and a trailing EOF check. The two required
configuration/prompt inputs must exist and be nonempty. Missing optional user
files (OS errors 2/3) and empty optional files produce null/zero descriptors,
matching the original loader's absent-data behavior. `missing` is 1 for absent
and 2 for empty. Other errors remain failures. These stricter required-input
and size policies are Homebrew checks, not recovered factory limits.

The worker retains all acquired handles and allocations on failure until
explicit cleanup. Failed close or release retains unknown ownership and its
first cause. An open success without an identifiable handle cannot be declared
clean. Pinning protects buffers while an engine references them; only verified
engine shutdown may authorize unpinning. Never reinitialize a context that owns
resources. File and engine operations must run on the worker, not the UI thread.

The CE binding opens originals for read with read sharing only, allocates with
LocalAlloc, and uses GetFileSize/ReadFile/CloseHandle/LocalFree. It writes no
factory assets. Error returns cannot become success when GetLastError is zero.
These synchronous native calls still need supervision and main-controller integration.

`validate-speech-assets.py` executes the actual original ARM language selection
and compares all six paths for three languages. It compiles the maintained
owner to ARM and exercises valid loads, copied file bytes, pin/reload/cleanup,
missing required/optional files, empty inputs, bounds, read faults/short reads,
unexpected growth, allocation/close/release errors and unidentified handles.
File/allocator boundaries are fixtures. This harness compile-checks the CE binding.
The report seals original and maintained source hashes. This ARM report does not prove
native file access, retained DLL callback ABI, engine creation, prompt playback,
recognition, main controller integration or physical readiness.

`run-speech-assets-native.py` passes the guarded original-ROM probe with
61 checks, actual CreateFileW/GetFileSize/ReadFile/CloseHandle and
LocalAlloc/LocalFree. It verifies lengths and CRC32 of the six original
ENU/FRC/SPM configuration and prompt payloads across two rounds per language:
optional files absent, then four synthetic seven-byte user-data files present.
Pinning refuses cleanup/reload. A missing required configuration refuses
readiness while retaining the already-acquired phonebook allocation; explicit
cleanup releases it and preserves error 2 as cause. No probe exception or fatal
emulator report occurred. The runner seals original fixture SHA256, probe,
producer and included-source hashes before/after the run.

The private probe stages original payload copies into disposable CE RAM at the
factory-shaped paths, only after refusing existing files and factory owners.
It uses an emulator-only marker and host-injected DiskB test startup. Initial
setup failed with native error 112 after staging all languages simultaneously;
that trace is retained. The probe now stages and removes one verified language
pair at a time to bound RAM object-store use. This is fixture setup, not an
installer or a test of headunit storage capacity. The probe executable is
excluded from the development installation package. No owner factory backup,
headunit, original ROM or original asset was modified.

These native reads and cleanup do not prove that the retained engine accepts
the callback tables, creates its contexts, synthesizes or recognizes speech,
arbitrates with navigation or plays physical audio. Full engine ownership and
original-ROM initialization remain the next implementation work.

Next, implement the owning engine's service, audio and file callback tables and
CreateSpeechPAK/PPL/VAD/VDE/CNC lifecycle. Recover cleanup ordering from original
`0x454FC`, preserving buffers until confirmed engine release; do not copy the
factory behavior that frees assets even after a failed engine close.
