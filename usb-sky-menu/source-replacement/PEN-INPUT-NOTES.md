# Native pen contacts

The production window previously routed every `WM_LBUTTONUP` directly to actions.
It now requires a matching foreground, visible, captured press. Orphan releases
do nothing. The policy uses the native 800 x 480 panel coordinates, with signed
16-bit mouse-message decoding so a captured negative coordinate stays outside.

A contact tolerates 12 pixels of motion on each axis. Any larger excursion,
including moving away then back, cancels that contact. A successful release uses
the original press point, preventing slight release wobble from selecting an
adjacent control. This is a global jitter allowance, not a per-button drag/drop
or full gesture system. Controls still use the existing explicit hit rectangles;
no multitouch capability or calibration correction is assumed.

Lost focus/capture, hide/deactivation, cancel mode, page/menu change, keyboard
input and close cancel a contact. An unsigned, wrap-safe 3-second limit expires
a stale press. Timer polling also releases stale capture. Releasing another
window's capture is forbidden. Existing action/worker code runs only on accepted
release; the press itself does not submit hardware commands or file jobs.

`validate-pen-ui.py` executes the production ARM window procedure against
controlled CE capture/visibility APIs. Its 17 test groups cover exact jitter and
timeout boundaries, tick wrap, signed panel edges, repeat/orphan input, capture
failure/theft, background windows, page/menu changes and next-contact recovery.
`validate-redraw-ui.py` verifies immediate accepted taps and unchanged component
polling/animation cadence. Storage and inbox worker suites also remain required.

`run-native.py --brightness-peer` uses the original ROM's actual CE capture
manager. Its contact cases reject an orphan release, a drag-return, cancel mode
and a negative release, then accept a complete jittered contact. The settings,
brightness, storage, preferences, IPC and shutdown cases must still all pass
(`checks 000003FF`). Private probes now send both down and up. Their normal tap
helpers wait up to two seconds for CE to finish foreground activation, matching
the production input requirement. The original rapid-send fixture attempted
background taps during Explorer startup; those are now correctly rejected.

Physical panel accuracy, calibration, contact noise and the 12-pixel allowance
still require the car. No touch-driver registry or calibration data is changed.

The imported capture APIs are present in the recovered original CoreDLL exports.
Their ownership rules follow Microsoft's CE documentation:
[SetCapture](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms940011(v=msdn.10)),
[ReleaseCapture](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms939750(v=msdn.10)),
[WM_CAPTURECHANGED](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms914109(v=msdn.10)).
