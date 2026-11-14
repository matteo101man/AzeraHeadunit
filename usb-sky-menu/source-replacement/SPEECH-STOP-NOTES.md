# Coordinated native dialogue Stop

The maintained session owner now binds the original lhs_pakDlgStop alongside
CreateDialog, Run and Close. A lifetime-stable control gate must be attached
before dialogue creation. Run and Stop release that gate across SDK calls,
retain the same dialogue/module/engine and refuse close while either call is
active. Stop checks the current epoch and permits one attempt per Run. The
caller joins the worker before considering cleanup; any SDK error retains
UNKNOWN ownership. Successful Stop cannot overwrite an unsuccessful Run.

The original factory control worker at 0x45388 calls Stop on the live dialogue
while the separate dialogue worker can be blocked in Run. The maintained
control path follows that lifetime arrangement. Seventy-one compiled ARM
checks cover ownership, stale epochs, gate errors, reentry, duplicate Stop,
callback-time close refusal and preservation of SDK errors.

The original-ROM experiment now completes Run, Stop, worker join and the
entire dialogue/engine/module cleanup sequence. The exact result is:

`PASS stop native T235 S0 E0 K0 R1 N1 P1 A0 I0 O0 F0 B5120 Z4096 G0 V0 Q0 J2 U0 H0 D0 L0 C0 X0 M0 W0 Z0`

The earlier failure returned 0x87602100 with output errors 5 and 11. The
bounded diagnostic trace identified SDK output-write and output-stop error
sites 0x27ca8 and 0x27b58. The maintained Break callback had closed the wave
device on the control thread while the SDK worker still used it. Original
audioout.dll Break at 0x13a4 only marks interruption and wakes its waiter;
PutSamples at 0x1488 and Stop at 0x13e0 perform reset on the worker.

The corrected Break only publishes a volatile interruption flag. A pending
write observes it and returns without further submission; Close resets and
releases playback on the owner after writes return. Prior driver errors are
preserved. All 147 ARM output checks pass, including interruption during a
full queue, no wave calls from Break, no lost driver failure and original SDK
dispatch.

Run and Stop now both return zero; the worker joins before dialogue close,
then the engine and three SDK references are released. M0 is EMPTY; W0 and
the final Z0 show no active SDK call. J2 counts generic notifications, not
recognized speech or audible prompts. No private exception, fatal report or
watchdog expiry occurs. Recognition and command delivery remain unverified.
The separate opt-in diagnostic host reproduces the same passing completion
with zero bounded SDK error-site hits; the normal emulator binary is unchanged.

Source, producer, probe, original/staged fixtures, host and ROM hashes are
checked. The package requires this clean completion and excludes the test executable
and original SDK/resource/font/phonebook binaries. The independent 226-check
constructor/name/cleanup probe remains separate from dialogue execution.

Commands:
```
python usb-sky-menu/source-replacement/validate-speech-session.py
python usb-sky-menu/source-replacement/build.py --component speech-stop-test
python usb-sky-menu/source-replacement/run-speech-stop-native.py
python usb-sky-menu/source-replacement/run-speech-stop-trace.py
```

The next work is proving bounded prompt/recognition execution and result ownership.
Command delivery, controller/audio arbitration and physical acceptance remain
required. Navigation remains excluded; startup takeover remains disabled.
