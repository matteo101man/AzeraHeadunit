# Dedicated radio foundations

`runtime/radio.c/.h` is a worker-owned, OS-independent AM/FM foundation. It is not yet included by the CE worker or UI and grants no global hardware/initialization readiness. `validate-radio.py` executes the actual module as ARM code:592 checks, plus87 unchanged original LibRadio/LibSound ARM checks. Startup packets and preset frequencies are directly compared with those original execution traces. No native or physical tuner acceptance is claimed.

## Integration contract

1. After the actual exclusive MIM owner has opened successfully, call `gm_radio_attach(r, transport_epoch)` with a nonzero epoch owned by that connection. Reset radio observations on every actual new connection; do not reuse a prior source event. Route actual completed application packets to `gm_radio_receive` from the existing worker, including before radio mode starts.
2. A complete original `E0 05 14 71 xx xx xx` establishes a radio source observation. It does not grant writes. `gm_radio_begin(r,&actual_boot,&actual_status_init,transport_epoch,exclusive,band,now)` additionally requires actual bootstrap HANDOFF, seen-ready/ACC flags, nonzero epochs, no outstanding bootstrap submission, completed three-query status transaction, matching transport epoch, fresh source event and explicit exclusive local coordinator grant. It rejects incomplete facts and caller values other than exclusive=1. The module cannot inspect OS handle ownership or competing app priorities; the integrating worker must derive that grant from its real MIM owner and mode/priority coordinator, never UI diagnostics or an ACK.
3. Call `gm_radio_tick` before scheduling work. `gm_radio_next` returns one packet and ticket; do the actual MIM write outside the queue mutex. Report epoch/ticket/result/actual count/error/time through `gm_radio_written`. Keep returned length/ticket locally: a busy/failed next call resets output arguments. Four ordered writes are `band 01 60`, `band 03 64 00 00`, `band 02 49 band`, `band 02 4A band`. Exact completed writes advance submission state only. Failed/short writes enter UNKNOWN and invalidate exclusive capability; stale tickets cannot advance a restarted epoch.
4. Mode start must then receive fresh matching bounded basic59 and full preset5A observations. Basic frames require18 application bytes. Preset frames require75 bytes because the original full parser reads72 payload bytes independently of its length argument. The standalone decoder validates band/frequencies before committing any fields. Six preset frequencies use the recovered AM/FM formulas; slot arguments are1..6 as enforced by HGAMedia, including rejection of serializer byte truncation cases. Metadata/HD/preset-name decoding is not implemented.
5. `gm_radio_capable(r,now)` requires the four actual submissions, attached epoch, exclusive grant and three fresh source/basic/preset observations. These are feature-specific conditions, not complete HGA readiness or evidence of physical/audio performance. `gm_radio_request` supports BAND, TUNE, SEEK, STORE and RECALL, yielding a ticket/packet for one MIM write. A band request invalidates old band observations; subsequent basic/preset readbacks must match the requested band before capability returns. Direction is strictly ±1 and store/recall slot1..6.
6. Completed driver writes are SUBMITTED. Subsequent appropriate status is `GM_RADIO_OBSERVED=10`, explicitly distinct from CONFIRMED: the protocol has no request IDs, and any unsolicited matching-band update can satisfy this observation. The UI must show station/preset observations independently from request outcome. Pending requests become UNKNOWN after2000ms without observations; no automatic retry is issued.
7. The worker must immediately call `gm_radio_revoke` when it loses local exclusive mode/priority, when reverse/call/voice routing requires interruption, or when upstream boot/status evidence becomes invalid. Complete source-off or other-source events revoke inside the module. Source authority expires after3000ms and disconnect clears it. `gm_radio_disconnect` must follow actual driver/worker failure or shutdown, not silence. Startup/observation acquisition has a local5000ms deadline. Explicit reconnect/restart uses fresh actual source evidence and an incremented radio epoch.

## Remaining integration requirements

There is deliberately no live write integration yet. Root must own CE worker routing, nonblocking write scheduling, real connection epochs, coordinator arbitration/revoke wiring and feature UI. Normal transport remains disabled. The old parked peer must supply complete power events and real basic/preset replies; its ACK and shortened power reply cannot establish capability. A native fixture must prove original MIM WriteFile/ReadFile, UART wire delivery, all four startup submissions, source/basic/preset gates, user commands, withheld readback, malformed packets, interruptions and close/reopen before any adapter activation.

Freshness is a conservative local policy shared with the existing core. The integrating scheduler needs an evidenced refresh strategy for source/basic/preset observations; this module does not manufacture refresh events or periodically resend uncertain commands. A physical MCU that reports source only on transitions will require recovered source-query behavior before maintaining the3000ms grant. This is a genuine prerequisite for sustained writable operation. Source-on and local SoundAuthority alone cannot establish actual audible routing or the complete external priority contract.

