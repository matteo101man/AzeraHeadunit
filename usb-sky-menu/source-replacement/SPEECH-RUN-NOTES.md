# Bounded native phone-dialogue Run attempt

The maintained session owner now resolves lhs_pakDlgRun and exposes one blocking
worker call. It sets RUNNING before entering the SDK, refuses duplicate Run,
and prevents dialogue/engine close while the call is active. Its name source
continues lending the owned token to serialized SDK callbacks. Revocation
immediately refuses further borrowing; it cannot make an active call closable.
A nonzero SDK result preserves the handle/module in UNKNOWN and forbids replay
or guessed release. Seventy-one compiled ARM session fault cases cover these
boundaries with fixture SDK calls, including callback-time revocation/reentry.

The separate native probe initializes the entire original SDK, creates owned
DialogMainMenu, verifies the exact native name, and reaches:
`PROGRESS run native T215 S54 E0 K2 R1 N1 P1 A0 I0 O0 F0 B5120 Z4096 G0 V0 Q0 J0 U0 H0 D0 L0`.
No private completion marker follows. The private emulator expires its 45-second
run limit with exit 124, no fatal report and no private exception. Source,
probe, original/staged resources, private phonebook/font copies, host and ROM
bytes remain stable. No-ADC input control is used; no spoken phrase is supplied.
An interactive dialogue may await input or other runtime coordination. This
observation alone does not identify a setup fault or prove successful execution.

The checkpoint proves constructors and name lookup completed before the attempt.
It is not a successful Run return, cleanup or recognition result. Callback
counts/errors in the checkpoint are pre-call snapshots, not final in-call
observations. There is no evidence here of audible synthesis, captured frames,
recognized commands or delivered controller actions. The module/handle stays
owned throughout the blocked call; no concurrent cleanup is attempted. Only the
disposable emulator process exits at its deadline. Factory files and physical
headunit are untouched.

The independent constructor/name/cleanup probe still passes 226 native checks
with the new Run binding and does not invoke Run. Original SDK output dispatch
is separately covered by 147 ARM checks; it uses the supplied output context,
so it does not share the microphone-slot mismatch. These passing boundaries
do not convert the incomplete native Run experiment into a passed voice feature.

Package gates retain this exact incomplete result and exclude both native probe
executables plus original SDK/resource/font/user-data files. Startup takeover
and complete replacement remain disabled.

The separate coordinated Stop experiment now passes Run, Stop, join and full
cleanup after correcting the output Break lifetime. This no-Stop deadline
experiment remains separate evidence. See SPEECH-STOP-NOTES.md.

Next requirements are in-call observation and
factory runtime prerequisites, bounded output/recognition execution, result
ownership, command semantics, actual audio/controller authority and physical
acceptance. No scheduler work or guessed callback success is substituted here.
