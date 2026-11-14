# Dimming controller

`ui/dimmer-control.c` runs after the existing brightness UI in the monolithic
application. It uses production `gm_brightness_change` and
`gm_brightness_start(1)`; it has no display/API write implementation of its own.
The existing worker calls original ExtEscape18A94 then18A95 and ReleaseDC.
Confirmation is accepted only after actual kernel join and successful handle
cleanup, with matching worker job and joined revisions, action1, wanted value,
valid job/readback, no error, and actual value equal to wanted.

## API and layout

Static API: `gm_dimmer_control_open(H)`, `draw(H)`, `tap(int,int)`, `poll()`
and `disable()` (all with the `gm_dimmer_control_` prefix).
Cold defaults are Auto(mode1), logical5, disabled. Cold/disabled open requests
read-only brightness information. Reopening an enabled or pending policy keeps
its enabled state and job identity, copies the active config into drafts, and
does not enqueue an unrelated getter. Open does not enable or write.
Process preferences are separate from the existing raw manual brightness
preference; no dimmer persistence is implemented.

| Control | Rectangle | Suggested tap |
|---|---|---|
| Day | x30..259,y150..197 | 145,174 |
| Auto | x280..509,y150..197 | 395,174 |
| Night | x530..759,y150..197 | 645,174 |
| Logical minus | x30..194,y218..265 | 110,242 |
| Logical plus | x215..379,y218..265 | 295,242 |
| Apply / enable | x30..259,y286..333 | 145,310 |
| Disable | x280..509,y286..333 | 395,310 |
| Cancel edits | x530..759,y286..333 | 645,310 |

Selection edits affect drafts only. Cancel restores the committed process
mode/level, and performs no write. Apply explicitly commits/enables and submits
when the driver is known valid and no worker job is pending. Apply during a
pending job does not replace its wanted value. Disable prevents future jobs
including after an outstanding worker finishes; it does not terminate the driver
or undo a submitted physical change. Day/night apply is independent of MIM data.

Poll runs globally after snapshot refresh and brightness polling. Auto uses the
actual UI snapshot illumination validity/value/system_at, GetTickCount, and
transport ATTACHED state. Unknown/stale/disconnected observations yield no
submission; last actual driver value remains unchanged. After an outstanding
join the current snapshot is evaluated again; no cached target is deferred.
Thread creation, driver setter/getter/readback mismatch, release and cleanup
errors halt enabled dimming. There is no retry loop after failure. An explicit
later user Apply may retry only when the real brightness worker is available and
valid. Root hooks disable before manual brightness edits/use and on close.

## Diagnostics

Globals available to the root-owned collector:
`gm_dimmer_mode`, `level`, `draft_mode`, `draft_level`, `enabled`,
`owned_pending`, `job_revision`, `wanted`, `confirmed`, `confirmed_valid`,
`status`, `error`, `policy_result` (all use the `gm_dimmer_` prefix).
Shared identity fields are `gm_brightness_job_revision` and
`gm_brightness_joined_revision`. Job revision advances after successful worker
creation; joined revision advances only after actual join and successful cleanup.
Status0 disabled,1 draft,2 pending,3 confirmed,4 observation unavailable,
5 driver unavailable,6 failure halted,7 worker identity replaced. `confirmed_valid`
is dimmer-job evidence, not overall hardware readiness. Disabled status is shown
after an outstanding successful job joins while disabled.

## ARM verification

`python validate-dimmer-control.py` compiles and executes actual production
controller, dimmer policy, brightness UI and CE worker as ARM. The existing
brightness test's CE API/thread fixture is reused and hash-pinned. **52 checks
passed**: cold read-only entry, draft/cancel/bounds, day/night despite disconnected
MIM, explicit asynchronous submission, actual join/readback, fresh auto changes,
no overlapping job, newest observation after join, expiry during pending,
unknown/disconnected/invalid observation recovery, freshness boundary and tick
wrap, pending disable, repeated Apply, setter/getter/mismatch/release/cleanup
failure halt, no retries, thread failure, foreign identity rejection, initial
read identity and invalid-driver gate.

Current reports:
`build/dimmer-control-tests/dimmer-control-validation.json` and candidate
`../GMarket-replacement-v1-candidate/dimmer-control-arm-validation.json`.
They pin the producer and all compiled production/fixture sources.
`compiledARM:true`, `controllerIntegrated:true` describe this executable ARM
boundary test; `nativeDriverTested:false` and `physicalHardwareTested:false`
remain explicit. UI rendering and snapshot/OS/driver APIs are fixtures. A separate
native test must show original MIM frames through the reader/controller snapshot,
real display-driver SPI readback, actual page taps and lifecycle. No native run
was started by this worker. LCD power is not implemented; see DIMMER-NOTES.md for
the original unsupported18A96 correction.
