# Time-zone settings

`ui/time-zone.c` provides a separate settings page through `gm_time_zone_open`, `gm_time_zone_draw` and `gm_time_zone_tap`. Entry reads the current CE time-zone structure, copies it unchanged and selects no preset. Thus a custom current rule set is preserved without falsely labeling it as a US preset. The page shows its configured base bias and whether transition rules exist, with the CE-reported seasonal mode. Painting does not query the operating system repeatedly.

Seven choices are Eastern, Central, Mountain, Pacific, Alaska, Hawaii and UTC, with base biases in minutes of 300, 360, 420, 480, 540, 600 and 0. An explicit preset selection creates a draft. The first five default to automatic US DST, with a toggle to disable it. Hawaii and UTC use fixed offsets and cannot enable US DST. DST-off Mountain supports users who need a fixed Mountain offset; this page does not infer location or jurisdiction.

Enabled US rules use recurring second-Sunday March and first-Sunday November transitions at 02:00, with daylight bias −60 and standard bias 0. These are the [2007-and-later rules described by NIST](https://www.nist.gov/pml/time-and-frequency-division/popular-links/daylight-saving-time-dst). They are not historical rule tables, and later legal changes require a software update.

Apply is the only write path. It calls SetTimeZoneInformation and reads the resulting structure back, requiring exact equality including names and transition fields. A failed Set retains the draft and displays GetLastError. A successful Set with failed or different readback is reported as unverified; it may already have changed the backend. Cancel / reload discards the draft and reads current backend values, without writing or attempting to undo a previously applied change. Apply without a selected dirty preset is inert.

The editor never calls SetLocalTime or SetSystemTime. Changing the zone affects the operating system's local-time translation and may change displayed local time. It does not synchronize an inaccurate clock. Reboot persistence, OEM automatic transition scheduling and car RTC effects need separate verification.

## CE ABI and references

`GM_ZONE_INFO` is 172 bytes on ARM: signed 32-bit bias at offset 0, 32 UTF-16 standard-name characters at 4, a 16-byte SYSTEMTIME at 68, standard bias at 84, daylight name at 88, daylight SYSTEMTIME at 152 and daylight bias at 168. Date fields are eight USHORTs in year/month/weekday/day/hour/minute/second/millisecond order. Recurring transitions have year 0, Sunday weekday 0 and ordinal day 2 or 1. Disabled transitions are entirely zero. This follows Microsoft's [CE TIME_ZONE_INFORMATION definition](https://learn.microsoft.com/en-us/previous-versions/ms913346(v=msdn.10)).

[CE GetTimeZoneInformation](https://learn.microsoft.com/en-us/previous-versions/ms908466(v=msdn.10)) returns 0, 1 or 2 on success and `0xffffffff` on failure. [CE SetTimeZoneInformation](https://learn.microsoft.com/en-us/previous-versions/ms913061(v=msdn.10)) returns nonzero on success; failed calls expose GetLastError. The driver and original-ROM tests, rather than desktop Windows behavior, establish device support.

## Integration and touch bounds

Include after the UI drawing/text helpers and W/U32/H/L definitions. All touch bounds are half-open. Preset tiles have width 175 and height 46. Their x origins are 30, 220, 410 and 600; first-row y is 134 and second-row y is 190. Rows contain Eastern/Central/Mountain/Pacific then Alaska/Hawaii/UTC, with the eighth tile unused. Pacific test point is (687,157), UTC (497,213). DST toggle is x=30..760,y=246..292, point (400,269). Apply is x=30..380,y=350..396, point (200,373). Cancel / reload is x=410..760,y=350..396, point (585,373). Content ends at y=422.

Diagnostic state is `gm_time_zone_current`, `gm_time_zone_edit`, `gm_time_zone_selected` (−1 means no preset), `gm_time_zone_dst`, `gm_time_zone_dirty`, `gm_time_zone_result` (0 none, 1 accepted readback, 2 failed/unverified), `gm_time_zone_status` (CE return code) and `gm_time_zone_error`.

## Verification scope

`validate-time-zone.py` compiles unchanged production editor code for ARM7TDMI and runs it under Unicorn. Its 66 checks cover structure size/offsets, custom-rule retention, all presets, draft/cancel isolation, complete recurring rules, DST on/off, fixed-zone restrictions, successful status variants, explicit Apply/readback, repeat-Apply suppression, API failures, mismatched readback, unavailable-backend recovery and touch gaps. The candidate `time-zone-arm-validation.json` pins module and validator hashes. CE APIs and drawing are fixtures in this validator; the original-ROM app test must independently verify actual imports, UI routing, clock semantics and restoration of the private guest's original time-zone state.

The integrated original-ROM runner checks the actual page entry, a UTC draft
and Cancel without changing the current CE rules, explicit UTC Apply, Pacific
with recurring US DST rules and full CE readback, then restores the original
private guest time-zone structure. The flushed guest completion record proves
each suite finished; the passing report pins the exact app, sources and runner.
This verifies configuration and API readback. It does not establish automatic
seasonal transitions, UTC/local conversion across those transitions, reboot
retention or physical-car clock behavior. The private run reported standard
mode after writing the Pacific rules; configured rules alone do not establish
that daylight mode is currently active.
