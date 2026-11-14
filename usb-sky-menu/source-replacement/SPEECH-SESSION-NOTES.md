# Owned native phone dialogue

The new maintained session owner creates the original ENU DialogMainMenu from
the fully initialized VAD device, provides its owned dialogue token to the
name provider, and closes it before engine shutdown. The session holds a third
loader reference to the exact SDK module, resolves lhs_pakDevCreateDialog,
lhs_pakDlgClose, lhs_pakDlgRun and lhs_pakDlgStop, and retains the reference through engine cleanup.

Current original-ROM result:
`PASS session native T226 S0 E0 K0 R1 N1 P1 A0 I0 O0 F0 B5120 Z4096 G0 V0 Q0 J0 U0 H0 D0 L0`.
The probe creates root, both PPLs, VAD/VDE/CNC, suffix and dictionary, then the
owned phone dialogue. It invokes the actual SDK name getter with that dialogue
handle and verifies the exact string DialogMainMenu, including termination.
It refuses duplicate creation, early unload and coordinated engine close while
the dialogue is live. After revocation it closes the dialogue, refuses further
token borrowing, closes the engine, releases the microphone attachment and VAD
storage, then unloads session/name/primary references and frees pinned assets.
No private exception or fatal emulator report occurs; private completion and
original/source/probe/resource/host/ROM identities are sealed.

Seventy-one compiled ARM fault cases cover exact module binding, missing exports,
invalid/partial engine guards, duplicate creation, token lending, revocation,
close order and ambiguous resource outcomes. A failed constructor or close
retains uncertain handles/references and prevents guessed cleanup or replay.
Failed DLL release is never repeated. These ARM cases use fixture loader and
SDK boundaries; the native result separately proves actual constructor, name
and cleanup behavior with the retained original SDK.

The factory worker calls lhs_pakDevCreateDialog(device, configurationName,
&dialogue), uses the resulting dialogue for Run/borrowed-name/result calls,
then calls lhs_pakDlgClose(&dialogue). This owner currently implements only
creation/name lifetime/close, coordinated Stop and a guarded blocking Run call for the phone
main menu. The constructor probe does not call Run. A separate bounded native
Run attempt reaches the pre-call checkpoint but has no completion. Recognized
phrases, delivered prompts, results and commands remain unverified. It does not yet implement the other phone/training/command sessions.

All mutations and borrowed-name use require one serialized owner worker.
Callers must use coordinated session_engine_close, close dialogue before
engine components and keep callback/module storage alive until confirmed
release. Direct engine_close is a lower-level API and cannot enforce session
ordering; callers bypassing the coordinator violate the ownership contract.
Run forbids concurrent close/duplicate Run and continues lending the live name
token on the serialized callback worker. Errors retain uncertain ownership.
Concurrent Stop uses a bound control gate and retains the same live dialogue.
Neither SDK call holds the gate. Cleanup requires both calls to return and the
worker to join. After correcting the output Break lifetime, original-ROM Run
and Stop return zero and full cleanup passes 235 checks. See SPEECH-STOP-NOTES.md.

Native fixtures match the full-engine experiment: original ENU config/models,
91 RealSpeak/audio/dictionary resources, 82 grammar resources, two read-only
voice-font copies and a private phonebook copy. Only disposable header paths
change. Audio/microphone authority is synthetic, with no speech run or captured
samples. Factory files, physical headunit and original ROM remain unchanged.
SDK/resource/font/user-data binaries and the native test executable are excluded
from the development ZIP. Startup takeover and complete replacement stay false.

Commands:
```
python usb-sky-menu/source-replacement/validate-speech-session.py
python usb-sky-menu/source-replacement/build.py --component speech-session-test
python usb-sky-menu/source-replacement/run-speech-session-native.py
```

Result ownership, recognition
execution, command semantics, worker/controller integration, real hardware
arbitration and physical acceptance remain required for the voice feature.
