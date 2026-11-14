# Manual display brightness

`ui/brightness.c` provides an asynchronous manual-brightness page. It includes
`runtime/brightness-ce.c`, whose worker obtains a DC for the existing app window,
queries actual brightness through the original display driver's escape
`0x18A95` (four-byte output), and releases the same window/DC pair. Explicit
Apply sends a four-byte DWORD through escape `0x18A94`, then queries again.
Only a successful setter, valid matching readback, DC release, actual terminal
thread join and successful thread-handle close can publish an accepted update.

The page uses driver bytes 0..255, rather than pretending to implement the
factory user-level mapping 0..10. The recovered `LibVideo.dll` brightness helper
at `0x1049BC` translates factory levels and dimmer/illumination state before
calling the same setter escape. The recovered `ddi.dll` handler at
`0xC08E49E0` masks setter input to eight bits, sends SPI command
`0x30000000 | value`, and returns 1 after queuing it. That return alone does not
acknowledge a changed level. Getter escape `0x18A95` requests `0x10000000` and
its receive worker consumes response class `0x20000000 | value`.

Both driver operations run on one CE worker, not the window thread. The job is
immutable to the UI from creation until `WaitForSingleObject(thread,0)` proves
the worker is terminal. While live, the UI does not inspect job fields, overwrite
them, submit another operation, close its handle or destroy its owning window.
After terminal join, the completed result is immutable. This ownership transfer
avoids a shared mutable snapshot and therefore requires no blocking UI mutex.
Drawing uses UI-owned scalar state and makes no driver calls.

A 3500-ms observation deadline changes the UI to Driver still pending. It is
not a driver failure or cancellation and does not release ownership. The OEM
getter has a reply-event timeout, but its underlying SPI path can wait forever
when an emulated/real peer is absent. The module never force-terminates that
worker. Closing marks the lifecycle as closing; `gm_brightness_drained()` stays
false until its actual terminal witness and successful handle close. The app
must keep polling and defer window destruction while it is false. A failed
thread-handle close retains the terminal handle and reports cleanup failure,
with no automatic close retry or driver replay.

Opening or Cancel/reload schedules a fresh read. An unsupported/failed getter
invalidates the backend and does not permit Set. Editing changes only a draft,
clamped to 0..255. Apply requires valid readback state and a changed draft.
After a driver failure the old accepted value and draft are retained, backend
validity clears, and a fresh read is necessary. A setter invocation may have
changed the hardware even if it failed or readback failed: the page explicitly
reports an unverified update, rather than claiming rollback. All acquired DCs
receive a release attempt. API errors are cleared before each call; zero error
on a failed call receives a fallback error instead of being treated as success.

Integration contract: include `ui/brightness.c` after drawing/text helpers,
then use `gm_brightness_open(app_window)`, `gm_brightness_draw(dc)`,
`gm_brightness_tap(x,y)`, and timer-based `gm_brightness_poll()`. App shutdown
calls `gm_brightness_close()` and waits cooperatively for
`gm_brightness_drained()`. Closing is the app lifecycle, not navigation away
from the page. The title and bottom navigation are drawn by the page owner.
Buttons: minus x30..194, plus x215..379, minimum x410..574, maximum x595..759,
all y170..217; Apply x30..379 and Cancel/reload x410..759 at y254..301.

Diagnostic scalar fields are `gm_brightness_value`, `gm_brightness_draft`,
`gm_brightness_valid`, `gm_brightness_dirty`, `gm_brightness_pending`,
`gm_brightness_closing`, `gm_brightness_error`, `gm_brightness_close_error`,
`gm_brightness_result`, `gm_brightness_write_attempted`; thread/window are
`gm_brightness_thread` and `gm_brightness_window`. Result 0 is neutral, 1 pending,
2 queried, 3 applied, 4 driver/creation failure, 5 still pending (including failed
observation), 6 closing/waiting, 7 terminal handle-close failure.

`validate-brightness-ui.py` executes the actual compiled ARMv4T UI and CE worker
with controlled DC/escape/thread API outcomes. Its 338 cases cover all returned
brightness bytes, draft clamping/no writes, exact escape arguments, asynchronous
result transfer, terminal join/close, API failures, failed/mismatched readback,
partial setter changes, reload/cancel, DWORD timer wrap, pending shutdown and
cleanup failure. These APIs are fixtures; separate original-ROM driver/SPI
verification is required. Automatic illumination/dimmer integration, LCD-off,
factory mapping and saved preferences/power-loss behavior remain unfinished.
Neither this module nor its ARM report establishes physical brightness.
