# Homebrew v4 radio controller evidence

The plugin uses C exports resolved with `GetModuleHandleW` and
`GetProcAddressW` in the original media application's process. It never loads
another controller DLL or changes the OEM controller's initialization state.
The standalone executable has controller resolution compiled out.

| Control | OEM export | Original wrapper VA | Packet passed to `lCommSendData` |
| --- | --- | --- | --- |
| AM / FM1 | `lRadioSetBand(int)` | `0x101198` | `71/81 : 01`, empty payload |
| Seek down / up | `lRadioSeekDown/Up(void)` | `0x1011CC` / `0x1011C0` | reported radio band : `28/27`, empty |
| Tune down / up | `lRadioTuneDown/Up(void)` | `0x1011B4` / `0x1011A8` | reported radio band : `25/24`, payload `00` |
| Audio on / off | `lSoundSendAudioOn/OffCode(void)` | `0x10124C` / `0x10125C` | `D0 : A2`, payload `01/00` |
| Mute | `lSoundSendMuteToggleCode(void)` | `0x10127C` | `D0 : A2`, payload `FF` |
| Volume down / up | `lSoundSendVolumeDn/UpCode(void)` | `0x10131C` / `0x10130C` | `D0 : A1`, payload `00 03` / `00 02` |
| Satellite source | `lXMRequestModeStart(void)` | `0x10107C` | current XM device : `01`, empty |
| USB media source | `lUSBRequestModeStart(void)` | `0x106E20` | `AD : 01`, payload `00`, or original existing-media notification path |

Addresses are in each DLL's original `0x100000` image, not the runtime relocation.
Evidence is the recovered PE exports, `analysis/LibRadio.dll.arm.txt`,
`LibSound.dll.arm.txt`, `LibXM.dll.arm.txt`, and `LibComm.dll.arm.txt`.

Radio, sound, and XM request wrappers call the queued `lCommSendData` export
at `0x101B84`, whose implementation at `0x101790` does not define a Boolean
return. They are called as void submissions. `lCommSendDataDirect` at
`0x101BB0` calls the separate direct implementation at `0x101008`; its 0/1
return is not the queued API's contract. The plugin separately checks that
the original `UComH` class window exists with `FindWindowW`, using the same
class lookup observed in the original direct transport. Missing exports or
that absent controller window cause unavailable status before submission.
A submitted request does not establish tuner reception, acknowledged source
change or amplifier playback. USB request also has no success-return contract.

Tuning checks both `lSoundGetSoundAuthority()==1` and the original
`lRadioGetBand()` result in `71/81/82`. Radio's original constructor stores 1
at object offset `0xC`; `lRadioModeStart` passes that field to
`lSoundSetSoundAuthority`. This prevents seeking a stale cached radio band
while satellite/USB or another source is active. A requested source is not
treated as an acknowledged source change.

The native UI and timer poll cached OEM status. No tuner frequency is fabricated.
Missing exports and missing controller transport display unavailable status.
Settings returns to the actual Sound/Clock parent if launched there; the
separate navigation Setup process has no established integration route yet.

`source-v4/validate-controller.py` executes the original ARM wrappers and checks
their packet contracts with arbitrary queued-call register fixtures. It
also executes the actual v4 compiled ARM UI callbacks with ready, absent-library,
and absent-controller fixtures, including non-radio/pending-band guards.
`v4-controller-validation.json` records the outcomes. These fixtures are separate
from the original firmware CERF integration run, and neither represents physical
RF reception or car audio verification.

Bluetooth Previous/Next buttons use the separate original Media -> PComh
`WM_COPYDATA` route, with exact bytes `C9 02 52 00/01`. The original Bluetooth
owner retains connection and AVRCP gates. Its synchronous message return is not
a success Boolean. `v4-controller-validation.json` records the compiled UI's
exact envelope, zero-return submission, and unavailable-controller behavior.
Detailed original PComh/BT event evidence is maintained by the Bluetooth analysis.
These controls do not establish song metadata or connection status availability.
