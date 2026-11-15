# Permanent screen handoff - November 15, 2026

Normal GMarket page navigation now requests permanent screen transfers. Leaving
a live projection sends Take for the native interface; reopening CarPlay sends
Untake. Temporary borrow/return remain separate supported operations. This
distinction follows Apple's [resource-management overview](https://developer.apple.com/videos/play/wwdc2016/723/):
ordinary native UI selection is a lasting switch, while a borrow represents a
temporary interruption.

`screen-permanent.c` sends main-screen resource 1 through the existing paired
event ledger. Take uses transfer type 1, user priority 500, take constraint 500
and borrow constraint 100. Untake uses type 2 and omits the take-only fields.
Neither operation carries a borrow ID. These are explicit normal-navigation
policy values, not camera/call priority. Queueing and a 200 acknowledgment never
change local ownership. Only authenticated `modesChanged` does that.

The public screen channel adds operations 3/4 for Take/Untake, retaining 1/2 for
temporary borrow/return and preserving its 128-byte layout. Older consumers
reject the new operation values. The CE owner still detaches under its mutex,
queues transport outside that mutex and acknowledges only the same local slot.
Touch cancellation drains first; heartbeat-only publication keeps long gestures
from making an otherwise live channel stale. The UI retains uncertain requests,
does not resend them under new sequences and fences session/epoch/generation.

The independent resource oracle compiles the unmodified MIT-licensed
[CarPToCarL phone-side resource model](https://github.com/jjuugk/CarPToCarL/blob/88a2ff6d7e1ce21178861e68cd6f3ce7e19ef353/app/src/main/java/io/github/shaonialife/carptocar/airplay/AirPlayResourceState.kt).
Its pinned source and license are fetched into the research cache. Kotlin/JVM
is used only on the development PC; the headunit implementation remains native
C and has no Java/Kotlin dependency. Compiler artifacts are checksum-pinned and
cached on D:. No Apple SDK or Xcode download is involved.

Seven new ARM groups compare real paired Take/Untake bytes with the Rust plist
encoder and the independent phone state model. They exercise acknowledgment
without a grant, rejection, timeout, generation replacement, invalid inputs,
queue limits and a mixed permanent/temporary sequence. In that sequence Untake
returns permanent ownership to the phone while an existing borrow keeps current
ownership on the accessory. Touch remains unavailable until that borrow ends.
The existing temporary-transfer and screen-control behavior remains covered.

The native fixture uses actual footer and Phone/CarPlay menu taps. Its phone peer
waits for the exact authenticated requests before sending notifications derived
from the unmodified model. The startup model first consumes the declared screen
policy and then claims the screen through its own arbitration method. Public
mapping snapshots record both current and permanent ownership after each action.
The startup/RECORD, touch-release ordering, decoded-video and unplug checks remain.

The [permanent-transfer ARM proof](carplay-permanent/permanent-arm-validation.json),
[phone oracle build](carplay-permanent/phone-oracle-build.json),
[UI proof](carplay-permanent/navigation-arm-validation.json),
[native run](carplay-permanent/native-validation.json) and
[independent audit](carplay-permanent/checkpoint.json) record the exact scope.
The oracle is an independent open-source phone model, not Apple's iOS code or
evidence of physical iPhone compatibility.

```powershell
python carplay-ce/tests/build_resource_oracle.py
python carplay-ce/tests/validate_screen_permanent.py
python carplay-ce/tests/validate_screen_control.py
python usb-sky-menu/source-replacement/sync-carplay-control.py --check
python usb-sky-menu/source-replacement/validate-carplay-navigation.py
python usb-sky-menu/source-replacement/validate-carplay-ui.py
python usb-sky-menu/source-replacement/validate-carplay-touch.py
python usb-sky-menu/source-replacement/build.py --component app
python carplay-ce/tests/run_service_native.py
python carplay-ce/tests/run_host_native.py --isolated-host
python carplay-ce/tests/run_usb_permanent_native.py --isolated-host
python carplay-ce/verify-usb-permanent.py
```

First-entry focus before a live frame, factory camera/call/display arbitration, full application-state negotiation,
audio/microphone routing, real MFi, shipping receiver installation and physical
car/iPhone acceptance remain open. The receiver composition, physical dimensions,
FPS, credentials, time and accessory authentication remain explicit lab policy.
No factory firmware was flashed.
