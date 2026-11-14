# Controller lifecycle work in progress

`runtime/lifecycle.c` is a maintained, compiled ARM component for bounded
controller intent and MCU observations. It is now part of the controller core.
The worker tick begins it after an exact bootstrap handoff; the ordinary app's
transport remains unattached. It does not open hardware, launch processes or grant
initialization readiness. `validate-lifecycle.py` executes original StandBy
handler 0x1632C and its packet accessors, comparing all 256 ACC bytes and 256
four-byte power patterns for each branch, plus all 256 application arguments
for both power requests. OS logging, routing and next-state entry are fixtures.
Its 3,872 checks pass, including core bootstrap integration, authentication,
independent observation expiry, off-event authority revocation and reconnect.
This is not a full controller or shutdown acceptance test.

The trusted controller must pass authenticated app messages through
`gm_app_event`, separately from trusted MCU events through `gm_receive`.
It retains these observations with independent validity and timestamps:

* MCU E0:12 carries one opaque ACC byte; do not infer its bit meanings.
* MCU E0:14/15 each carry four opaque power bytes. Original StandBy stores on
  bytes at state+7 and off bytes at state+11, with separate received flags at
  +5/+6. A short synthetic power packet is insufficient for this contract.
* App E0:04/05 carries one requested app byte. Original StandBy stores app+12A,
  chooses +12D on/off intent and enters SystemWinOn (442D0). E0:05 also sets
  +131 according to whether the requested byte is zero. This is a request,
  not confirmation from the MCU and not source selection.
* Original common running-state receiver 18AF8 responds to MCU E0:11 by
  entering shutdown 442F4 with reason 10. StandBy does not take that branch.
  The new component marks shutdown intent and invalidates observations, but
  actual persistence, notifications and driver teardown remain unimplemented.

Unknown and malformed events cannot mutate these fields. Disconnect clears
observations and preserves the epoch; beginning again increments it. Raw bytes
must never be displayed as a known power/ignition state without verified meanings.
The core expires ACC/on/off validity independently after three seconds. It
rejects short E0:14 power messages and revokes source/power authority immediately
on a full E0:15 off message. Shutdown intent closes command readiness and clears
status validity; complete persistence, notifications and teardown remain pending.

Factory startup order recovered from StandBy entry 1612C: window/consent setup,
DrFish, optional Sond, CD companion, media, optional TDMB and ISV. Sond and TDMB
are absent from the actual startup configuration. Media registration in
StandBy invokes 17648: ACC-on delivery, any saved four-byte power event, then
MCU requests E0:85, D0:49 and E0:0A. Navigation introduction 179F0 occurs in
running registration, not automatically in every startup phase. The passive
NAV test exercises that introduction directly; it does not reproduce StandBy.
Complete replacement must supply media's initialization responsibilities and
retain the configured navigation dependencies without launching replaced apps.
