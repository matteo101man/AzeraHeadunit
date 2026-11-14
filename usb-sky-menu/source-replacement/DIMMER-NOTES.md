# Automatic dimming policy

`runtime/dimmer.c/.h` implements a pure calculation for the recovered ordinary
LibVideo brightness modes. It does not write a device, change readiness, persist
preferences, or report display confirmation. It is not yet integrated into the
page or asynchronous brightness worker.

## Recovered contract

Original `My Device/DiskA/application/AV/LibVideo.dll` SHA256:
`8041cc4cb2b6e48483e39f43f59f24d90e193366346cd65628843463d942b95a`.
Evidence is in `analysis/bluetooth-re/corpus/LibVideo.dll/functions/`:

* `00101364.c/.asm`: constructor fills logical levels 0..10 with raw bytes
  **80,85,90,95,100,105,110,115,120,125,130** at 0010A28C.
* `001049bc.c/.asm`: normal-mode brightness uses that table. Dimmer mode0
  leaves it unchanged; mode1 subtracts75 when illumination is true; mode2
  always subtracts75. Thus dimmed output is5..55; default level5 gives105
  during day and30 while dimmed. ExtEscape18A94 uses four input bytes,
  zero output bytes. The library ignores the setter result.
* `00104ca0.c/.asm`: changed dimmer preference is stored at context+D0,
  saved at backup+14 via backup code25, reapplies current brightness,
  and returns6. Unchanged mode returns0. Original accepts values below256,
  but only modes0..2 have a defined brightness calculation; the new policy
  rejects all others.
* `001014d4.c/.asm`: normal startup restores logical level0..10, otherwise5;
  dimmer mode0..2, otherwise1 (auto).
* Export entries: `lVideoSetBright`10113C, `lVideoSetIlluminate`1011B0,
  `lVideoSetDimmerStatus`101224, `lVideoGetBright`101250,
  `lVideoGetDimmerStatus`1012B0, `lVideoGetBrightDimmStatus`1012C0.
  GetBright returns cached logical context+B4, not physical readback.
  BrightDimmStatus is true for night or auto with illumination.
* `00104d3c.c/.asm`: illumination normalized to boolean at context+DC;
  flag0 reapplies brightness, flag1 only stores illumination.

Original illumination caller is
`analysis/bluetooth-re/corpus/LibSystem.dll/functions/00101c9c.c/.asm`:
E0:95 first payload bit0 is illumination, bit2 reverse. On a changed
illumination bit, it calls lVideoSetIlluminate. If System+F0 is1 it uses
flag1, otherwise the original retained R1 value is passed (flag0 for normal
non-navigation state). `001029cc.c` and export `001013b0.c` establish +F0
as NAVIBootOK, with TMU and brightness-to-navigation notifications. A standalone
app without navigation should apply its own auto policy from observed Vehicle
data; it should not reproduce navigation notification suppression.
HGA setup buttons5/6/7 select mode1/0/2 in
`HGAMedia.exe/functions/0007f9bc.c`.

Separate `lVideoSetScrBright`101190 calls helper10234C, changes context+C4,
and signals an event; it is not the immediate backlight18A94 setter.
Engineering mode signed raw encoding and screen/image brightness are excluded.

## New policy boundary

`gm_dimmer_evaluate(mode, logical_level, observation, out)` returns a target
only for validated mode0..2 and logical level0..10. AUTO additionally requires
connected=1, known=1, illumination0/1 and age<=3000ms. Unsigned tick subtraction
allows normal tick wrap; future/ambiguous or older observations fail stale.
Unknown, disconnected, stale and malformed observations return distinct status
and clear target_valid/raw/dimmed. A timestamp of0 is valid when known is1;
known must be derived from the snapshot validity bit, never timestamp truthiness.
DAY/NIGHT ignore Vehicle observations because their calculation is independent.
Even a valid target confers no display connection/write authority.

Integration should capture an immutable Vehicle snapshot with
GM_VALID_ILLUMINATION, its actual system observation timestamp, and current
transport lifecycle status. Calculate on level/mode changes and fresh observed
illumination changes, coalesce through the actual asynchronous display worker,
then confirm with18A95. Keep the requested preference, effective target and
confirmed physical readback distinct. A stale auto result must not enqueue raw0
or silently select day/night; retain the last confirmed display value and show
the observation reason. Real display disconnect/cancel gates remain worker-owned.
The existing manual raw0..255 preference must not be silently reinterpreted as
logical0..10; integration needs an explicit separate logical preference/version.

## LCD power mismatch: corrected conclusion

Original `analysis/firmware/os-extracted/fs/Windows/ddi.dll` SHA256:
`b200e847bb93afa147e78748de043b2e6e56243ac269d6143126c0384bf0f241`.
Original nk.exe SHA256:
`d42f52c9acf48e96f1957f1a632cc05447a6ad03e1189071c508e1c78299d616`.

LibVideo lVideoSetLCDOnOff1011C4 ->10221C passes its DWORD argument to
ExtEscape18A96 with4 input bytes and no output, then **unconditionally returns1**.
Literal102268 is968A0100 (18A96). This original DDI does **not** implement18A96:

* ExtEscape C08E43DC initializes return R5=0 at C08E4414.
* C08E4408..441C compares18A98; C08E4420 loads186A1 from C08E52B8,
  routing larger codes below18A98 to C08E4918.
* That subtree compares186A2/3/4/5,18A94,18A95 and18A97.
  C08E4968 loads **18A97** from C08E52A0; C08E4970 sends any other code
  to C08E51CC, which returns R5 at51D4. Therefore18A96 returns0.
* C08E4974..4990 is18A97, stores an event handle at context+160;
  response classesC0/C1 call SetEventData/EventModify on it. It is not LCD power.
* C08E4C14 is18A98, emits40000000|low8. Its LCD purpose is unproven;
  do not alias it to18A96 or invent a synthetic display-power peer.

A separate real MCU LCD operation exists in
`analysis/bluetooth-re/corpus/UComH_New.exe/functions/0001c840.c/.asm`:
internal WriteMicomPacket gets **E0 02 67 <boolean>**, logs1 as LCD ON
and0 as LCD OFF, and updates cached +148 after submission. This is transport
evidence, not confirmation of a replacement request/readback contract. MCU
receive LibSystem102B98 maps operation67 payload0/1 to application events8C/8B.
Further command ownership, acknowledgement, wake/reverse behavior and response
correlation must be recovered before an LCD-off page control is implemented.

## Validation

Run `python validate-dimmer.py`. Report:
`build/dimmer-tests/dimmer-validation.json`.
The validator also publishes identical current evidence to
`../GMarket-replacement-v1-candidate/dimmer-arm-validation.json`. Metadata pins
the current validator (`producerSHA256`), production policy source files and
original LibVideo; `compiledARM:true` records actual ARM compilation/execution.
`controllerIntegrated`, `nativeDriverTested` and `physicalHardwareTested` are
explicitly false. Package evidence must preserve that nonintegrated boundary.
**156 checks passed**, including66 complete combinations (3 modes x11 levels
x2 illumination states), executing newly compiled ARM policy and the original
LibVideo constructor101364 and brightness algorithm1049BC. Original import API
boundaries (OS, backup, comm) are simulated; ExtEscape call ABI/actual raw input
are captured. Original setter failure0/-1 still returns library success, explicitly
tested. Unknown/stale/disconnected, bad booleans, bounds, null pointers, freshness
threshold and tick wrap are tested. This is algorithm parity, not native driver,
UI, persistence or physical device proof. No CERF/native execution occurred.
