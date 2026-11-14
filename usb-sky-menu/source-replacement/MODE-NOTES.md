# Source/mode coordinator

`runtime/mode.c/.h` reimplements the original LibSystem source/mode coordinator:
10224C ModeStart dispatch, 102374 ModeEnd dispatch, 102B4C switch, 102F5C
source table, 102800 power transition, 10302C source-on, 102D08 ACC-off and
102D90 power-off. Subsystem effects go through a `GM_MODE_PORT` (start, end,
controller notification, SoundAuthority setter, basic/video status refresh,
backup, LCD save). ModeStart results are the subsystem's own synchronous answer.

## Evidence

`validate-mode.py` compiles the production module for ARM and executes it
side by side with the ORIGINAL LibSystem ARM (Unicorn, imports stubbed) on
identical inputs: 19,202 differential cases covering all 256 source bytes
against same/different/unset/zero selection, restart flag, four ModeStart
results and ACC state; SoundAuthority handoff for 38 authority values; direct
switch calls; ACC-off; power-off payload/selection/power/authority matrix; and
every power transition. Compared: signed return, selected/ACC/restart/previous/
power state and the ordered event stream. Excluded original side effects are
listed in the report (logging, TMU GPS-time acknowledgement, the SoundAuthority
getter itself). Nine framing checks cover the production-only packet wrapper.
Three planted mutations (missing refresh, wrong handoff flag, power-off byte
boundary) were each detected.

Recovered rules preserved exactly: power changes before dispatch and is not
rolled back; failed ModeStart suppresses ACK and selection update; same source
without restart sends one ACK and returns -1; same-source restart clears the
flag first and sends two ACKs on success; C9 selects local mode 0x20 with no
ACK; ACC-off/power-off end the mode before `E0:01/05 70`; send results are
ignored.

## Standalone integration (ce-runtime.c)

* Completed MIM packets go to `gm_radio_receive` first, then `gm_mode_receive`
  (E0 `14` source-on, `15` power-off, `11` ACC-off).
* Port start: only radio mode 1 has a standalone subsystem. It calls
  `gm_radio_begin` with the worker's real boot/status state and transport epoch,
  the exclusive grant being the coordinator's ModeStart itself. Every other
  mode answers 0, which in the original means no ACK and no selection update.
* Port end: `gm_radio_end` drops the radio grant but keeps the separate fresh
  source observation so the immediately following ModeStart can use it.
* Notifications (`E0 02 code value`) are queued (8 entries, overflow counted)
  and written outside the lock after VUI work, before radio writes.
* Basic sound/video status refresh has no recovered standalone packet; the
  port records nothing and sends nothing.
* Faults, shutdown and disconnect revoke radio and reset the coordinator.

Known standalone gap: a source-on that arrives before the worker's own
bootstrap/status gates complete gets ModeStart=0 (no ACK). The original
returned success there; the next source-on is treated as a new source and
starts normally. A real MCU's resend behaviour is not established.

Normal startup still keeps transport disabled; this path runs only in the
private transport fixture.
