# Owned next-dialogue creation

Recovered HGAVoiceHandler FUN_45730 uses a specific list of 15 VAD dialogues:
DialogVAD, DialogDialNumber, DialogDialName, DialogRecordings,
DialogStoreVoicetag, DialogAddressBookConfirm, DialogDeleteAllVoicetags,
DialogDeleteVoicetag, DialogChangeVoicetag, DialogPlayAllVoicetags,
DialogPlayAllTexttags, DialogRedial, DialogVADSettings, DialogPostTraining,
and DialogDialogModeConfirm. Other QDC targets use CNC at root offset 0x10.
The maintained owner preserves this exact list rather than using a guessed
name-prefix rule.

The next owner accepts a copied transition plan and matching session epoch.
It regenerates the canonical non-navigation plan and compares the entire
owned record before any SDK resource call. Modified names, prompts, flags,
indices, validity and domains cannot bypass the reviewed partition. It refuses
terminal, control, slot-dependent, selector and unresolved history transitions.
It requires a matching ready library/engine and no active Run/Stop or result.
Caller serializes owner work and joins worker calls before applying a plan.

The old dialogue is closed before the next is created. Session CREATING
prevents Run or session teardown across these SDK calls. A failing close
retains the prior token and prevents creation or retry. A failing create
retains any published token and UNKNOWN ownership; an unidentifiable resource
sets the orphan guard. No guessed cleanup is attempted. Unused, freshly
created dialogues may also be replaced without running them. The session
module and result binding remain pinned to the existing engine and epoch.

Prompt playback, slot/provider preparation, history traversal, new dialogue
Run and controller action delivery are separate steps. This owner cannot
claim those steps have happened merely because constructor/name calls succeed.

The 34 compiled ARM checks cover CNC/VAD selection, canonical plan tampering,
active resources, missing devices, reentrant Run/close/create refusal,
revocation and ambiguous close/create outcomes. SDK calls are fixtures there.
The separate original-ROM native probe passes all 258 checks. It performs
the default entry prompt,
synthetic capture and cancellation/result sequence, closes the result, then
uses explicit owned choice fixtures to replace MainMenuVAD with CNC Phone
and VAD DialogDialNumber. It verifies exact borrowed names and final cleanup.
The fixture choices are not recognized speech. No supplied speech, subsequent
Phone/DialNumber execution or controller command is claimed.

Main-app worker integration and physical headunit/car acceptance remain
pending. Navigation transitions remain excluded; startup takeover is disabled.
The private probe executable is excluded from the development ZIP.
