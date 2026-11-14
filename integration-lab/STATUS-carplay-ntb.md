# First CE CarPlay framing port

`carplay-ce/ntb.c/.h` translate the pinned public LIVI NTB16 network framing to
bounded freestanding C. Source commit dc1a302909f754c86be7c3e56bf36871f6aa382b.
LICENSE/NOTICE copied intact; required attribution is in source, README, exported
legal-notice string and native probe output. When linking into the normal app,
add that attribution to its About/legal-notice screen as required by NOTICE.
The normal app does not currently contain this component.

Actual ARM port passes76 builder vectors against the real original Rust binary,
all5 upstream Rust tests,26 named malformed cases and500 mutation cases. Includes
maximum length,512-byte padding, multi-datagram/chained tables,32-frame/16-table
bounds, CRC refusal, cycle/overlap/length rejection, builder alias/capacity refusal
and guards against reads beyond declared transfer. Malformed later metadata
cannot release earlier frames as partial success. No allocation or OS calls.

The original CE ROM private probe also passes all10 result fields. Run:
analysis/prototypes/usb-startup/carplay-ntb-1794635942991506700.
It executes the same codec under the real CE loader/runtime, validates bytes,
padding, malformed input/CRC/overlap/capacity and emits its attribution. No
USB/NCM driver was installed or opened; packets are private synthetic fixtures.
The emulator run reached terminal success, with no private exception or fatal.

Commands/evidence:

- python carplay-ce/tests/validate_ntb.py
- python carplay-ce/tests/run_ntb_native.py
- python carplay-ce/verify.py
- carplay-ce/build/ntb-tests/{validation,native-validation,checkpoint}.json

Normal app integration, CE USB config/claim/re-enumeration/bulk ownership,
NCM/IP attachment, iAP2 messages/session lifecycle, valid accessory authentication,
video/audio/microphone/touch and actual iPhone CarPlay sessions remain open.
Keep this as partial wire-code progress on UI-CARPLAY-MIC-WORK.md, not a completed
receiver or full portable-wire phase. No physical car or phone was flashed.
