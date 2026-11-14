# Reverse and illumination observations

The controller now decodes MCU application packets with device `E0`, function
`95`, and at least two payload bytes. First payload byte bit 2 is reverse-view
status; bit 0 is illumination. The original LibSystem handler at `0x101c9c`
stores reverse-view mode as 0 or 2; the controller snapshot stores a boolean.
Other bits do not establish ignition, speed or a decoded steering-wheel key.

The outer application-packet length must agree exactly with the buffer length.
At least five bytes are required, even though the factory helper's length guard
can allow access past a one-byte payload. Additional bounded bytes are accepted
without inventing meanings for them. Invalid packets do not refresh an old
observation. Valid repeated packets advance receipt time and snapshot revision.
Reverse and illumination expire after three seconds and become unavailable on
disconnect. Neither observation grants hardware or initialization readiness.

`validate-vehicle.py` executes both compiled controller C and the original
LibSystem ARM handler. It covers the full first-byte domain, eight independent
second-byte values, and all prior reverse/illumination combinations. Factory
video, logging and GDI boundaries are fixtures. It also checks invalid lengths,
foreign channels, extensions, receipt refresh, timer wrap and disconnect.

Result: 8,192 original-ARM field comparisons and 26 additional contract checks
passed. Current core, stream, lifecycle, worker and bootstrap regression suites
also passed. Instruction tracing is restricted to fixture API entry addresses;
the original handler's internal instructions still execute unchanged.

The original handler calls `lVideoSetRearviewStatus(2)` followed by
`lVideoShowRearView(1)` for every active reverse report, including repeated
reports. The replacement currently records observations only. Camera routing,
repeat presentation, foreground switching, LCD blanking and dimming still need
their own maintained owners and arbitration. No camera or display acceptance
is established by this decoder.

The updated controller probe now passes on the original CE ROM. It injects an
explicit synthetic packet under the real worker mutex and verifies decoded
fields, short-packet refusal, unchanged hardware gates and the copied UI
snapshot. The vehicle packet is not supplied by the emulated MCU or physical
headunit, so this does not prove its transport delivery. MIM, standalone UI/IPC
and independent recovery-manager checks were also refreshed for the new build.
The development package includes the current decoder and evidence. Factory
startup remains unchanged, and complete replacement acceptance is still pending.

## Standalone observation page

`ui/vehicle-status.c` presents the two maintained observations on the Vehicle
page. It reads the actual UI snapshot and transport view; it does not query,
change or initialize hardware. Fresh values require an attached connection,
the individual valid bit, a 0/1 field value and an unsigned receipt age no
greater than 3000 ms. It labels expired stored values Stale / unavailable,
missing values Unavailable, and unavailable transport Connection unavailable.
Malformed flagged values are Invalid / unavailable. This paint-time freshness
guard complements production `gm_tick` invalidation, so the UI cannot show an
old value as fresh merely because the next controller tick has not yet run.

The title/navigation owner calls `gm_vehicle_status_draw(dc)` on page 4 instead
of the former Vehicle placeholder. `gm_vehicle_status_tap(x,y)` always returns
0: there are no page-specific actions. Labels show Reverse signal and
Illumination signal; no ignition, camera image, climate value or physical
feature acceptance is inferred. The content stays between y=74 and y=394 on
the 800x480 screen. Snapshot and drawing ownership remain on the UI thread.

Native diagnostic scalars are `gm_vehicle_reverse_view`,
`gm_vehicle_illumination_view`, `gm_vehicle_age` and `gm_vehicle_transport`.
View codes: 0 unknown, 1 off, 2 on, 3 stale, 4 connection unavailable, 5 invalid.
Age is unsigned elapsed milliseconds from the snapshot's system receipt;
0xffffffff means no retained valid-domain observation. A disconnected
transport hides even otherwise retained fields. Diagnostic fields update
during drawing and never modify the source snapshot or controller gates.

`validate-vehicle-ui.py` compiles the actual page with production `core.c`,
stream decoding, expiry and disconnect paths. The harness uses the production
transport enum and `-fshort-wchar`, matching the app's ARM CE UTF-16 ABI.
Its 578 checks cover all first payload bytes, actual drawn Off/On labels,
missing/malformed packets, split stream delivery, all unavailable transport
states, fresh/stale thresholds, timestamp zero/wrap, production disconnect,
defensive invalid snapshots, new-receipt recovery and no-action taps. Drawing
and transport connection facts are fixtures. It complements the original ARM
decoder comparison above; it is not native MIM delivery evidence.

The next native proof should use the existing exclusive original-ROM host
runner and a real queued MCU receive peer. Attach transport through the normal
private startup/status path, then queue exact `E0 03 95 <bits> 00` packets into
the MIM driver's receive path, rather than writing `gm_core.state` directly.
Exercise first-byte values 00,01,04,05, observe normal reader/stream/core/UI
delivery and open Vehicle through an actual tap. Verify both displayed fields,
receipt/revision, unchanged readiness gates and no camera/display/audio writes.
Suppress updates for >3000 ms and require stale labels; deliver a fresh packet
to recover; then stop/disconnect the peer and require connection unavailable.
Pin app/host/peer hashes and log exact queued/read packets. Synthetic queued
delivery establishes the software path only; physical reverse/illumination and
camera behavior remain unverified.

## Development package gate

The package requires the current 578-case ARM page report, source/producer and
transport-enum hashes, and the normal original-ROM UI result mask `FF` with an
explicit disabled-transport Vehicle check. A separate private native report
must prove queued UART frames drained through guest RHR, all four displayed
combinations, shortened-payload refusal without receipt/revision refresh,
staleness after 3000 ms, recovery and actual cooperative disconnect/reopen.
Every recorded readiness value must remain zero. Current private host/app,
bootstrap, runner, probe and source hashes must match, with original display
driver/dispatch preservation and normal-host immutability. These are distinct
from physical vehicle or complete feature acceptance.

The archive includes reports, host/peer source, build metadata and native boot
log evidence. The marker-gated private app and probe executable are excluded.
The deployment candidate remains transport-disabled and startup takeover is
still locked. A build or ARM fixture pass cannot substitute for the required
successful original-ROM queued-delivery report.