Original LibRadio `lRadioInit` is a no-op. Original ModeStart marks a local active flag and calls SoundAuthority(1); LibSound's setter is only a bounded local state selector. Original ModeEnd(0) releases that selector and saves dirty factory backup, while a nonzero handoff preserves it. The standalone foundation changes no factory backup. A preset store observation is an MCU observation; reboot retention, standalone-owned persistence and actual radio reception remain unverified.

## Follow-up integration findings

Read-only inspection of original `analysis/LibSystem.dll.arm.txt` identifies an additional controller transition not included in this foundation. Function102B4C reads current SoundAuthority, dispatches old-mode End with handoff=(newmode!=0), and starts the requested mode through10224C. Radio maps to mode1. Source-on handler10302C calls source dispatch102F5C, records the selected source in System state+8, and after successful mode start emits `E0 02 04 <source>`; radio source is71. The new adapter must differential-test this mode-on acknowledgment and its ordering before live integration. Its write is a controller notification, not evidence that a particular tuner operation completed.

Original SoundAuthority setter1014AC holds a local selector with no timestamp, and the recovered mode transitions release/change it on events. The3000ms source deadline in current core/radio is a conservative standalone policy, not a recovered OEM lease duration. Sustained operation therefore needs a separately tested connection-epoch mode coordinator grant, distinct from freshness of displayed source/frequency observations. Do not refresh authority timestamps with synthetic heartbeats or treat radio status as a power/source event. Genuine source-off/change, priority interruption, transport failure and actual shutdown must revoke the grant. Exact call/reverse/VUI preemption and restoration rules remain unproven; event-driven behavior alone does not permit inventing them.

Recommended maintained integration points are `ce-runtime.c`'s actual MIM attach, completed-packet receive loop, post-tick priority decision, and existing next/unlock/MIM-write/relock/written scheduler. Revoke before command scheduling on faults/stopping/ownership changes, then disconnect after actual teardown. Only dedicated verified radio capabilities can replace the existing feature-write refusal; global replacement readiness remains false. `owners.c` preflight plus the real MIM owner mutex excludes competing drivers but does not itself coordinate audio/display priorities. Existing VUI route/use state provides an explicit competing transaction to consider; the tested display planner is not yet a complete main-controller coordinator.

Basic/preset query49/4A serializers are proven; any periodic query interval would be an explicit local policy. Whether the existing startup query `E0 01 0A` elicits a complete fresh power/source event is not established by current evidence, so it cannot justify authority renewal. Native validation must cover missing/late responses, ACK-only outcomes, source changes, genuine interruptions and restoration, driver ownership and close/reopen. Physical tuner reception and audible routing remain separate acceptance requirements.

Further original ARM trace review narrows these rules. LibSystem reverse handler101C9C changes rear-view/video status and display presentation but does not call radio ModeEnd or alter SoundAuthority. Therefore revoking radio on reverse is a proposed conservative standalone coordinator policy, not recovered original radio behavior. Original interruption/restoration policy still needs independent recovery.

For source-on transitions, differing-source ModeStart return<=0 suppresses the `E0 02 04` acknowledgment and selected-source update, while earlier power-state changes remain (no rollback). The normal same-source branch skips ModeStart, sends one acknowledgment and returns-1. Same-source restart clears its restart flag before attempting ModeStart: positive return sends two acknowledgments; failure still sends one. Send return values are ignored by the original code. Do not reduce these branches to a universal single ACK or infer mode success from its presence. Actual ACC-off102D08 and power-off102D90 call ModeEnd(0) before their `E0:01/05` source70 notifications. These findings are follow-up integration evidence only; current radio foundation does not implement the coordinator branches.

## Worker integration (2026-10-09)

The radio module is now compiled into the worker through `ce-runtime.c` together with the LibSystem-derived coordinator (`MODE-NOTES.md`). Changes to the foundation:

* Source authority is accepted for any radio band source 71/81/82, since original LibSystem 102F5C dispatches those to radio ModeStart with that band. Other sources still revoke.
* `gm_radio_end` is the coordinator's ModeEnd: it drops the exclusive grant but keeps a still-fresh source observation.
* `validate-radio.py` now has 791 checks (band-source authority, non-radio revocation, ModeEnd semantics).

Worker behaviour: MIM attach increments a nonzero transport epoch and attaches radio. Startup writes `60/64/49/4A` are scheduled through the existing unlocked write path, and so are UI Seek/Tune (`GM_SEEK`/`GM_TUNE`) once `gm_radio_capable`. Each operation is acknowledged in command history as ACCEPTED; its outcome is the radio module's OBSERVED/UNKNOWN. Other UI radio commands (source selection, presets) remain unavailable. The UI home page shows fresh radio frequency and an observation-only status.

