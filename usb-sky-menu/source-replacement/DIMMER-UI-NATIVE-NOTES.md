# Private dimmer UI original-ROM fixture

The final frozen-source original-ROM run passes all16 scenarios at step16,
maskFFFF. Candidate `dimmer-ui-native-validation.json` records the exact ten
setters, original-DDI getter evidence, queued/drained MIM frames, actual
shutdown/reopen, zero readiness and unchanged current app/host/source pins.
Reviewed current captures are archived as `dimmer-ui-native-frame.png` and
`dimmer-ui-unavailable-native-frame.png`. This proves the private emulated
integration only: selective native readback-failure, physical panel/vehicle and
mode/level restart persistence remain untested. Full package sealing still
requires every other final native gate.

`run-dimmer-ui-native.py --build-only` builds the private ARM probe without
running CERF. Actual runs require the root's serialized native lease and frozen
private Vehicle app/host/bootstrap. That app uses the existing marker-gated
`GM_VEHICLE_UI_FIXTURE` startup and opens original `MIM1:`; the peer queues
numbered E0/95 packets through UART1 RHR, real driver reads, production reader,
worker and UI snapshots. No application state, receive ring, paint or readiness
is injected by this fixture.

The probe starts with independent original-DDI setter/getter level128, opens
the real dimmer page11 from manual brightness, and verifies mode/level edits
followed by Cancel make no hardware job. It applies logical level5 in Day
(raw105), Night (raw30) and Auto using fresh illumination0/1 observations.
Repeated fresh same-value packets must leave the display job revision unchanged.
The probe also receives fresh same-value data on Vehicle, visits Home and
returns through the manual brightness page to dimmer without editing; policy
must remain enabled and no extra setter may occur. A read-only manual-page
query can advance the shared worker revision, so same-value revision comparison
is taken after that query completes; exact SPI setters still guard the full path.
Silence beyond3000ms and real transport shutdown must retain the last verified
level and produce no further hardware setter. Fresh data resumes Auto only
while enabled. Cooperative stop diagnostics61..64 require actual worker
termination and absent MIM port/owner/reader handles before close, external peer
reset and app relaunch.

After reopening, explicit Disable prevents following new data. Explicit Apply
can reenable; a subsequent manual brightness edit/Apply disables Auto and fresh
packets must leave that manual level untouched. Final clean close is followed
by independently restoring private display128. Settings are process-local;
this test does not claim persistence or physical illumination behavior.

Success is maskFFFF at step16. Sixteen records include actual driver and dimmer
states, connection/readiness, receipt/counter and job/join revisions. Both global
readiness flags must remain zero throughout. The report requires the exact SPI
setter sequence128/105/30/105/30/105/30/105/121/128 and independent getter responses
for all four raw levels. Queue controls1..6 and8..11 must fully drain through
guest RHR; reset is control7. These logs plus pinned maintained source establish
the tested path. A build-only success is not a native pass.

Selective later getter failure is not available in the existing global
suppressed-reply peer. Accordingly this fixture reports native readback-failure
coverage false. The controller's compiled failure/identity checks and the
separate actual original-driver timeout test remain distinct evidence.

The runner pins app/host build metadata, producer, probe, original boot harness,
bootstrap and all app/host source files before running, and verifies them after
completion. It requires original DDI/dispatch preservation and unchanged normal
host. Physical panel/vehicle acceptance remains false. Private executables and
marker files must never be deployed.
