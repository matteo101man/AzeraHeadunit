# Listening activation experiment

The private listener probe wraps maintained input open/start/get/return and
output open/put/close callbacks without changing their return values or SDK
behavior. It counts successful frame leases and returns, samples submitted
to output, and output-close entry/completion. No audio bytes, result choices
or phonebook contents are logged. It uses the existing guarded emulator-only
synthetic zero-ADC fixture; no physical microphone is involved.

The twenty-second guest observation submitted 87,420 output samples but
started no capture. Extending the observation to forty seconds yielded:
`FAIL listen native T243 S72 E0 K0 R1 N1 P1 A0 I0 O0 F0 B5120 Z4096 G0 V0 Q0 J2 U0 H0 D0 L0 C0 X0 M0 W0 Z0 a1 b0 c0 d0 e0 f1 g81 h159540 i1 j1`.

Input was opened once, but start/get/return counters remain zero. Output
accepted 81 chunks totaling 159,540 samples. At the pre-join checkpoint,
output close had been entered once but had not returned; after cancellation
it completed. Run/Stop/join, result copy and full cleanup completed without
SDK errors or private exceptions. The final listening assertion fails because
no capture frames were observed. The ADC fixture was enabled but delivered
no halves, consistent with capture not starting.

This establishes output submission and pending drain at the observation
boundary. It does not establish audible playback, a permanent stall, capture
activation or speech recognition. Longer observation alone is not acceptance.
The package preserves this incomplete result and excludes the probe executable.

The original ENU Gen20utf8lew2config.txt lines 93–100 mark DialogMainMenu as
unused and say the QDC dialogue is used instead. QuickDialogueCreatorData.c
maps >main_menu_with_phone< to MainMenuVAD with the <F_say_command> entry prompt.
HGAVoiceHandler function 0x441b4 loads that transition file. Function 0x45730
creates its generic dialogues from the component at root offset 0x10;
constructor 0x449b4 writes lhs_pakCreateCnc output at that same offset.
The separate CNC/QDC implementation now consumes and returns synthetic frames;
see SPEECH-QDC-NOTES.md. The factory entry prompt and workflow remain pending.
They do not prove that the legacy dialogue caused this observed delay.

Existing DialogMainMenu probes remain valid constructor/name/cancellation/
result-lifetime evidence for that resource, rather than acceptance of the
factory's active phone workflow. The replacement must exclude navigation
transitions from its eventual command dispatcher.

Commands:
```
python usb-sky-menu/source-replacement/build.py --component speech-listen-test
python usb-sky-menu/source-replacement/run-speech-listen-native.py
```
