# Factory CNC/QDC phone menu

The factory ENU configuration marks DialogMainMenu unused and selects QDC.
QuickDialogueCreatorData.c maps >main_menu_with_phone< to MainMenuVAD with
entry prompt <F_say_command>. Recovered HGAVoiceHandler FUN_449b4 constructs
the CNC device; FUN_45730 creates the dialogue from root offset 0x10 and
separately invokes the entry PPL prompt through FUN_44520.

runtime/speech-qdc.c adds a guarded MainMenuVAD constructor using the owned
engine CNC token and existing session lifetime rules. It requires a matching
ready engine/library, refuses duplicate creation, and retains uncertain
handles instead of replaying cleanup. The 71 compiled ARM checks cover the
CNC token, exact name, ownership, revocation and error paths.

The first native attempt started capture but failed with SDK 0x87602001.
Original SDK Read at RVA 0x21620 treats a nonzero Get callback return as an
error. Its running empty-read path expects success with zero bytes. The
maintained input callback now implements that contract while preserving
borrowed-frame and driver-fault guards. The 241 input ARM checks include
original SDK Read/Return execution against maintained callbacks.

The original-ROM private probe now passes all 244 checks: capture starts,
five synthetic zero frames are consumed and returned (5500 samples), Run and
Stop join with zero SDK errors, choice and empty-slot query complete, and
result/dialogue/engine/module cleanup finishes. Two output submissions contain
2766 samples; this proves submission, not audible output. Reports pin source,
SDK/resources, emulator and ROM bytes and require actual synthetic ADC trace
markers. The old legacy listening failure remains preserved separately.

This endpoint creates the dialogue. The separate speech-entry owner now
implements the factory <F_say_command> PPL entry prompt; see
SPEECH-ENTRY-NOTES.md. Subsequent QDC transition workflow remains pending. No supplied speech, recognized
phrase, populated native slot, command dispatch, controller integration or
physical headunit test is claimed. This is a runtime dependency checkpoint,
not voice-feature acceptance. Navigation commands remain excluded from the
replacement scope; startup takeover remains disabled. The private QDC probe
executable is excluded from the development ZIP.
