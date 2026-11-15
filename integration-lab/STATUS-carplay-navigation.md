# Normal CarPlay page handoff - November 15, 2026

`ui/carplay-screen.c` connects the normal GMarket footer and Phone/CarPlay menu
routes to the public native screen-control mailbox. Leaving a displayed live
projection requests borrow for the local interface; reopening that CarPlay page
requests return to the phone. Opening a pairing page without a live projection
does not automatically request the screen. The pairing IPC and touch IPC layouts
are unchanged. The build checks that the two public screen-control sources match
their native core copies.

The UI records navigation intent and starts a mapping worker. Mapping creation,
snapshot reads, submission, reply tracking and cleanup run off the UI thread.
Borrow waits for the local touch worker to drain. The receiver services pending
input/cancellation before accepting its screen request. One uncertain submitted
action blocks another mutation until the same local sequence resolves; status
jobs only observe it. A rapid leave/reopen retains the latest unsent intent.
Rejection does not automatically retry. Publisher session, USB epoch and paired
generation fence commands, including return after the cached pairing status has
expired. A final 200 remains an acknowledgment, not an ownership grant.

The first sustained native gesture exposed a liveness bug in request deferral:
skipping dispatch also skipped heartbeat publication. The receiver now uses
`cp_ce_screen_control_beat` while input is busy. It refreshes the channel under
its nonblocking mutex without taking or applying navigation work. It does not
renew the timestamp of an already queued action. A tenth core ARM group holds
dispatch for four seconds and proves both channel freshness and eventual local
action expiry without sending a request. Protocol response deadlines are unchanged.

Cooperative shutdown stops unsent work and retains each worker until its exit
query, terminal wait, handle close and mapping cleanup complete. Cleanup failures
retry while ownership is retained. Neither rendering nor navigation callbacks
perform USB, crypto, decoding or synchronous shared-memory work.

Seven new ARM groups exercise the actual footer/hub routes, delayed and missing
responses, rapid reopen, status-only resolution, replacement identities, stale
generation, malformed/abandoned/contended maps, rejection, sequence exhaustion,
cleanup failures and shutdown. Existing pairing UI and touch suites also pass.

The native fixture uses only ordinary window messages to command navigation.
It cancels a held contact through the real WndProc, waits for the independently
acknowledged all-up report, taps Home, then Phone and CarPlay. The actual app
worker sends borrow/return through the production named mapping and native CE
bridge. The phone peer waits for the exact encrypted requests before sending
responses and authenticated ownership notifications. The parent probe reads
mapping snapshots only after the app has acted; it never submits a screen
command, changes the page directly, or injects an ownership grant.

This navigation fixture's all-up occurs before borrow, so it does not claim that
an ownership notification releases a live contact. That separate scenario is
covered by the earlier screen-focus and mailbox checkpoints. Here the interface
withdraws because of navigation, authenticated ownership changes while it is
hidden, and return still requires fresh video before touch resumes.

The [ARM navigation report](carplay-navigation/navigation-arm-validation.json),
[existing UI report](carplay-navigation/ui-arm-validation.json),
[touch report](carplay-navigation/touch-arm-validation.json),
[core mailbox report](carplay-navigation/control-arm-validation.json),
[native report](carplay-navigation/native-validation.json) and
[independent audit](carplay-navigation/checkpoint.json) record source hashes and
their exact tested scope.

```powershell
python usb-sky-menu/source-replacement/sync-carplay-control.py --check
python usb-sky-menu/source-replacement/validate-carplay-navigation.py
python usb-sky-menu/source-replacement/validate-carplay-ui.py
python usb-sky-menu/source-replacement/validate-carplay-touch.py
python usb-sky-menu/source-replacement/build.py --component app
python carplay-ce/tests/run_service_native.py
python carplay-ce/tests/run_host_native.py --isolated-host
python carplay-ce/tests/run_usb_navigation_native.py --isolated-host
python carplay-ce/verify-usb-navigation.py
```

The final audit verifies six normal navigation actions, all 32 typed event
commands, nineteen touch acknowledgments, nineteen decoded pictures and eighteen
displayed viewports. The original-ROM resident service and standalone host
proofs were refreshed against the same rebuilt interface before that audit.

Initial /info resource policy, complete startup/RECORD negotiation, Take/Untake,
factory camera/call/display priority, audio/microphone arbitration, real MFi,
shipping receiver installation and physical iPhone/car acceptance remain open.
The app now contains normal navigation routing, while the running native
receiver remains an explicit lab composition. Physical dimensions/FPS,
credentials, authentication and time remain synthetic fixture policy. No factory
firmware was flashed.
