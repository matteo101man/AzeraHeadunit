# Standalone clock format preference

`ui/clock-format.c` supplies a usable 12/24-hour preference page. It reads only
`HKCU\Software\GMarketStandalone\v1`, value `HourFormat24`, with a single
`REG_DWORD`: 0 means 12-hour with AM/PM; 1 means 24-hour. It does not read or
modify factory AV clock settings. The compiled default is 24-hour and the page
explicitly identifies an unsaved default. Missing or invalid values are never
automatically repaired or written.

Startup calls `gm_clock_format_load`; entry calls `gm_clock_format_open`.
`RegOpenKeyExW` performs the read without creating a key. A successful value
requires type 4, exactly four returned bytes, and value 0 or 1. Failed reads,
invalid data and failed handle-close retain the unsaved default and expose the
error. The draft is separate from the accepted `gm_clock_format24`; choosing an
option and painting the page make no registry calls. Cancel reloads from CE.

Only explicit Apply creates the owned key, writes the DWORD, flushes, queries
the same value back, validates its exact type/size/value, and closes the key.
All of those steps must succeed before accepted format changes or draft clears.
Each acquired handle receives a close attempt on every path. First failure is
retained separately from a subsequent close failure. A failed flush, readback
or close after successful Set reports an unverified save which may have changed
the stored value. It retains the draft and previous accepted display format;
it does not pretend to roll back the write. Subsequent Cancel loads what CE
currently reports. The code does not retry a failed close implicitly.

CE API contract is Unicode, LONG errors (0 success), DWORD type/length and
pointer-sized 32-bit ARM handles. Options, reserved/access/security arguments
are zero; HKCU is 0x80000001. Availability of these W exports and RegFlushKey /
RegCloseKey is established by the supplied COREDLL export map. Microsoft
documents [query semantics](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms891462(v=msdn.10)),
[key creation](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms891450(v=msdn.10)),
[value writes](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms891469(v=msdn.10))
and [OEM-dependent flush behavior](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms891455(v=msdn.10)).
A successful flush/readback is useful API evidence but does not by itself prove
physical power-loss persistence. Native restart/storage verification is separate.

`gm_clock_display_hour(hour)` accepts hours 0..23, returns the selected display
hour, and returns -1 for invalid input. `gm_clock_period(hour)` returns AM/PM
for valid 12-hour input, otherwise an empty UTF-16 string. These helpers use the
accepted format, never an unsaved draft. Date/time editing itself remains in
24-hour numeric values; selecting a format does not alter CE time or time zone.

Integration: include this module before `ui/clock.c`, after existing drawing /
UTF-16 helpers. Draw the page title before `gm_clock_format_draw`; navigation
stays below y=424. Hit boxes: 12-hour x30..379,y124..171; 24-hour
x410..759,y124..171; Apply x30..379,y294..341; Cancel x410..759,y294..341.
Diagnostic fields are `gm_clock_format24`, `gm_clock_format_draft`,
`gm_clock_format_dirty`, `gm_clock_format_saved`, `gm_clock_format_result`,
`gm_clock_format_error`, `gm_clock_format_close_error`, `gm_clock_format_wrote`.
Result 0 is neutral/default/draft, 1 is a verified load/save, 2 is a load/save
failure, 3 is an unverified save after successful Set. `saved` indicates a
valid registry value or completed save; it is not a physical persistence claim.

`validate-clock-format.py` compiles the actual UI module as ARMv4T and executes
it with controlled registry responses. It checks all 24 hours in both formats,
owned paths and exact API arguments, no implicit writes on entry/edit/paint,
missing/malformed values, explicit default save, cancellation, every failure
stage, malformed/mismatched readback, close attempts, error preservation and
partial-write honesty. Registry functions and drawing APIs are fixtures. This
report does not claim native driver/storage behavior or physical readiness.

The integrated original-ROM runner seeds a 24-hour value in its disposable guest,
opens the actual format page, checks that selecting 12-hour and Cancel leave the
registry unchanged, then checks explicit Apply and the real typed registry value.
It closes and launches a fresh app process, checks the accepted 12-hour preference
and actual hour-display helper, and restores the private fixture to 24-hour.
Each completed suite is recorded in the flushed guest completion file, because
UART debug output may remain buffered at host shutdown. Process restart proves
reload from the running CE registry; it does not prove reboot or power-loss
retention. Current executable/source/runner hashes must match the passing native
report before packaging.
