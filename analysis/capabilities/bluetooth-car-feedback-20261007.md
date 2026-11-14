# Returned car logs and remaining Bluetooth route boundary

The actual Safe Menu car logs are preserved in
`analysis/device-results/safe-menu-car-20261007`. Sound authority 1 (radio) and
19 (USB/media) occur; these logs do not show a completed Bluetooth source 32
selection. The USB inserting/source-interference report is user evidence;
the precise automatic selection trigger is not yet proved.

The app's Bluetooth button does not call `lUSBRequestModeStart`. Previous/next
continue to use verified `C9 02 52 00/01` packets. The updated opening no longer
sends AudioOn to already unmuted audio, preserving the current source/audio state.
This does not prove it can prevent the factory's USB-insertion source selection.

Additional original-firmware verification: LibSystem `lSystemModeChange` at
0x10107C enters 0x102B4C. It ends the existing authority through 0x102374 and
starts the requested authority through 0x10224C. In the Bluetooth-32 branch,
0x10230C–0x102324 only calls `lSoundSetSoundAuthority(0x20)` and returns 0x20.
This is cache/bookkeeping; it is not evidence of an A2DP amplifier-routing
request. HGAMedia's documented import caller at 0x11A58 invokes mode 0 at
program shutdown. Calling ModeChange(32,...) blindly is not a verified source
selector and is not shipped.

Full integration remains possible in principle if the genuine Phone music
source-selection IPC sender/receiver is recovered. Current fallback is factory
Phone music selection followed by opening Homebrew. There is no new COM4 owner,
second Bluetooth stack, guessed route packet or fabricated connected status.
