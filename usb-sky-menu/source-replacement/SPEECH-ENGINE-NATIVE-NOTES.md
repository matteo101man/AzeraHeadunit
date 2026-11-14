# Native full SDK construction and cleanup

The maintained microphone adapter now handles the SDK-owned token slot instead
of casting it to a GM_SPEECH_INPUT object. The unchanged factory SDK completes
production gm_speech_engine_begin/step construction of root, plain PPL,
configured PPL, VAD, VDE and CNC, followed by suffix and dictionary setup.
Production cleanup closes all handles, releases the microphone attachment,
unpins/frees assets and unloads both SDK references.

Current exact native outcome:
`PASS engine native T215 S0 E0 K0 R1 N0 P1 A0 I0 O0 F0 B5120 Z4096 G0 V0 Q0 J0 U0 H0 D0`.
This passes independently on the normal installed emulator and the isolated
trace host. Both complete without a private exception or fatal report; source,
probe, original/staged resources, phonebook, font copies, boot harness, host
and ROM hashes remain stable. The trace-host run reports no selected error-site
hits; its successful completion, rather than a quiet trace alone, is the proof.

This is constructor/cleanup evidence, not recognition execution or a complete
replacement voice feature. No live SDK dialogue is created or run, no name
getter is invoked, and no synthesis, microphone frames or commands are delivered.
The command provider copies records then refuses them. Generic/event providers
copy bounded records; their threading and eventual controller delivery remain
unverified. Navigation/address providers remain refused.

## Corrected callback ownership

Original SDK constructor RVA 0x21500 supplies its own writable handle-slot
address to microphone-open and subsequent callbacks. It does not pass the
callback table's context to open. The factory wrapper forwards that slot to
the audio DLL, which stores an audio handle there. The former maintained adapter
interpreted the slot as a microphone owner and returned 1 before opening a driver.
The SDK replaced that refusal with 0x87602001 at RVA 0x21590. The archived native
trace identifies the maintained callback through the exact probe ELF symbol.

Nine original ARM constructor checks establish the slot ABI and error mapping.
The expanded maintained validation has 241 checks, including actual original
SDK constructor/start/close/Read/Return instructions calling the compiled maintained adapter
with fixture object initialization and wave APIs. These verify publication of
the owner token only after successful acquisition, foreign/duplicate refusal,
revocation, idempotent close, live-engine release refusal and retained ambiguous
acquisition. Older direct-context callback cases alone did not cover this ABI.

A single SDK attachment is registered before construction because this SDK
uses shared token storage. Callbacks associate the first empty SDK slot with
that owner; later operations accept only that exact slot and token. The driver
and all borrowed buffers remain owned by the maintained capture state. Close
clears the SDK slot only after known driver release. Detachment requires a
revoked input, completely empty engine and closed capture with no borrowed frame.
Detachment never dereferences the DLL-owned slot after SDK close. Callers must
serialize callbacks and keep owner/engine/module alive through this protocol.

## Private resource scope

The emulator-only probe supplies all service/audio/generic/stream/VAD/VDE/CNC
tables; the original 12-byte CNC table has a null callback as in the factory.
Language selection uses the production ENU recognition flag, but no recognition
run is requested. Exact original ENU config/prompts, acoustic/DDG2P models,
91 RealSpeak/audio/pronunciation resources and 82 extra grammar resources are
staged in disposable CE RAM. Two voice-font copies use the host-enforced
read-only alias with disposable header paths adapted. A private copy of the
existing PhoneBook.asr is supplied, without logging its contents. The object
store is 20 MiB with at least 32 MiB RAM retained.

The audio grant and microphone authority are private fixture permissions,
not physical/controller arbitration proof. No factory files, original ROM or
physical headunit are changed. Native probe executables and all original SDK,
resource/font and user-data binaries remain excluded from the development ZIP.
Previous failures and full logs are archived under speech-engine-native-runs
and speech-engine-trace-runs.

Live dialogue ownership/run/stop/close, name invocation, recognition and
synthesis execution, command semantics, serialized event composition, actual
controller/audio authority and physical acceptance remain required. Startup
takeover remains disabled and the standalone replacement remains unfinished.