`validate-controller.py` (146 checks) runs the actual worker with simulated CE APIs and MCU replies. It covers the exact write order `E0 02 04 81` → `81 01 60` → `81 03 64 00 00` → `81 02 49 81` → `81 02 4A 81` → seek `81 01 27`, plus source-before-initialization, power-off ModeEnd/`E0 02 05 70`, non-radio source, short write fault and shutdown revocation.

A private native test (`run-radio-ui-native.py`, `private/radio-ui-test.c`) uses an isolated CERF build (`analysis/emulator-tools/build-radio-cerf.ps1`, sources in `analysis/emulator-tools/radio-source`) whose synthetic tuner peer answers radio queries and accepts `RSOURCE n` / `RPOWEROFF` control events. Physical tuner reception, audible routing and the 3000ms source-freshness renewal on a real MCU remain unverified.

## Sustained operation and presets (2026-10-09, later batch)

**Event-driven grant.** Original SoundAuthority (LibSystem 1014AC) is a local selector with no timestamp; mode changes, ACC-off and power-off end it. With the coordinator now providing that grant, `gm_radio_tick` no longer revokes when the source observation ages. Age only clears `authority_valid`, so a *new* `gm_radio_begin` still needs a fresh source event. The grant ends on coordinator ModeEnd (`gm_radio_end`), a non-radio source, E0 15 power-off, a failed or short write, transport loss or shutdown. `gm_radio_capable` requires the grant plus fresh (≤3000ms) basic and preset observations.

**Local refresh policy.** `gm_radio_refresh` is explicit standalone policy, not recovered OEM timing. While the grant is held and no write is inflight, it re-queries basic `49` every 1000ms and full presets `4A` every 2000ms. It does not run while a seek/tune/preset request is pending, so its replies cannot satisfy that request's observation. The exception is a submitted band change, which needs readback of the new band, and only matching-band frames are accepted. Missing replies let observations age out: capability drops, and after the acquisition window the phase becomes UNKNOWN. A band request restarts the 5000ms acquisition window. Real MCU status cadence is unknown; if the MCU volunteers status, the queries are redundant but harmless reads.

**Presets.** New IPC op `GM_PRESET` (18): argument slot 1..6, argument2 0 recall / 1 store, mapped to `0x2A`/`0x29`. The Radio presets page (gm_page 12) opens from the AM or FM/HD source tile when the radio reports that band. It shows fresh preset observations, recalls on tap and stores the current station in store mode. Outcomes are OBSERVED/UNKNOWN only.

Evidence: `validate-radio.py` 896 checks (20s sustained refresh, refresh failure, band change restoring through refreshed readback). `validate-controller.py` 153 checks (6s worker run with periodic queries, recall/store ordering and observed outcomes). The native radio run passes mask1FF: capability held 4.5s past the old expiry without new source events; recall of preset 3 observed 87.90 and storing preset 1 observed in preset readback, both through real taps. Band switching from the UI stays unavailable because the MCU's response to a band request is not established.

## Centered radio control page (November 13 continuation)

Sources → AM or FM/HD now opens a radio page with centered 56-pixel AM/FM1/FM2,
tune and seek controls, plus Presets and Sources navigation. `GM_BAND` is appended
as operation 18 with a typed band argument (`71`, `81`, `82` hex); existing IPC
operation numbers are unchanged. Only the dedicated capability-gated radio worker
can submit it. The generic encoder provides no fallback write.

The UI queues at most one request of its own, rejects an overlapping request or
queued preset, and requires current radio capability under the runtime mutex.
Selecting the current band queues no write. The view reports busy state and
recomputes capability when read, hiding expired station/preset observations.
Changing bands invalidates old observations until matching new-band readback;
the display never changes a station merely because a command was queued.

Seven actual ARM page/queue groups cover bounds, typed requests, overlap,
same-band no-op, target gaps, expired data and navigation. The existing core,
controller and radio-module ARM suites still pass. The original-ROM test now
passes mask1FFF: actual touches tune down, change AM → FM2 → FM1, then recall
and store presets. Exact new wire packets are `81 02 25 00`, `71 01 01`,
`82 01 01`, `81 01 01`. The private tuner peer tracks one selected band and
answers only that band's queries. This extends the earlier synthetic test; it
does not establish the physical MCU's response, reception or audible routing.

`integration-lab/verify-radio-controls.py` checks current source/binary pins and
the shared normal/private app sources. The normal app still starts with MIM
transport disabled. Full radio acceptance and the factory replacement remain
unfinished.
# Rendered-state acceptance

The private original-ROM radio test now waits for the actual radio page's
snapshot to show each readback before issuing the next band request. Its
read-only render diagnostics verify FM1 91.55 MHz, AM 730 kHz, FM2 91.55 MHz
and FM1 again. Stable screens are captured between changes. This separates a
correct pending/unavailable image during a band change from the later ready
state; successful worker readback alone no longer satisfies this UI gate.
The trial one-millisecond snapshot wait did not address that test issue and was
removed. Production snapshot reads retain their original zero-wait behavior.

