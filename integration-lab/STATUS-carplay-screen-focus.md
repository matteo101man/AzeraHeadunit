# Main-screen ownership and focus handoff — November 15, 2026

`screen-resource.c` consumes authenticated `modesChanged` notifications for
main-screen resource `1`. Current entity `1` means phone ownership; `0` or `2`
withdraws projection input. `permanentEntity` is tracked separately and never
overrides the current owner during a borrow. Unknown ownership starts unavailable.
Schema reference: [CarDeck sender](https://github.com/shaonialife/cardeck/blob/503ed3730d5a9365272294b79306cea5fcce115b/app/src/main/java/io/github/shaonialife/cardeck/airplay/AirPlayClient.kt).

The 36-byte policy validates a complete snapshot before committing it. Duplicate
main-screen entries, malformed values and counter exhaustion cannot partially
change ownership. Repeated snapshots are idempotent. Audio-only, app-state-only
and unrelated notifications pass to other handlers. Parser workspace is borrowed
and erased. Pairing loss, replacement generation and stop erase local policy;
the module never stops a replacement backend or invents a grant from an ACK.

`projection-focus.c` adds a reversible pause to the existing input owner without
changing its 376-byte context or the 480-byte shared mapping. A focus pause uses
suspended state `2`; existing terminal fault state `1` cannot be resumed. Under
the input mutex, pause withdraws readiness/client ownership, clears queued work
and advances the cancellation fence. Input/event sequence counters are preserved.
The caller discards its detached work. Even a retained old contact is rejected
after restoration because its cancellation serial is older than the fence.

Release is queued through the existing touch/event owner outside the IPC mutex.
Resume waits for ordered all-up to enter that service. The application must also
require a fresh usable video publication. Cancellation exhaustion still permits
release, but returns LIMIT and prevents resume; the caller then retires the owner.
Foreign maps, geometry changes and stale backend generations are not mutated.

The native composition closes the frame publisher when ownership is lost while
retaining the paired event channel and decoder. The actual GMarket page remains
selected and reports video/input unavailable with no held local contact. After
the phone restores ownership, a fresh frame publisher opens and input resumes
only after the next authenticated frame is decoded and published. The native
probe waits for UI video/touch/capture flags to clear before allowing restoration.

The test phone grants, revokes and restores screen ownership in each of three
USB epochs. Revocation occurs with a finger down. An all-up report precedes the
next contact. The guest confirms withdrawal before the phone restores ownership
and supplies fresh video. The phone pauses frame delivery during this handoff;
the composition's decode/drop branch while revoked is not continuous-stream or
physical-performance evidence. Normal and resumed viewports are checked against
independent pixel references. The later WM_KILLFOCUS probe is an idle cleanup
check here; this run attributes the all-up to ownership loss, not that message.

Seven ARM resource groups and six input-focus groups cover atomic snapshots,
initial refusal, borrowing, duplicates, stale generations, malformed input,
authentication failure, ordered release, stale detached work, counter fencing,
terminal faults and foreign-map refusal. The full native test retains one SRP
enrollment, two trusted reconnects, nineteen touch acknowledgements, nineteen
decoded pictures, eighteen displayed viewports and held-contact unplug.

The [native run](carplay-screen-focus/native-validation.json),
[independent audit](carplay-screen-focus/checkpoint.json),
[resource ARM tests](carplay-screen-focus/resource-arm-validation.json) and
[input-focus ARM tests](carplay-screen-focus/focus-arm-validation.json) pass.
The [ownership event captures](carplay-screen-focus/ownership-events.json)
include all nine notifications and the guest withdrawal telemetry.

```powershell
python carplay-ce/tests/validate_screen_resource.py
python carplay-ce/tests/validate_projection_focus.py
python carplay-ce/tests/run_usb_screen_focus_native.py --isolated-host
python carplay-ce/verify-usb-screen-focus.py
```

This is notification handling and projection focus policy in an explicit native
fixture. Outgoing changeModes requests, initial /info resource policy, actual
factory LCD/camera/call priority, audio/microphone ownership, production startup,
real accessory authentication and physical phone/car acceptance remain open.
The ROM/USB host, MFi, credentials, clock and physical display profile are private
test fixtures. No car firmware was flashed.
