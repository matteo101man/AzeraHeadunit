# First screen activation - November 15, 2026

Opening CarPlay now requests permanent screen Untake after verified USB pairing,
before a live video frame is required. This removes a startup dependency in
which the headunit waited for video while the phone could wait for a screen
request. A new verified USB connection also activates once if the page stays
open. Ordinary leave/reopen still sends Take/Untake.

All mapping work remains on the existing background worker. First activation
waits up to 30 seconds for an empty channel to be published or a matching channel
to become ready. After submission, the existing 1.5-second local observation
window and read-only uncertain-outcome tracking apply. Protocol ledger deadlines
are unchanged. A timeout or rejection never automatically repeats a mutation.
An explicit page reentry or a new verified connection can start a fresh intent.
Malformed channels, abandoned locks and changed session/USB/generation identities
are rejected. Leaving cancels an unsent activation and queues a compensating
Take; an already submitted request must resolve before the next mutation.

Seven new ARM test groups exercise first entry with no frame, delayed empty and
unready publishers, the 30-second deadline, cancellation, uncertain outcome,
identity replacement, rejection, shutdown and reconnect while remaining on the
page. Existing eleven UI, four touch and seven navigation groups are refreshed.
These unit tests use mocked IPC, thread and clock boundaries around the actual
production ARM UI code.

The native fixture initializes the unmodified independent phone resource model
from the advertised initial policy: current and permanent screen ownership are
both native. It does not call the model's autonomous phone claim method. The
actual UI sends initial Untake through the production CE mailbox and encrypted
event channel. Its 200 acknowledgment still leaves screen ownership native.
Only the subsequent authenticated phone-mode notification grants projection;
the phone peer withholds all media until the receiver acknowledges that change.
Receiver snapshots prove that the initial request and its acknowledgment occur
with no decoded video and no active projection input.

Three native USB epochs cover enrollment and two trusted reconnects. The
independent audit checks 35 typed commands, nine permanent transfers (three
initial activations and six navigation actions), 19 decoded frames, all 18
displayed images, 19 touch reports, exact encrypted messages and nonce ordering,
and retirement after the final unplug with work still active. The service and
restart checks also use the rebuilt application on the original CE ROM.

Evidence is in [the ARM report](carplay-admission/admission-arm-validation.json),
[the native report](carplay-admission/native-validation.json) and
[the independent audit](carplay-admission/checkpoint.json). The prior
[permanent handoff checkpoint](STATUS-carplay-permanent.md) describes the
temporary/permanent distinction and the pinned MIT Kotlin phone oracle.

```powershell
python usb-sky-menu/source-replacement/sync-carplay-control.py --check
python usb-sky-menu/source-replacement/validate-carplay-ui.py
python usb-sky-menu/source-replacement/validate-carplay-touch.py
python usb-sky-menu/source-replacement/validate-carplay-navigation.py
python usb-sky-menu/source-replacement/validate-carplay-admission.py
python usb-sky-menu/source-replacement/build.py --component app
python carplay-ce/tests/run_service_native.py
python carplay-ce/tests/run_host_native.py --isolated-host
python carplay-ce/tests/run_usb_admission_native.py --isolated-host
python carplay-ce/verify-usb-admission.py
```

This is a screen-only emulated integration using synthetic authentication,
credentials, time, dimensions and capabilities. The phone model is independent
open-source code, not Apple iOS or a physical iPhone. Audio/microphone transport,
full application-state negotiation, factory camera/call/display arbitration,
real MFi authentication, shipping receiver installation and physical car/phone
acceptance remain open. No factory firmware was flashed or startup enabled.
