# Manual local clock

`ui/clock.c` provides a manual local date/time editor for the standalone settings page. `gm_clock_open()` reads the existing clock. The clean page refreshes that reading while drawn. Five columns edit year, month, day, hour and minute. Changes remain in the UI snapshot until an explicit Apply tap. Cancel / reload discards the snapshot and reads the system clock without calling SetLocalTime.

Apply calls the CE SetLocalTime API with eight 16-bit fields in SYSTEMTIME order, retaining the configured time zone. Seconds and milliseconds are set to zero, as the page states. It then calls GetLocalTime and accepts an exact reading or a forward advance of at most two seconds, including midnight/month/year rollover. A failed API call retains the edits and displays GetLastError. A successful API call with mismatched readback also retains the edits and reports verification failure (13); it cannot promise that the system clock is unchanged in this case.

Years are restricted to 2000–2099, matching the original ROM's OEMSetRealTime implementation at `nk.exe:840111C0`. The original-ROM test initially reported GetLocalTime as 1601/1/1, and SetLocalTime rejected that unsupported year with error 87. This is a driver limitation, rather than a reason to change the emulator or silently reset the clock.

If the current clock falls outside that range or contains an invalid date, opening or drawing the clean page creates an editable draft of 2000/1/1 00:00 and shows “Clock unavailable. Choose date/time and Apply.” It never writes this draft automatically. Cancel / reload rereads the backend; an invalid reading returns the draft with its warning. Only explicit Apply followed by verified readback clears the warning.

Month/day/hour/minute controls wrap within their respective fields; year controls stop at the limits. Changing year or month clamps a day that no longer exists. Gregorian leap-year rules include the century exception, even though year 2100 is not supported by the OEM driver. The day-of-week field is ignored by SetLocalTime; the editor does not assign authority to it.

## Touch bounds

All coordinates are half-open. Field columns start at x=30,180,330,480,630 and each has width 140. Minus controls use y=150..198; plus controls use y=212..260. The minute-plus test point is (700,235). Apply is x=30..380, y=312..360, test point (200,335). Cancel / reload is x=410..760, y=312..360, test point (585,335). The page content ends at y=391, above the navigation controls.

## Evidence scope

`validate-clock-ui.py` reproducibly compiles the production editor for ARM7TDMI and executes it under Unicorn. Its 53 checks cover no-write editing and cancel, leap-day/month-length clamping, explicit Apply and readback, SetLocalTime failure, two-second midnight rollover, rejection of larger readback drift, the 2100 Gregorian helper exception, supported year limits, and unsupported/invalid clock drafts with no automatic writes. The candidate `clock-ui-arm-validation.json` pins the production source and validator hashes. The harness substitutes the operating-system APIs; it verifies editor logic rather than the CE RTC driver. Main-app original-ROM tests separately verify actual CE imports, touchscreen routing, real GetLocalTime/SetLocalTime behavior and clock restoration in the private guest. Car RTC retention, reboot persistence, time-zone editing and automatic time synchronization are not proven by this module.

The passing integrated original-ROM run seeds a supported 2026/10/9 12:30 clock
through the actual SetLocalTime API in disposable guest storage before app launch.
It checks minute editing without a clock write, Cancel / reload, explicit Apply
and actual readback, then restores the private clock value saved before UI edits.
It also checks ordinary app close and singleton behavior. This fixture does not
set the host or car clock, and does not prove battery-backed RTC persistence.
See `native-validation.json` and `run-native.py` for the reproducible scope.
